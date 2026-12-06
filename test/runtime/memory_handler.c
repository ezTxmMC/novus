/* Tests for Novus Memory Handler v2 and Offset-NaN-boxing invariants:
 * - all 38 size classes and 3 heap kinds (SCAN, PTRS, ATOMIC)
 * - Offset-NaN-boxing boundaries (51-bit tagged ints, 64-bit heap ints, subnormals, -0.0, +/-Inf, NaN)
 * - in-place large realloc growth + immediate reclaim
 * - empty region OS return after GC
 * - multi-threaded concurrent allocation & STW GC stress */

#include "../../runtime/novus_rt.h"
#include <pthread.h>

static void check(int cond, const char *what) {
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", what);
        exit(1);
    }
}

static void test_nanbox(void) {
    long long ints[] = {
        0, 1, -1, 42, -42,
        ((1LL << 50) - 1), -(1LL << 50),     /* exact tagged boundaries */
        (1LL << 50), -(1LL << 50) - 1,       /* first heap ints */
        LLONG_MAX, LLONG_MIN
    };
    size_t i;
    for (i = 0; i < sizeof(ints) / sizeof(ints[0]); i++) {
        nv v = nv_int(ints[i]);
        check(nv_type_of(v) == NV_INT, "int type");
        check(nv_ival(v) == ints[i], "int roundtrip");
    }
    /* Order-preserving comparison across tagged boundaries */
    check(nv_lt_bool(nv_int(-(1LL << 50)), nv_int(-1)), "min tagged < -1");
    check(nv_lt_bool(nv_int(-1), nv_int(0)), "-1 < 0");
    check(nv_lt_bool(nv_int(0), nv_int((1LL << 50) - 1)), "0 < max tagged");

    /* Floats: +0.0, -0.0, subnormals, +/-Inf, NaN */
    {
        double posZero = 0.0;
        double negZero = -0.0;
        double subnorm = 5e-324;
        double negSub = -5e-324;
        double posInf = 1.0 / posZero;
        double negInf = -1.0 / posZero;
        double nanVal = posZero / posZero;
        nv vz = nv_float(posZero);
        nv vnz = nv_float(negZero);
        nv vs = nv_float(subnorm);
        nv vns = nv_float(negSub);
        nv vpi = nv_float(posInf);
        nv vni = nv_float(negInf);
        nv vnan = nv_float(nanVal);
        check(nv_type_of(vz) == NV_FLOAT && nv_fval(vz) == 0.0 && !signbit(nv_fval(vz)), "+0.0");
        check(nv_type_of(vnz) == NV_FLOAT && nv_fval(vnz) == 0.0 && signbit(nv_fval(vnz)), "-0.0");
        check(nv_type_of(vs) == NV_FLOAT && nv_fval(vs) == subnorm, "+subnormal");
        check(nv_type_of(vns) == NV_FLOAT && nv_fval(vns) == negSub, "-subnormal");
        check(nv_type_of(vpi) == NV_FLOAT && isinf(nv_fval(vpi)) && nv_fval(vpi) > 0, "+inf");
        check(nv_type_of(vni) == NV_FLOAT && isinf(nv_fval(vni)) && nv_fval(vni) < 0, "-inf");
        check(nv_type_of(vnan) == NV_FLOAT && isnan(nv_fval(vnan)), "nan");
#ifdef NV_NANBOX
        check(nv_is_imm_float(vz) && nv_is_imm_float(vnz) && nv_is_imm_float(vs) &&
              nv_is_imm_float(vns) && nv_is_imm_float(vpi) && nv_is_imm_float(vni) &&
              nv_is_imm_float(vnan), "all floats immediate on 64-bit");
#endif
    }
    printf("nanbox: ok\n");
}

static void test_size_classes_and_reclaim(void) {
    int cls, kind;
    /* Allocate across every size class and kind, verify zeroing on nv_alloc_zero_kind */
    for (kind = 0; kind < NV_GC_NKINDS; kind++) {
        for (cls = 0; cls < NV_GC_NCLASSES; cls++) {
            size_t sz = nv_gc_class_size[cls];
            unsigned char *p = (unsigned char *)nv_alloc_zero_kind(sz, kind);
            size_t k;
            for (k = 0; k < sz; k++) {
                check(p[k] == 0, "zero-initialized cell");
            }
            memset(p, 0x5a, sz);
        }
    }
    /* Hold 10 MB live in an array, then drop it and force GC: OS regions must be returned */
    {
        size_t liveHeap, afterHeap;
        nv hold = nv_arr();
        int i;
        for (i = 0; i < 10000; i++) {
            char *p = (char *)nv_alloc_atomic(1024);
            p[0] = (char)(i & 0xff);
            p[1023] = (char)((i >> 8) & 0xff);
            nv_arr_push(hold->a, nv_str_own(p, 1024));
        }
        liveHeap = nv_gc_heap_bytes();
        hold->a->len = 0;
        memset(hold->a->items, 0, sizeof(nv) * (size_t)hold->a->cap);
        hold = nv_nil;
        nv_gc_collect();
        afterHeap = nv_gc_heap_bytes();
        check(liveHeap >= (8u << 20), "live heap >= 8 MB");
        check(afterHeap < liveHeap / 2, "OS regions returned after GC");
    }
    printf("classes_and_reclaim: ok\n");
}

static void test_large_realloc_and_free(void) {
    nv a = nv_arr();
    size_t peakBefore;
    int round;
    for (round = 0; round < 200000; round++) {
        nv_arr_push(a->a, nv_int(round));
    }
    check(a->a->len == 200000, "large array len");
    check(nv_ival(a->a->items[0]) == 0 && nv_ival(a->a->items[199999]) == 199999, "large array values");

    /* Repeatedly grow and immediately release large buffers: heap must stay bounded */
    nv_gc_collect();
    peakBefore = nv_gc_heap_bytes();
    for (round = 0; round < 64; round++) {
        void *buf = nv_alloc_atomic(128 * 1024);
        memset(buf, round & 0xff, 128 * 1024);
        nv_gc_realloc_buf(&buf, 128 * 1024, 512 * 1024, NV_GC_ATOMIC);
        check(((unsigned char *)buf)[0] == (unsigned char)(round & 0xff), "realloc preserved prefix");
        check(((unsigned char *)buf)[128 * 1024 - 1] == (unsigned char)(round & 0xff), "realloc preserved end");
        nv_gc_free_large(buf);
    }
    check(nv_gc_heap_bytes() <= peakBefore + (4u << 20), "large free keeps heap bounded");
    printf("large_realloc: ok\n");
}

typedef struct {
    int tid;
    long long sum;
} StressArg;

static void *stress_worker(void *raw) {
    StressArg *arg = (StressArg *)raw;
    volatile char stackMarker = 0;
    (void)nv_gc_thread_attach((char *)&stackMarker + 4096);
    nv arr = nv_arr();
    long long acc = 0;
    int i;
    for (i = 0; i < 15000; i++) {
        char tmp[32];
        int n = snprintf(tmp, sizeof(tmp), "t%d-%d", arg->tid, i);
        nv s = nv_strn(tmp, n);
        nv_arr_push(arr->a, s);
        if ((i & 255) == 0 && arr->a->len > 512) {
            /* Keep live set small while churning heavily */
            arr->a->len = 64;
        }
        if ((i & 4095) == 0 && arg->tid == 0) {
            nv_gc_collect();
        }
        acc += (long long)s->slen;
    }
    /* Verify surviving entries are intact */
    for (i = 0; i < arr->a->len; i++) {
        nv s = arr->a->items[i];
        check(nv_type_of(s) == NV_STR && s->s[0] == 't', "surviving string intact");
    }
    arg->sum = acc;
    nv_gc_thread_detach();
    return 0;
}

static void test_multithread_gc(void) {
    pthread_t th[4];
    StressArg args[4];
    int i;
    for (i = 0; i < 4; i++) {
        args[i].tid = i;
        args[i].sum = 0;
        check(pthread_create(&th[i], 0, stress_worker, &args[i]) == 0, "pthread_create");
    }
    for (i = 0; i < 4; i++) {
        pthread_join(th[i], 0);
        check(args[i].sum > 0, "worker sum > 0");
    }
    nv_gc_collect();
    printf("multithread_gc: ok\n");
}

int main(void) {
    volatile char top = 0;
    nv_gc_init((char *)&top + 4096);
    test_nanbox();
    test_size_classes_and_reclaim();
    test_large_realloc_and_free();
    test_multithread_gc();
    return 0;
}
