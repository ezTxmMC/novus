/* nv_memory.h - Novus Memory Handler v2: 64 KB region slab allocator, deferred-bitmap bump-pointer TLABs,
 * page-granular in-place large realloc, reciprocal-division fast mark-sweep GC, and thread registry.
 * Part of the Novus runtime; included by novus_rt.h. */
#ifndef NV_MEMORY_H
#define NV_MEMORY_H

/* ------------------------------------------------------------------ */
/* Novus Memory Handler v2                                             */
/* ------------------------------------------------------------------ */
/*
 * Architecture:
 *
 * 1. Compact 64 KB Regions (vs 256 KB):
 *    Small and medium objects (16 B .. 16 KB, 38 tightly-graded size classes)
 *    live in 64 KB OS-aligned regions with a 1280-byte header (< 2% metadata).
 *    Large objects (> 16 KB) use a 128-byte header with no bitmaps and commit
 *    only the OS pages actually touched.
 *
 * 2. Three Heap Kinds:
 *    - NV_GC_SCAN   (0): general cells that may hold interior string pointers
 *                        (NvVal string views, NvEntry arrays).
 *    - NV_GC_PTRS   (1): aligned nv / pointer slots (nv[] arrays, NvObj blocks,
 *                        NvArr, NvMap). On 64-bit Offset-NaN-boxing, immediate
 *                        ints and floats (>= NV_PTR_MAX) are skipped in 1 cycle
 *                        with zero false retention.
 *    - NV_GC_ATOMIC (2): pointer-free bytes and numbers (strings, hash indexes,
 *                        ord arrays, big ints). Never pushed to the mark stack.
 *
 * 3. Deferred-Bitmap Bump-Pointer TLABs:
 *    Each thread allocates from bounded slices (<= 8 KB) via a 3-instruction
 *    bump pointer (`cur < end ? (p = cur, cur += cellSize, p) : slow`) with
 *    ZERO bitmap writes and ZERO region-header touches on the fast path.
 *    Compile-time constant sizes resolve size class and cell size statically.
 *    Allocation bitmaps are committed in bulk (64 cells per word) when a slice
 *    finishes or at the start of stop-the-world GC. Fresh OS regions skip
 *    zero-initialization on `nv_alloc_zero_*`.
 *
 * 4. In-Place Large Growth & Immediate Reclaim:
 *    Growing large backing buffers (arrays, maps, string buffers) uses in-place
 *    `mremap` on Linux when possible and immediately unmaps replaced large
 *    blocks under the heap lock, avoiding 2x peak RSS spikes during growth.
 *    Internal map hash indexes and order tables are unmapped immediately on
 *    rehash/drop when large.
 *
 * 5. Reciprocal-Division Fast Mark & O(1) Sweep:
 *    Marking computes cell indices with a precomputed 32-bit magic multiplier
 *    `(off * invMul) >> 32` instead of 64-bit integer division, caches heap
 *    bounds in registers, and includes an OOM-safe region-overflow rescan
 *    fallback. Sweeping separates partial and full regions for O(1) region
 *    acquisition and promptly returns excess empty regions to the OS.
 */

#define NV_GC_REGION_SHIFT 16
#define NV_GC_REGION ((size_t)1 << NV_GC_REGION_SHIFT) /* 64 KB */
#define NV_GC_HEADER 1280                              /* small/medium region header (cache-line aligned) */
#define NV_GC_LARGE_HEADER 128                         /* large block header (no bitmaps) */
#define NV_GC_LARGE 16384                              /* above this -> large block */
#define NV_GC_MIN_CELL 16
#define NV_GC_CELLS_MAX ((NV_GC_REGION - NV_GC_HEADER) / NV_GC_MIN_CELL) /* 4016 */
#define NV_GC_BITMAP_WORDS 64                          /* 64 * 64 = 4096 >= 4016 */
#define NV_GC_NCLASSES 38
#define NV_GC_NKINDS 3
#define NV_GC_L1_BITS 16                               /* address bits 47..32 -> 512 KB (< 2 MB THP) */
#define NV_GC_L2_BITS 16                               /* address bits 31..16 -> 512 KB (< 2 MB THP) */
#define NV_GC_TLAB_SLICE_BYTES 8192                    /* bounded slice for accurate pacing & low RSS */
#define NV_GC_HOT_SPARE_MAX ((size_t)1 << 20)          /* keep at most 1 MB hot empty regions */

enum { NV_GC_SCAN = 0, NV_GC_PTRS = 1, NV_GC_ATOMIC = 2 };

static const unsigned nv_gc_class_size[NV_GC_NCLASSES] = {
    16,   24,   32,   40,   48,   56,   64,   72,   80,   96,   112,  128,
    144,  160,  192,  224,  256,  320,  384,  448,  512,  640,  768,  896,
    1024, 1280, 1536, 1792, 2048, 2560, 3072, 3584, 4096, 5120, 6144, 8192,
    12288, 16384
};

/* size in 8-byte steps -> class; compile-time const table in .rodata */
#define NV_GC_R2(v) v, v
#define NV_GC_R4(v) NV_GC_R2(v), NV_GC_R2(v)
#define NV_GC_R8(v) NV_GC_R4(v), NV_GC_R4(v)
#define NV_GC_R16(v) NV_GC_R8(v), NV_GC_R8(v)
#define NV_GC_R32(v) NV_GC_R16(v), NV_GC_R16(v)
#define NV_GC_R64(v) NV_GC_R32(v), NV_GC_R32(v)
#define NV_GC_R128(v) NV_GC_R64(v), NV_GC_R64(v)
#define NV_GC_R256(v) NV_GC_R128(v), NV_GC_R128(v)
#define NV_GC_R512(v) NV_GC_R256(v), NV_GC_R256(v)
static const unsigned char nv_gc_class_of[NV_GC_LARGE / 8 + 1] = {
    0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8,
    NV_GC_R2(9), NV_GC_R2(10), NV_GC_R2(11), NV_GC_R2(12), NV_GC_R2(13),
    NV_GC_R4(14), NV_GC_R4(15), NV_GC_R4(16),
    NV_GC_R8(17), NV_GC_R8(18), NV_GC_R8(19), NV_GC_R8(20),
    NV_GC_R16(21), NV_GC_R16(22), NV_GC_R16(23), NV_GC_R16(24),
    NV_GC_R32(25), NV_GC_R32(26), NV_GC_R32(27), NV_GC_R32(28),
    NV_GC_R64(29), NV_GC_R64(30), NV_GC_R64(31), NV_GC_R64(32),
    NV_GC_R128(33), NV_GC_R128(34),
    NV_GC_R256(35),
    NV_GC_R512(36), NV_GC_R512(37)
};
#undef NV_GC_R2
#undef NV_GC_R4
#undef NV_GC_R8
#undef NV_GC_R16
#undef NV_GC_R32
#undef NV_GC_R64
#undef NV_GC_R128
#undef NV_GC_R256
#undef NV_GC_R512
/* precomputed 32-bit reciprocal multipliers for exact `off / cellSize` (0 <= off < 65536) */
#define NV_GC_INV(s) ((uint32_t)((((uint64_t)1 << 32) + (s) - 1) / (s)))
static const uint32_t nv_gc_class_inv[NV_GC_NCLASSES] = {
    NV_GC_INV(16),    NV_GC_INV(24),    NV_GC_INV(32),    NV_GC_INV(40),
    NV_GC_INV(48),    NV_GC_INV(56),    NV_GC_INV(64),    NV_GC_INV(72),
    NV_GC_INV(80),    NV_GC_INV(96),    NV_GC_INV(112),   NV_GC_INV(128),
    NV_GC_INV(144),   NV_GC_INV(160),   NV_GC_INV(192),   NV_GC_INV(224),
    NV_GC_INV(256),   NV_GC_INV(320),   NV_GC_INV(384),   NV_GC_INV(448),
    NV_GC_INV(512),   NV_GC_INV(640),   NV_GC_INV(768),   NV_GC_INV(896),
    NV_GC_INV(1024),  NV_GC_INV(1280),  NV_GC_INV(1536),  NV_GC_INV(1792),
    NV_GC_INV(2048),  NV_GC_INV(2560),  NV_GC_INV(3072),  NV_GC_INV(3584),
    NV_GC_INV(4096),  NV_GC_INV(5120),  NV_GC_INV(6144),  NV_GC_INV(8192),
    NV_GC_INV(12288), NV_GC_INV(16384)
};
#undef NV_GC_INV

typedef struct NvRegion {
    struct NvRegion *next;      /* all active regions */
    struct NvRegion *classNext; /* partial regions of one (kind, cls) */
    void *mapBase;              /* base pointer to pass to os_unmap */
    size_t mapSize;             /* mapped OS size */
    char *cells;                /* first cell */
    size_t cellSize;            /* cell size (or usable byte length for large) */
    uint32_t invMul;            /* magic multiplier: (off * invMul) >> 32 == off / cellSize */
    unsigned ncells;
    unsigned nalloc;            /* live/allocated cells, exact after each sweep */
    unsigned cursor;            /* first cell index not yet scanned for allocation */
    unsigned char cls;
    unsigned char kind;
    unsigned char large;
    unsigned char owned;
    unsigned char fresh;        /* 1 while cells past cursor are kernel-zeroed */
    unsigned char markLarge;    /* single mark bit for large blocks */
    unsigned char overflow;     /* mark stack overflowed while marking this region */
    unsigned char pad;
    /* Only small/medium regions allocate the bitmaps below (large blocks stop at NV_GC_LARGE_HEADER). */
    uint64_t alloc[NV_GC_BITMAP_WORDS];
    uint64_t mark[NV_GC_BITMAP_WORDS];
} NvRegion;

typedef char nv_gc_check_hdr[sizeof(NvRegion) <= NV_GC_HEADER ? 1 : -1];

/* A thread's active bump-pointer allocation slice in a region. */
typedef struct NvTlab {
    char *cur;
    char *end;
    char *runStart;
    NvRegion *region;
    unsigned cellSize;
    unsigned fresh;
} NvTlab;

typedef struct NvThread {
    struct NvThread *next;
    char *stackTop;         /* highest address of the thread's own stack */
    char *volatile sp;      /* where it was stopped */
    void *volatile vt;      /* the NvVThread it is running, if any */
    volatile int stopped;
    volatile int go;
    int lost;               /* could not be signalled: not waited for */
    nv trapValue;           /* GC-rooted active thrown value for this thread */
#ifdef _WIN32
    HANDLE handle;
    CONTEXT regs;
#else
    pthread_t id;
#endif
    NvTlab tlab[NV_GC_NKINDS][NV_GC_NCLASSES];
} NvThread;

static NV_TLS NvThread *nv_cur_thread = 0;

typedef void (*NvTlsCleanupFn)(void);
#define NV_TLS_CLEANUP_MAX 16
static NvTlsCleanupFn nv_tls_cleanups[NV_TLS_CLEANUP_MAX];
static int nv_tls_cleanup_count = 0;
NV_STATIC_MUTEX(nv_tls_cleanup_lock);

static void nv_gc_register_tls_cleanup(NvTlsCleanupFn fn) {
    int i;
    if (!fn) {
        return;
    }
    NV_STATIC_LOCK(nv_tls_cleanup_lock);
    for (i = 0; i < nv_tls_cleanup_count; i++) {
        if (nv_tls_cleanups[i] == fn) {
            NV_STATIC_UNLOCK(nv_tls_cleanup_lock);
            return;
        }
    }
    if (nv_tls_cleanup_count < NV_TLS_CLEANUP_MAX) {
        nv_tls_cleanups[nv_tls_cleanup_count++] = fn;
    }
    NV_STATIC_UNLOCK(nv_tls_cleanup_lock);
}

static void nv_gc_run_tls_cleanups(void) {
    NvTlsCleanupFn fns[NV_TLS_CLEANUP_MAX];
    int i, count;
    NV_STATIC_LOCK(nv_tls_cleanup_lock);
    count = nv_tls_cleanup_count;
    for (i = 0; i < count; i++) {
        fns[i] = nv_tls_cleanups[i];
    }
    NV_STATIC_UNLOCK(nv_tls_cleanup_lock);
    for (i = 0; i < count; i++) {
        fns[i]();
    }
}

/* --- atomics ------------------------------------------------------- */

#if defined(_MSC_VER)
static size_t nv_atomic_add_size(volatile size_t *p, size_t v) {
    return (size_t)InterlockedExchangeAdd64((volatile LONGLONG *)p, (LONGLONG)v) + v;
}
#else
static size_t nv_atomic_add_size(volatile size_t *p, size_t v) { return __atomic_add_fetch(p, v, __ATOMIC_ACQ_REL); }
#endif

static inline int nv_gc_popcount(uint64_t x) {
#if defined(__GNUC__)
    return __builtin_popcountll(x);
#else
    int n = 0;
    while (x) {
        x &= x - 1;
        n++;
    }
    return n;
#endif
}

static inline int nv_gc_ctz(uint64_t x) {
#if defined(__GNUC__)
    return __builtin_ctzll(x);
#else
    int n = 0;
    while (!(x & 1)) {
        x >>= 1;
        n++;
    }
    return n;
#endif
}

/* --- the heap ------------------------------------------------------ */

static NvMutexRaw nv_gc_lock;        /* regions, class lists, pacing */
static NvMutexRaw nv_gc_thread_lock; /* the thread list; held for a whole collection */
static NvMutexRaw nv_gc_root_lock;   /* root blocks and ranges */
static int nv_gc_ready = 0;
static int nv_gc_config_ready = 0;
static int nv_gc_enabled = 1;
static int nv_gc_collecting = 0;
static int nv_gc_stats_wanted = 0;

static NvRegion *nv_gc_regions = 0;                               /* all active regions */
static NvRegion *nv_gc_partial[NV_GC_NKINDS][NV_GC_NCLASSES];     /* O(1) regions with free space */
static NvRegion *nv_gc_spare = 0;                                 /* hot empty 64 KB regions kept for reuse */
static size_t nv_gc_spare_bytes = 0;
static NvThread *nv_gc_threads = 0;
static NvThread nv_main_thread;
static char *nv_main_stack_fallback = 0;
static int nv_gc_signals_ready = 0;

/* 512 KB static BSS directory (< 2 MB THP): zero mmap syscall and zero
 * physical pages faulted at startup. */
static NvRegion **nv_gc_l1[(size_t)1 << NV_GC_L1_BITS];
static uintptr_t nv_gc_lo = ~(uintptr_t)0; /* bounds of everything ever mapped */
static uintptr_t nv_gc_hi = 0;

static volatile size_t nv_gc_since = 0; /* bytes allocated since the last collection */
static size_t nv_gc_threshold = 0;
static size_t nv_gc_min_bytes = 4u << 20; /* 4 MB default floor per thread */
static size_t nv_gc_growth = 75;          /* 75% of live set */
static size_t nv_gc_live = 0;             /* live bytes after last sweep */
static size_t nv_gc_mapped = 0;           /* bytes of regions in use or spare */
static size_t nv_gc_mapped_peak = 0;
static long long nv_gc_count = 0;
static volatile long long nv_gc_epoch = 0;
static long long nv_gc_pause_total_us = 0;
static long long nv_gc_pause_max_us = 0;

/* Mark stack: pairs of (cell pointer, size | kind). */
static void **nv_gc_mstack = 0;
static void *nv_gc_mstack_base = 0;
static size_t nv_gc_mstack_mapsize = 0;
static size_t nv_gc_mstack_cap = 0;
static size_t nv_gc_mstack_len = 0;
static int nv_gc_overflowed = 0;

typedef struct NvRootBlock {
    struct NvRootBlock *next;
    struct NvRootBlock *prev;
    size_t size;
    size_t pad;
} NvRootBlock;

typedef struct NvRootRange {
    void *at;
    size_t bytes;
} NvRootRange;

static NvRootBlock *nv_gc_root_blocks = 0;
static NvRootRange *nv_gc_root_ranges = 0;
static int nv_gc_root_len = 0;
static int nv_gc_root_cap = 0;
static nv *const *nv_gc_global_slots = 0;
static int nv_gc_global_count = 0;

/* Implemented with the scheduler (nv_threads.h): virtual thread stack hooks. */
static int nv_gc_vt_bounds(void *vt, char **lo, char **hi);
static void nv_gc_scan_fibers(void);

static void nv_gc_print_stats(void);

static NV_NORETURN void nv_terminate(int code) {
    if (nv_gc_stats_wanted) {
        nv_gc_print_stats();
    }
    fflush(stdout);
    fflush(stderr);
    _exit(code);
}

static NV_NOINLINE NV_COLD NV_NORETURN void nv_gc_fatal(const char *what) {
    fprintf(stderr, "error: %s\n", what);
    nv_terminate(1);
}

static long long nv_gc_now_us(void) {
#ifdef _WIN32
    LARGE_INTEGER f, c;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (long long)((double)c.QuadPart * 1000000.0 / (double)f.QuadPart);
#elif defined(CLOCK_MONOTONIC)
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000000 + ts.tv_nsec / 1000;
#else
    return (long long)time(0) * 1000000;
#endif
}

/* --- pages from the system ----------------------------------------- */

/* `size` bytes (a multiple of NV_GC_REGION) aligned to NV_GC_REGION.
 * Fresh pages are kernel-zeroed and cost no RSS until touched. */
static void *nv_gc_os_map(size_t size, void **mapBase, size_t *mapSize) {
    size_t total = size + NV_GC_REGION;
    char *p, *aligned;
#ifdef _WIN32
    p = (char *)VirtualAlloc(0, total, MEM_RESERVE, PAGE_READWRITE);
    if (!p) {
        return 0;
    }
    aligned = (char *)(((uintptr_t)p + NV_GC_REGION - 1) & ~(uintptr_t)(NV_GC_REGION - 1));
    if (!VirtualAlloc(aligned, size, MEM_COMMIT, PAGE_READWRITE)) {
        VirtualFree(p, 0, MEM_RELEASE);
        return 0;
    }
    *mapBase = p;
    *mapSize = size;
#else
    int flags = MAP_PRIVATE | MAP_ANONYMOUS;
#ifdef MAP_NORESERVE
    flags |= MAP_NORESERVE;
#endif
    /* Fast attempt: on Linux 64-bit, mmap is very often already 64 KB aligned when
     * size is a multiple of 64 KB, saving 2 munmap syscalls on the common path. */
    p = (char *)mmap(0, size, PROT_READ | PROT_WRITE, flags, -1, 0);
    if (p != MAP_FAILED && (((uintptr_t)p & (NV_GC_REGION - 1)) == 0)) {
        *mapBase = p;
        *mapSize = size;
        return p;
    }
    if (p != MAP_FAILED) {
        munmap(p, size);
    }
    p = (char *)mmap(0, total, PROT_READ | PROT_WRITE, flags, -1, 0);
    if (p == MAP_FAILED) {
        return 0;
    }
    aligned = (char *)(((uintptr_t)p + NV_GC_REGION - 1) & ~(uintptr_t)(NV_GC_REGION - 1));
    if (aligned > p) {
        munmap(p, (size_t)(aligned - p));
    }
    if ((p + total) > (aligned + size)) {
        munmap(aligned + size, (size_t)((p + total) - (aligned + size)));
    }
    *mapBase = aligned;
    *mapSize = size;
#endif
    return aligned;
}

/* Plain page-aligned mapping (for directory tables; stays < 2 MB so Linux
 * never faults a 2 MB Transparent Huge Page on first touch). */
static void *nv_gc_os_map_pages(size_t size) {
#ifdef _WIN32
    return VirtualAlloc(0, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
#else
    void *p = mmap(0, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    return p == MAP_FAILED ? 0 : p;
#endif
}

static void nv_gc_os_unmap(void *mapBase, size_t mapSize) {
#ifdef _WIN32
    (void)mapSize;
    VirtualFree(mapBase, 0, MEM_RELEASE);
#else
    munmap(mapBase, mapSize);
#endif
}

/* --- address -> region --------------------------------------------- */

static inline size_t nv_gc_l1_idx(uintptr_t a) {
#if UINTPTR_MAX > 0xffffffffu
    return (a >> (NV_GC_REGION_SHIFT + NV_GC_L2_BITS)) & (((size_t)1 << NV_GC_L1_BITS) - 1);
#else
    (void)a;
    return 0;
#endif
}

static NvRegion **nv_gc_l2_for(uintptr_t a, int create) {
    size_t i1 = nv_gc_l1_idx(a);
    NvRegion **l2 = nv_gc_l1[i1];
    if (!l2 && create) {
        size_t l2Bytes = ((size_t)1 << NV_GC_L2_BITS) * sizeof(void *); /* 512 KB */
        l2 = (NvRegion **)nv_gc_os_map_pages(l2Bytes);
        if (!l2) {
            nv_gc_fatal("out of memory");
        }
        nv_gc_l1[i1] = l2;
    }
    return l2;
}

static void nv_gc_dir_set(char *base, size_t size, NvRegion *r) {
    uintptr_t a;
    for (a = (uintptr_t)base; a < (uintptr_t)base + size; a += NV_GC_REGION) {
        NvRegion **l2 = nv_gc_l2_for(a, 1);
        l2[(a >> NV_GC_REGION_SHIFT) & (((size_t)1 << NV_GC_L2_BITS) - 1)] = r;
    }
    if ((uintptr_t)base < nv_gc_lo) {
        nv_gc_lo = (uintptr_t)base;
    }
    if ((uintptr_t)base + size > nv_gc_hi) {
        nv_gc_hi = (uintptr_t)base + size;
    }
}

static void nv_gc_dir_clear(char *base, size_t size) {
    uintptr_t a;
    for (a = (uintptr_t)base; a < (uintptr_t)base + size; a += NV_GC_REGION) {
        NvRegion **l2 = nv_gc_l2_for(a, 0);
        if (l2) {
            l2[(a >> NV_GC_REGION_SHIFT) & (((size_t)1 << NV_GC_L2_BITS) - 1)] = 0;
        }
    }
}

static inline NvRegion *nv_gc_region_of_fast(NvRegion ***l1, uintptr_t a) {
    NvRegion **l2 = l1[nv_gc_l1_idx(a)];
    if (NV_UNLIKELY(!l2)) {
        return 0;
    }
    return l2[(a >> NV_GC_REGION_SHIFT) & (((size_t)1 << NV_GC_L2_BITS) - 1)];
}

static inline NvRegion *nv_gc_region_of(uintptr_t a) {
    if (a - nv_gc_lo >= nv_gc_hi - nv_gc_lo) {
        return 0;
    }
    return nv_gc_region_of_fast(nv_gc_l1, a);
}

/* --- bitmap helpers ------------------------------------------------ */

/* Bulk-sets bits [start, end) in r->alloc[], 64 cells per store. */
static inline void nv_gc_set_bits(uint64_t *bitmap, unsigned start, unsigned end) {
    unsigned w, wEnd;
    if (start >= end) {
        return;
    }
    w = start >> 6;
    wEnd = (end - 1) >> 6;
    if (w == wEnd) {
        unsigned count = end - start;
        uint64_t mask = (count == 64 ? ~(uint64_t)0 : (((uint64_t)1 << count) - 1)) << (start & 63);
        bitmap[w] |= mask;
        return;
    }
    bitmap[w] |= (~(uint64_t)0) << (start & 63);
    for (w++; w < wEnd; w++) {
        bitmap[w] = ~(uint64_t)0;
    }
    {
        unsigned rem = end & 63;
        bitmap[wEnd] |= rem ? (((uint64_t)1 << rem) - 1) : ~(uint64_t)0;
    }
}

/* Commits the cells handed out so far from `tl` into its region's alloc bitmap. */
static inline void nv_gc_commit_tlab(NvTlab *tl) {
    NvRegion *r = tl->region;
    char *start = tl->runStart;
    char *cur = tl->cur;
    if (r && cur > start) {
        unsigned iStart = (unsigned)(((uint64_t)(size_t)(start - r->cells) * (uint64_t)r->invMul) >> 32);
        unsigned iCur = (unsigned)(((uint64_t)(size_t)(cur - r->cells) * (uint64_t)r->invMul) >> 32);
        nv_gc_set_bits(r->alloc, iStart, iCur);
        tl->runStart = cur;
        nv_atomic_add_size(&nv_gc_since, (size_t)(cur - start));
    }
}

/* --- regions ------------------------------------------------------- */

static void nv_gc_region_setup(NvRegion *r, int cls, int kind, unsigned char fresh) {
    r->cells = (char *)r + NV_GC_HEADER;
    r->cellSize = nv_gc_class_size[cls];
    r->invMul = nv_gc_class_inv[cls];
    r->ncells = (unsigned)((NV_GC_REGION - NV_GC_HEADER) / r->cellSize);
    r->nalloc = 0;
    r->cursor = 0;
    r->cls = (unsigned char)cls;
    r->kind = (unsigned char)kind;
    r->large = 0;
    r->owned = 0;
    r->fresh = fresh;
    r->markLarge = 0;
    r->overflow = 0;
    if (!fresh) {
        memset(r->alloc, 0, sizeof(r->alloc));
        memset(r->mark, 0, sizeof(r->mark));
    }
}

/* Called with the heap lock held. */
static NvRegion *nv_gc_region_new(int cls, int kind) {
    NvRegion *r = nv_gc_spare;
    unsigned char fresh = 0;
    if (r) {
        nv_gc_spare = r->next;
        nv_gc_spare_bytes -= NV_GC_REGION;
        fresh = r->fresh;
    } else {
        void *base;
        size_t size;
        r = (NvRegion *)nv_gc_os_map(NV_GC_REGION, &base, &size);
        if (!r) {
            nv_gc_fatal("out of memory");
        }
        r->mapBase = base;
        r->mapSize = size;
        nv_gc_dir_set((char *)r, NV_GC_REGION, r);
        nv_gc_mapped += NV_GC_REGION;
        if (nv_gc_mapped > nv_gc_mapped_peak) {
            nv_gc_mapped_peak = nv_gc_mapped;
        }
        fresh = 1;
    }
    nv_gc_region_setup(r, cls, kind, fresh);
    r->next = nv_gc_regions;
    nv_gc_regions = r;
    r->classNext = 0;
    return r;
}

/* O(1) region acquisition: pops from the partial list or maps a new region.
 * Called with the heap lock held. */
static NvRegion *nv_gc_region_get(int cls, int kind) {
    NvRegion *r = nv_gc_partial[kind][cls];
    while (r && (r->owned || r->cursor >= r->ncells)) {
        r = r->classNext;
    }
    if (r) {
        nv_gc_partial[kind][cls] = r->classNext;
        r->classNext = 0;
    } else {
        nv_gc_partial[kind][cls] = 0;
        r = nv_gc_region_new(cls, kind);
    }
    r->owned = 1;
    return r;
}

/* Claims the next bounded run (<= NV_GC_TLAB_SLICE_BYTES) of free cells from
 * the thread's owned region. Returns 0 when the region has no free cells left. */
static int nv_gc_take_run(NvTlab *tl) {
    NvRegion *r = tl->region;
    unsigned i, n, end, maxCells;
    char *startPtr, *endPtr;
    int mt = NV_UNLIKELY(NV_ATOMIC_LOAD(&nv_gc_signals_ready));
    if (mt) {
        NV_MUTEX_LOCK(&nv_gc_lock);
    }
    nv_gc_commit_tlab(tl);
    i = r->cursor;
    n = r->ncells;
    if (r->fresh) {
        /* Fresh region: everything from cursor..ncells is contiguous and free! */
        if (i >= n) {
            if (mt) {
                NV_MUTEX_UNLOCK(&nv_gc_lock);
            }
            return 0;
        }
        maxCells = (unsigned)(NV_GC_TLAB_SLICE_BYTES / r->cellSize);
        if (maxCells < 1) {
            maxCells = 1;
        }
        end = i + maxCells;
        if (end > n) {
            end = n;
        }
    } else {
        while (i < n) {
            uint64_t w = r->alloc[i >> 6] >> (i & 63);
            if (w & 1) {
                unsigned room = 64 - (i & 63);
                unsigned skip = (~w == 0) ? room : (unsigned)nv_gc_ctz(~w);
                if (skip > room) {
                    skip = room;
                }
                i += skip;
                continue;
            }
            break;
        }
        if (i >= n) {
            r->cursor = n;
            if (mt) {
                NV_MUTEX_UNLOCK(&nv_gc_lock);
            }
            return 0;
        }
        maxCells = (unsigned)(NV_GC_TLAB_SLICE_BYTES / r->cellSize);
        if (maxCells < 1) {
            maxCells = 1;
        }
        end = i;
        for (;;) {
            uint64_t w = r->alloc[end >> 6] >> (end & 63);
            unsigned room = 64 - (end & 63);
            unsigned free_ = w ? (unsigned)nv_gc_ctz(w) : room;
            end += free_;
            if (free_ < room || end >= n || (end - i) >= maxCells) {
                break;
            }
        }
        if (end > n) {
            end = n;
        }
    }
    r->cursor = end;
    startPtr = r->cells + (size_t)i * r->cellSize;
    endPtr = r->cells + (size_t)end * r->cellSize;
    /* Signal-safe TLAB publish order: end=0 first, then start/cur, barrier, end=endPtr. */
    tl->end = 0;
    NV_COMPILER_BARRIER();
    tl->cellSize = (unsigned)r->cellSize;
    tl->fresh = r->fresh;
    tl->runStart = startPtr;
    tl->cur = startPtr;
    NV_COMPILER_BARRIER();
    tl->end = endPtr;
    if (mt) {
        NV_MUTEX_UNLOCK(&nv_gc_lock);
    }
    return 1;
}

/* --- root blocks and ranges ---------------------------------------- */

static void *nv_root_alloc(size_t n) {
    NvRootBlock *b = (NvRootBlock *)calloc(1, sizeof(NvRootBlock) + n);
    if (!b) {
        nv_gc_fatal("out of memory");
    }
    b->size = n;
    NV_MUTEX_LOCK(&nv_gc_root_lock);
    b->next = nv_gc_root_blocks;
    b->prev = 0;
    if (nv_gc_root_blocks) {
        nv_gc_root_blocks->prev = b;
    }
    nv_gc_root_blocks = b;
    NV_MUTEX_UNLOCK(&nv_gc_root_lock);
    return b + 1;
}

static void nv_root_free(void *p) {
    NvRootBlock *b;
    if (!p) {
        return;
    }
    b = (NvRootBlock *)p - 1;
    NV_MUTEX_LOCK(&nv_gc_root_lock);
    if (b->prev) {
        b->prev->next = b->next;
    } else {
        nv_gc_root_blocks = b->next;
    }
    if (b->next) {
        b->next->prev = b->prev;
    }
    NV_MUTEX_UNLOCK(&nv_gc_root_lock);
    free(b);
}

static void *nv_root_realloc(void *p, size_t oldn, size_t newn) {
    void *q = nv_root_alloc(newn);
    if (p && oldn) {
        memcpy(q, p, oldn < newn ? oldn : newn);
    }
    nv_root_free(p);
    return q;
}

static void nv_gc_add_root(void *at, size_t bytes) {
    NV_MUTEX_LOCK(&nv_gc_root_lock);
    if (nv_gc_root_len == nv_gc_root_cap) {
        int cap = nv_gc_root_cap ? nv_gc_root_cap * 2 : 64;
        NvRootRange *grown = (NvRootRange *)realloc(nv_gc_root_ranges, sizeof(NvRootRange) * (size_t)cap);
        if (!grown) {
            nv_gc_fatal("out of memory");
        }
        nv_gc_root_ranges = grown;
        nv_gc_root_cap = cap;
    }
    nv_gc_root_ranges[nv_gc_root_len].at = at;
    nv_gc_root_ranges[nv_gc_root_len].bytes = bytes;
    nv_gc_root_len++;
    NV_MUTEX_UNLOCK(&nv_gc_root_lock);
}

static void nv_gc_root(nv *slot) { nv_gc_add_root(slot, sizeof(nv)); }

static void nv_gc_set_globals(nv *const *slots, int count) {
    nv_gc_global_slots = slots;
    nv_gc_global_count = count;
}

/* --- threads ------------------------------------------------------- */

static char *nv_gc_stack_top(void) {
#if defined(_WIN32)
    return (char *)((NT_TIB *)NtCurrentTeb())->StackBase;
#elif defined(__APPLE__)
    return (char *)pthread_get_stackaddr_np(pthread_self());
#elif defined(__linux__)
    pthread_attr_t attr;
    void *addr = 0;
    size_t size = 0;
    if (pthread_getattr_np(pthread_self(), &attr) == 0) {
        pthread_attr_getstack(&attr, &addr, &size);
        pthread_attr_destroy(&attr);
        if (addr && size) {
            return (char *)addr + size;
        }
    }
    return 0;
#else
    return 0;
#endif
}

static void nv_gc_signals_init(void);

static NvThread *nv_gc_thread_attach(char *top) {
    NvThread *t = nv_cur_thread;
    if (t) {
        return t;
    }
    t = (NvThread *)calloc(1, sizeof(NvThread));
    if (!t) {
        nv_gc_fatal("out of memory");
    }
    t->stackTop = top ? top : nv_gc_stack_top();
    if (!t->stackTop) {
        nv_gc_fatal("cannot find the stack of a thread");
    }
#ifdef _WIN32
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &t->handle, 0, FALSE,
                    DUPLICATE_SAME_ACCESS);
#else
    t->id = pthread_self();
#endif
    nv_cur_thread = t;
    NV_MUTEX_LOCK(&nv_gc_thread_lock);
    if (!NV_ATOMIC_LOAD(&nv_gc_signals_ready)) {
        nv_gc_signals_init();
        NV_ATOMIC_STORE(&nv_gc_signals_ready, 1);
    }
    t->next = nv_gc_threads;
    nv_gc_threads = t;
    NV_MUTEX_UNLOCK(&nv_gc_thread_lock);
    return t;
}

static void nv_gc_thread_detach(void) {
    NvThread *t = nv_cur_thread;
    NvThread **at;
    int kind, cls;
    if (!t) {
        return;
    }
    t->trapValue = 0;
    nv_gc_run_tls_cleanups();
    NV_MUTEX_LOCK(&nv_gc_lock);
    for (kind = 0; kind < NV_GC_NKINDS; kind++) {
        for (cls = 0; cls < NV_GC_NCLASSES; cls++) {
            NvTlab *tl = &t->tlab[kind][cls];
            if (tl->region) {
                NvRegion *r = tl->region;
                nv_gc_commit_tlab(tl);
                /* Return unused cells in this slice by moving cursor back if possible,
                 * or simply release ownership so sweep / next getter can reuse it. */
                if (tl->cur < tl->end && r->cursor == (unsigned)(((uint64_t)(size_t)(tl->end - r->cells) * (uint64_t)r->invMul) >> 32)) {
                    r->cursor = (unsigned)(((uint64_t)(size_t)(tl->cur - r->cells) * (uint64_t)r->invMul) >> 32);
                }
                r->owned = 0;
                if (r->cursor < r->ncells) {
                    r->classNext = nv_gc_partial[kind][cls];
                    nv_gc_partial[kind][cls] = r;
                }
                tl->region = 0;
                tl->runStart = tl->cur = tl->end = 0;
            }
        }
    }
    NV_MUTEX_UNLOCK(&nv_gc_lock);
    NV_MUTEX_LOCK(&nv_gc_thread_lock);
    for (at = &nv_gc_threads; *at; at = &(*at)->next) {
        if (*at == t) {
            *at = t->next;
            break;
        }
    }
    NV_MUTEX_UNLOCK(&nv_gc_thread_lock);
    nv_cur_thread = 0;
#ifdef _WIN32
    CloseHandle(t->handle);
#endif
    if (t != &nv_main_thread) {
        free(t);
    }
}

static void nv_gc_main_reattach(char *fallbackTop) {
    char *top = nv_gc_stack_top();
    NvThread *t = &nv_main_thread;
    t->stackTop = top ? top : fallbackTop;
    t->sp = 0;
    t->vt = 0;
    t->stopped = 0;
    t->go = 0;
    t->lost = 0;
#ifdef _WIN32
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &t->handle, 0, FALSE,
                    DUPLICATE_SAME_ACCESS);
#else
    t->id = pthread_self();
#endif
    nv_cur_thread = t;
    NV_MUTEX_LOCK(&nv_gc_thread_lock);
    {
        NvThread *p = nv_gc_threads;
        int found = 0;
        while (p) {
            if (p == t) { found = 1; break; }
            p = p->next;
        }
        if (!found) {
            t->next = nv_gc_threads;
            nv_gc_threads = t;
        }
    }
    NV_MUTEX_UNLOCK(&nv_gc_thread_lock);
}

/* --- stopping the world -------------------------------------------- */

#ifndef _WIN32

#if defined(__linux__) && defined(SIGPWR)
#define NV_GC_SIG_SUSPEND SIGPWR
#define NV_GC_SIG_RESUME SIGXCPU
#else
#define NV_GC_SIG_SUSPEND SIGXCPU
#define NV_GC_SIG_RESUME SIGXFSZ
#endif

static void nv_gc_suspend_handler(int sig) {
    NvThread *t = nv_cur_thread;
    sigset_t wait;
    volatile char marker = 0;
    int saved = errno;
    (void)sig;
    if (!t) {
        return;
    }
    t->sp = (char *)&marker;
    sigfillset(&wait);
    sigdelset(&wait, NV_GC_SIG_RESUME);
    NV_ATOMIC_STORE(&t->stopped, 1);
    while (!NV_ATOMIC_LOAD(&t->go)) {
        sigsuspend(&wait);
    }
    NV_ATOMIC_STORE(&t->go, 0);
    NV_ATOMIC_STORE(&t->stopped, 0);
    errno = saved;
}

static void nv_gc_resume_handler(int sig) {
    NvThread *t = nv_cur_thread;
    (void)sig;
    if (t) {
        NV_ATOMIC_STORE(&t->go, 1);
    }
}

static void nv_gc_signals_init(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = nv_gc_suspend_handler;
    sa.sa_flags = SA_RESTART;
    sigemptyset(&sa.sa_mask);
    sigaddset(&sa.sa_mask, NV_GC_SIG_RESUME);
    sigaction(NV_GC_SIG_SUSPEND, &sa, 0);
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = nv_gc_resume_handler;
    sa.sa_flags = SA_RESTART;
    sigemptyset(&sa.sa_mask);
    sigaction(NV_GC_SIG_RESUME, &sa, 0);
}

static void nv_gc_stop_world(NvThread *self) {
    NvThread *t;
    for (t = nv_gc_threads; t; t = t->next) {
        if (t == self) {
            continue;
        }
        t->lost = 0;
        NV_ATOMIC_STORE(&t->stopped, 0);
        if (pthread_kill(t->id, NV_GC_SIG_SUSPEND) != 0) {
            t->lost = 1;
        }
    }
    for (t = nv_gc_threads; t; t = t->next) {
        if (t == self || t->lost) {
            continue;
        }
        while (!NV_ATOMIC_LOAD(&t->stopped)) {
            sched_yield();
        }
    }
}

static void nv_gc_start_world(NvThread *self) {
    NvThread *t;
    for (t = nv_gc_threads; t; t = t->next) {
        if (t == self || t->lost) {
            continue;
        }
        pthread_kill(t->id, NV_GC_SIG_RESUME);
    }
    for (t = nv_gc_threads; t; t = t->next) {
        if (t == self || t->lost) {
            continue;
        }
        while (NV_ATOMIC_LOAD(&t->stopped)) {
            sched_yield();
        }
    }
}

#else /* _WIN32 */

static void nv_gc_signals_init(void) {}

static void nv_gc_stop_world(NvThread *self) {
    NvThread *t;
    for (t = nv_gc_threads; t; t = t->next) {
        if (t == self) {
            continue;
        }
        t->lost = SuspendThread(t->handle) == (DWORD)-1;
    }
    for (t = nv_gc_threads; t; t = t->next) {
        if (t == self || t->lost) {
            continue;
        }
        memset(&t->regs, 0, sizeof(t->regs));
        t->regs.ContextFlags = CONTEXT_FULL;
        if (!GetThreadContext(t->handle, &t->regs)) {
            t->lost = 1;
            continue;
        }
#if defined(_M_X64) || defined(__x86_64__)
        t->sp = (char *)t->regs.Rsp;
#elif defined(_M_ARM64) || defined(__aarch64__)
        t->sp = (char *)t->regs.Sp;
#else
        t->sp = (char *)t->regs.Esp;
#endif
    }
}

static void nv_gc_start_world(NvThread *self) {
    NvThread *t;
    for (t = nv_gc_threads; t; t = t->next) {
        if (t != self && !t->lost) {
            ResumeThread(t->handle);
        }
    }
}

#endif

/* --- flushing TLABs before mark ------------------------------------ */

/* Commits every thread's deferred bump-pointer allocations into the region
 * alloc bitmaps. Detaches `self`'s own TLABs completely so all of `self`'s
 * empty or partial regions can be immediately reclaimed; leaves other stopped
 * threads' owned regions attached so resuming mid-slice is 100% signal-safe. */
static void nv_gc_flush_tlabs(NvThread *self) {
    NvThread *t;
    int kind, cls;
    for (t = nv_gc_threads; t; t = t->next) {
        int isSelf = (t == self);
        for (kind = 0; kind < NV_GC_NKINDS; kind++) {
            for (cls = 0; cls < NV_GC_NCLASSES; cls++) {
                NvTlab *tl = &t->tlab[kind][cls];
                if (!tl->region) {
                    continue;
                }
                nv_gc_commit_tlab(tl);
                tl->fresh = 0;
                if (isSelf) {
                    tl->region->owned = 0;
                    tl->region = 0;
                    tl->runStart = tl->cur = tl->end = 0;
                }
            }
        }
    }
}

/* --- marking ------------------------------------------------------- */

static NV_NOINLINE void nv_gc_mstack_grow(void *cell, size_t sizeKind, NvRegion *r) {
    size_t cap = nv_gc_mstack_cap ? nv_gc_mstack_cap * 2 : (NV_GC_REGION / sizeof(void *));
    size_t bytes = (cap * sizeof(void *) + NV_GC_REGION - 1) & ~(NV_GC_REGION - 1);
    void *base;
    size_t mapped;
    void **grown = (void **)nv_gc_os_map(bytes, &base, &mapped);
    if (!grown) {
        /* OOM-safe fallback: mark region overflowed and rescan later. */
        if (r) {
            r->overflow = 1;
            nv_gc_overflowed = 1;
        }
        return;
    }
    if (nv_gc_mstack) {
        memcpy(grown, nv_gc_mstack, nv_gc_mstack_len * sizeof(void *));
        nv_gc_os_unmap(nv_gc_mstack_base, nv_gc_mstack_mapsize);
    }
    nv_gc_mstack = grown;
    nv_gc_mstack_base = base;
    nv_gc_mstack_mapsize = mapped;
    nv_gc_mstack_cap = cap;
    nv_gc_mstack[nv_gc_mstack_len++] = cell;
    nv_gc_mstack[nv_gc_mstack_len++] = (void *)sizeKind;
}

static inline void nv_gc_mstack_push(void *cell, size_t size, unsigned char kind, NvRegion *r) {
    size_t sizeKind = size | (size_t)kind;
    if (NV_UNLIKELY(nv_gc_mstack_len + 2 > nv_gc_mstack_cap)) {
        nv_gc_mstack_grow(cell, sizeKind, r);
        return;
    }
    nv_gc_mstack[nv_gc_mstack_len++] = cell;
    nv_gc_mstack[nv_gc_mstack_len++] = (void *)sizeKind;
}

static inline void nv_gc_mark_cell(NvRegion *r, size_t idx) {
    size_t w = idx >> 6;
    uint64_t bit = (uint64_t)1 << (idx & 63);
    if (!(r->alloc[w] & bit) || (r->mark[w] & bit)) {
        return;
    }
    r->mark[w] |= bit;
    if (r->kind != NV_GC_ATOMIC) {
        nv_gc_mstack_push(r->cells + idx * r->cellSize, r->cellSize, r->kind, r);
    }
}

/* Marks whatever `a` points into: a cell, or the inside of one.
 * Uses precomputed 32-bit reciprocal multiplication (zero DIV instructions). */
static inline void nv_gc_mark_word_fast(NvRegion ***l1, uintptr_t lo, uintptr_t span, uintptr_t a) {
    NvRegion *r;
    size_t off, idx;
    if (NV_LIKELY(a - lo >= span)) {
        return;
    }
    r = nv_gc_region_of_fast(l1, a);
    if (NV_UNLIKELY(!r || a < (uintptr_t)r->cells)) {
        return;
    }
    off = a - (uintptr_t)r->cells;
    if (NV_UNLIKELY(r->large)) {
        if (off < r->cellSize && !r->markLarge) {
            r->markLarge = 1;
            if (r->kind != NV_GC_ATOMIC) {
                nv_gc_mstack_push(r->cells, r->cellSize, r->kind, r);
            }
        }
        return;
    }
    idx = (size_t)(((uint64_t)off * (uint64_t)r->invMul) >> 32);
    if (NV_LIKELY(idx < r->ncells)) {
        nv_gc_mark_cell(r, idx);
    }
}

static void nv_gc_scan_range(const char *lo, const char *hi) {
    const uintptr_t *p = (const uintptr_t *)(((uintptr_t)lo + sizeof(uintptr_t) - 1) & ~(uintptr_t)(sizeof(uintptr_t) - 1));
    const uintptr_t *end = (const uintptr_t *)((uintptr_t)hi & ~(uintptr_t)(sizeof(uintptr_t) - 1));
    NvRegion ***l1 = nv_gc_l1;
    uintptr_t hlo = nv_gc_lo;
    uintptr_t hspan = nv_gc_hi - hlo;
    for (; p < end; p++) {
        nv_gc_mark_word_fast(l1, hlo, hspan, *p);
    }
}

#define NV_GC_MARK_CHUNK (512 * sizeof(uintptr_t))

static void nv_gc_drain(void) {
    NvRegion ***l1 = nv_gc_l1;
    uintptr_t hlo = nv_gc_lo;
    uintptr_t hspan = nv_gc_hi - hlo;
    for (;;) {
        while (nv_gc_mstack_len) {
            size_t sizeKind = (size_t)nv_gc_mstack[--nv_gc_mstack_len];
            const char *cell = (const char *)nv_gc_mstack[--nv_gc_mstack_len];
            unsigned char kind = (unsigned char)(sizeKind & 3u);
            size_t size = sizeKind & ~(size_t)3u;
            const uintptr_t *p;
            const uintptr_t *end;
            if (NV_UNLIKELY(size > NV_GC_MARK_CHUNK)) {
                nv_gc_mstack_push((void *)(cell + NV_GC_MARK_CHUNK), size - NV_GC_MARK_CHUNK, kind,
                                  nv_gc_region_of_fast(l1, (uintptr_t)cell));
                size = NV_GC_MARK_CHUNK;
            }
            p = (const uintptr_t *)cell;
            end = (const uintptr_t *)(cell + size);
            if (kind == NV_GC_PTRS) {
                /* Aligned pointer/nv slots: skip immediate ints/floats & unaligned words immediately. */
                for (; p < end; p++) {
                    uintptr_t w = *p;
#ifdef NV_NANBOX
                    if (NV_LIKELY(w - hlo >= hspan || (w & 7u) != 0)) {
                        continue;
                    }
#else
                    if (NV_LIKELY((w & 7u) != 0 || w - hlo >= hspan)) {
                        continue;
                    }
#endif
                    nv_gc_mark_word_fast(l1, hlo, hspan, w);
                }
            } else {
                for (; p < end; p++) {
                    nv_gc_mark_word_fast(l1, hlo, hspan, *p);
                }
            }
        }
        if (NV_LIKELY(!nv_gc_overflowed)) {
            break;
        }
        /* Rare OOM-safe fallback: rescan any region whose mark push overflowed. */
        nv_gc_overflowed = 0;
        {
            NvRegion *r;
            for (r = nv_gc_regions; r; r = r->next) {
                if (!r->overflow) {
                    continue;
                }
                r->overflow = 0;
                if (r->large) {
                    if (r->markLarge && r->kind != NV_GC_ATOMIC) {
                        nv_gc_scan_range(r->cells, r->cells + r->cellSize);
                    }
                } else if (r->kind != NV_GC_ATOMIC) {
                    unsigned words = (r->ncells + 63) / 64, w;
                    for (w = 0; w < words; w++) {
                        uint64_t m = r->mark[w];
                        while (m) {
                            unsigned b = (unsigned)nv_gc_ctz(m);
                            size_t idx = (size_t)w * 64 + b;
                            m &= m - 1;
                            nv_gc_scan_range(r->cells + idx * r->cellSize,
                                             r->cells + (idx + 1) * r->cellSize);
                        }
                    }
                }
            }
        }
    }
}

static void nv_gc_ensure_main_stack_top(void) {
    if (!nv_main_thread.stackTop) {
        char *top = nv_gc_stack_top();
        nv_main_thread.stackTop = top ? top : nv_main_stack_fallback;
        if (!nv_main_thread.stackTop) {
            nv_gc_fatal("cannot find the stack of a thread");
        }
    }
}

static void nv_gc_scan_thread_stack(NvThread *t, char *sp) {
    char *lo, *hi;
    char *top;
    if (t->vt && nv_gc_vt_bounds(t->vt, &lo, &hi) && sp >= lo && sp < hi) {
        nv_gc_scan_range(sp, hi);
        return;
    }
    top = t->stackTop ? t->stackTop : (t == &nv_main_thread ? nv_main_stack_fallback : 0);
    if (top && sp < top) {
        nv_gc_scan_range(sp, top);
    }
}

static NV_NOINLINE void nv_gc_scan_self_from_here(NvThread *self) {
    volatile char marker = 0;
    if (self == &nv_main_thread && !self->stackTop) {
        nv_gc_ensure_main_stack_top();
    }
    nv_gc_scan_thread_stack(self, (char *)&marker);
}

static NV_NOINLINE void nv_gc_scan_self(NvThread *self) {
    jmp_buf regs;
#if defined(__GNUC__)
    __builtin_unwind_init();
#endif
    setjmp(regs);
    nv_gc_scan_range((const char *)&regs, (const char *)&regs + sizeof(regs));
    nv_gc_scan_self_from_here(self);
}

static void nv_gc_mark_roots(NvThread *self) {
    NvThread *t;
    NvRootBlock *b;
    int i;
    nv_gc_scan_self(self);
    if (self && self->trapValue) {
        nv_gc_scan_range((const char *)&self->trapValue, (const char *)(&self->trapValue + 1));
    }
    for (t = nv_gc_threads; t; t = t->next) {
        if (t == self || t->lost) {
            continue;
        }
        if (t->trapValue) {
            nv_gc_scan_range((const char *)&t->trapValue, (const char *)(&t->trapValue + 1));
        }
#ifdef _WIN32
        nv_gc_scan_range((const char *)&t->regs, (const char *)&t->regs + sizeof(t->regs));
#endif
        nv_gc_scan_thread_stack(t, t->sp);
    }
    nv_gc_scan_fibers();
    for (b = nv_gc_root_blocks; b; b = b->next) {
        nv_gc_scan_range((const char *)(b + 1), (const char *)(b + 1) + b->size);
    }
    for (i = 0; i < nv_gc_root_len; i++) {
        nv_gc_scan_range((const char *)nv_gc_root_ranges[i].at,
                         (const char *)nv_gc_root_ranges[i].at + nv_gc_root_ranges[i].bytes);
    }
    if (nv_gc_global_count > 0) {
        NvRegion ***l1 = nv_gc_l1;
        uintptr_t hlo = nv_gc_lo;
        uintptr_t hspan = nv_gc_hi - hlo;
        for (i = 0; i < nv_gc_global_count; i++) {
            nv_gc_mark_word_fast(l1, hlo, hspan, (uintptr_t)(*nv_gc_global_slots[i]));
        }
    }
}

/* --- sweeping ------------------------------------------------------ */

static void nv_gc_release(NvRegion *r) {
    size_t span = r->large ? r->mapSize : NV_GC_REGION;
    nv_gc_dir_clear((char *)r, span);
    nv_gc_mapped -= span;
    nv_gc_os_unmap(r->mapBase, r->mapSize);
}

static void nv_gc_sweep(void) {
    NvRegion *r, *next, **at = &nv_gc_regions;
    size_t live = 0;
    size_t spareLimit = nv_gc_threshold / 4;
    int kind, cls;
    if (spareLimit > NV_GC_HOT_SPARE_MAX) {
        spareLimit = NV_GC_HOT_SPARE_MAX;
    }
    for (kind = 0; kind < NV_GC_NKINDS; kind++) {
        for (cls = 0; cls < NV_GC_NCLASSES; cls++) {
            nv_gc_partial[kind][cls] = 0;
        }
    }
    for (r = nv_gc_regions; r; r = next) {
        next = r->next;
        if (r->large) {
            if (r->markLarge) {
                r->markLarge = 0;
                live += r->cellSize;
                at = &r->next;
            } else {
                *at = next;
                nv_gc_release(r);
            }
            continue;
        }
        {
            unsigned words = (r->ncells + 63) / 64, w, count = 0;
            unsigned first = r->ncells;
            for (w = 0; w < words; w++) {
                uint64_t liveBits = r->alloc[w] & r->mark[w];
                r->alloc[w] = liveBits;
                r->mark[w] = 0;
                if (liveBits) {
                    count += (unsigned)nv_gc_popcount(liveBits);
                }
                if (first == r->ncells && liveBits != ~(uint64_t)0) {
                    first = w * 64 + (unsigned)nv_gc_ctz(~liveBits);
                }
            }
            r->nalloc = count;
            r->fresh = 0;
            live += (size_t)count * r->cellSize;
            if (count == 0 && !r->owned) {
                *at = next;
                if (nv_gc_spare_bytes + NV_GC_REGION <= spareLimit) {
                    r->next = nv_gc_spare;
                    nv_gc_spare = r;
                    nv_gc_spare_bytes += NV_GC_REGION;
                } else {
                    nv_gc_release(r);
                }
                continue;
            }
            if (!r->owned) {
                r->cursor = first < r->ncells ? first : r->ncells;
                if (r->cursor < r->ncells) {
                    r->classNext = nv_gc_partial[r->kind][r->cls];
                    nv_gc_partial[r->kind][r->cls] = r;
                } else {
                    r->classNext = 0;
                }
            }
            at = &r->next;
        }
    }
    nv_gc_live = live;
}

/* --- a collection -------------------------------------------------- */

static int nv_gc_thread_count(void) {
    NvThread *t;
    int count = 0;
    for (t = nv_gc_threads; t; t = t->next) {
        count++;
    }
    return count < 1 ? 1 : count;
}

static void nv_gc_collect_locked(void) {
    NvThread *self = nv_cur_thread;
    long long t0;
    if (!nv_gc_enabled || nv_gc_collecting || !self) {
        return;
    }
    nv_gc_collecting = 1;
    t0 = nv_gc_now_us();
    NV_MUTEX_LOCK(&nv_gc_root_lock);
    NV_MUTEX_LOCK(&nv_gc_thread_lock);
    nv_gc_stop_world(self);
    nv_gc_epoch++;
    nv_gc_flush_tlabs(self);
    nv_gc_mark_roots(self);
    nv_gc_drain();
    nv_gc_sweep();
    if (nv_gc_mstack_mapsize > NV_GC_REGION) {
        nv_gc_os_unmap(nv_gc_mstack_base, nv_gc_mstack_mapsize);
        nv_gc_mstack = 0;
        nv_gc_mstack_base = 0;
        nv_gc_mstack_mapsize = 0;
        nv_gc_mstack_cap = 0;
        nv_gc_mstack_len = 0;
    }
    nv_gc_threshold = (nv_gc_live / 100) * nv_gc_growth;
    {
        size_t floor = nv_gc_min_bytes * (size_t)nv_gc_thread_count();
        if (nv_gc_threshold < floor) {
            nv_gc_threshold = floor;
        }
    }
    {
        size_t spareLimit = nv_gc_threshold / 4;
        if (spareLimit > NV_GC_HOT_SPARE_MAX) {
            spareLimit = NV_GC_HOT_SPARE_MAX;
        }
        while (nv_gc_spare && nv_gc_spare_bytes > spareLimit) {
            NvRegion *r = nv_gc_spare;
            nv_gc_spare = r->next;
            nv_gc_spare_bytes -= NV_GC_REGION;
            nv_gc_release(r);
        }
    }
    NV_ATOMIC_STORE(&nv_gc_since, (size_t)0);
    nv_gc_start_world(self);
    NV_MUTEX_UNLOCK(&nv_gc_thread_lock);
    NV_MUTEX_UNLOCK(&nv_gc_root_lock);
    {
        long long took = nv_gc_now_us() - t0;
        nv_gc_count++;
        nv_gc_pause_total_us += took;
        if (took > nv_gc_pause_max_us) {
            nv_gc_pause_max_us = took;
        }
        if (nv_gc_stats_wanted > 1) {
            int threads = 0;
            NvThread *t;
            for (t = nv_gc_threads; t; t = t->next) {
                threads++;
            }
            fprintf(stderr, "[gc] #%lld live %.1f MB, heap %.1f MB, spare %.1f MB, threads %d, pause %.2f ms\n",
                    nv_gc_count, (double)nv_gc_live / 1048576.0, (double)nv_gc_mapped / 1048576.0,
                    (double)nv_gc_spare_bytes / 1048576.0, threads, (double)took / 1000.0);
        }
    }
    nv_gc_collecting = 0;
}

static inline void nv_gc_maybe_collect_locked(void) {
    if (NV_UNLIKELY(NV_ATOMIC_LOAD(&nv_gc_since) >= nv_gc_threshold)) {
        nv_gc_collect_locked();
    }
}

static void nv_gc_collect(void) {
    if (!nv_gc_ready) {
        return;
    }
    NV_MUTEX_LOCK(&nv_gc_lock);
    nv_gc_collect_locked();
    NV_MUTEX_UNLOCK(&nv_gc_lock);
}

static void nv_gc_print_stats(void) {
    fprintf(stderr, "[gc] collections %lld, pause total %.1f ms, max %.1f ms, live %.1f MB, heap peak %.1f MB\n",
            nv_gc_count, (double)nv_gc_pause_total_us / 1000.0, (double)nv_gc_pause_max_us / 1000.0,
            (double)nv_gc_live / 1048576.0, (double)nv_gc_mapped_peak / 1048576.0);
    if (nv_gc_stats_wanted > 2) {
        NvRegion *r;
        size_t large = 0, largeBytes = 0;
        unsigned regions[NV_GC_NKINDS][NV_GC_NCLASSES], cells[NV_GC_NKINDS][NV_GC_NCLASSES];
        const char *knames[NV_GC_NKINDS] = {"scan  ", "ptrs  ", "atomic"};
        int kind, cls;
        memset(regions, 0, sizeof(regions));
        memset(cells, 0, sizeof(cells));
        for (r = nv_gc_regions; r; r = r->next) {
            if (r->large) {
                large++;
                largeBytes += r->cellSize;
            } else {
                regions[r->kind][r->cls]++;
                cells[r->kind][r->cls] += r->nalloc;
            }
        }
        for (kind = 0; kind < NV_GC_NKINDS; kind++) {
            for (cls = 0; cls < NV_GC_NCLASSES; cls++) {
                if (regions[kind][cls]) {
                    fprintf(stderr, "[gc]   %s %5u B: %4u regions, %9u cells, %.1f MB\n", knames[kind],
                            nv_gc_class_size[cls], regions[kind][cls], cells[kind][cls],
                            (double)cells[kind][cls] * nv_gc_class_size[cls] / 1048576.0);
                }
            }
        }
        fprintf(stderr, "[gc]   large: %zu blocks, %.1f MB\n", large, (double)largeBytes / 1048576.0);
    }
}

/* --- initialisation ------------------------------------------------ */

static void nv_gc_ensure_config_locked(void) {
    const char *env;
    if (NV_LIKELY(nv_gc_config_ready)) {
        return;
    }
    nv_gc_config_ready = 1;
    env = getenv("NOVUS_GC");
    if (env && (strcmp(env, "off") == 0 || strcmp(env, "0") == 0)) {
        nv_gc_enabled = 0;
    }
    env = getenv("NOVUS_GC_MIN");
    if (env && atoi(env) > 0) {
        nv_gc_min_bytes = (size_t)atoi(env) << 20;
    }
    env = getenv("NOVUS_GC_GROWTH");
    if (env && atoi(env) > 0) {
        nv_gc_growth = (size_t)atoi(env);
    }
    env = getenv("NOVUS_GC_STATS");
    if (env && env[0] && strcmp(env, "0") != 0) {
        nv_gc_stats_wanted = atoi(env) > 1 ? atoi(env) : 1;
    }
    nv_gc_threshold = nv_gc_min_bytes;
}

static void nv_gc_init(char *top) {
    if (nv_gc_ready) {
        return;
    }
    nv_gc_ready = 1;
    NV_MUTEX_INIT(&nv_gc_lock);
    NV_MUTEX_INIT(&nv_gc_thread_lock);
    NV_MUTEX_INIT(&nv_gc_root_lock);
    nv_gc_threshold = nv_gc_min_bytes;
    /* Attach the main thread using static BSS storage and defer OS stack-top
     * lookup (/proc/self/maps on Linux), getenv() parsing, and signal setup
     * until first heap allocation, GC, or second thread. */
    nv_main_stack_fallback = top;
    nv_main_thread.stackTop = 0;
#ifdef _WIN32
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &nv_main_thread.handle, 0, FALSE,
                    DUPLICATE_SAME_ACCESS);
#else
    nv_main_thread.id = pthread_self();
#endif
    nv_cur_thread = &nv_main_thread;
    nv_gc_threads = &nv_main_thread;
}

/* --- allocation ---------------------------------------------------- */

static NvRegion *nv_gc_large_map_locked(size_t n, int kind) {
    NvRegion *r;
    void *base;
    size_t size, mapped;
    n = (n + 7) & ~(size_t)7;
    size = (NV_GC_LARGE_HEADER + n + NV_GC_REGION - 1) & ~(NV_GC_REGION - 1);
    r = (NvRegion *)nv_gc_os_map(size, &base, &mapped);
    if (!r) {
        nv_gc_fatal("out of memory");
    }
    r->mapBase = base;
    r->mapSize = mapped;
    r->cells = (char *)r + NV_GC_LARGE_HEADER;
    r->cellSize = n;
    r->invMul = 0;
    r->ncells = 1;
    r->nalloc = 1;
    r->cursor = 1;
    r->cls = 0;
    r->kind = (unsigned char)kind;
    r->large = 1;
    r->owned = 0;
    r->fresh = 1;
    r->markLarge = 0;
    r->overflow = 0;
    nv_gc_dir_set((char *)r, size, r);
    nv_gc_mapped += size;
    if (nv_gc_mapped > nv_gc_mapped_peak) {
        nv_gc_mapped_peak = nv_gc_mapped;
    }
    r->next = nv_gc_regions;
    nv_gc_regions = r;
    return r;
}

static NV_NOINLINE void *nv_gc_alloc_large(size_t n, int kind) {
    NvRegion *r;
    void *cells;
    NV_MUTEX_LOCK(&nv_gc_lock);
    nv_gc_ensure_config_locked();
    nv_atomic_add_size(&nv_gc_since, n);
    nv_gc_maybe_collect_locked();
    r = nv_gc_large_map_locked(n, kind);
    cells = r->cells;
    NV_MUTEX_UNLOCK(&nv_gc_lock);
    return cells;
}

static void nv_gc_unlink_region_locked(NvRegion *target) {
    NvRegion **at;
    for (at = &nv_gc_regions; *at; at = &(*at)->next) {
        if (*at == target) {
            *at = target->next;
            return;
        }
    }
}

/* Immediately releases an internal-only large block (e.g. replaced map hash index or ord). */
static void nv_gc_free_large(void *ptr) {
    NvRegion *r;
    if (!ptr) {
        return;
    }
    NV_MUTEX_LOCK(&nv_gc_lock);
    r = nv_gc_region_of((uintptr_t)ptr);
    if (r && r->large && ptr == r->cells) {
        nv_gc_unlink_region_locked(r);
        nv_gc_release(r);
    }
    NV_MUTEX_UNLOCK(&nv_gc_lock);
}

static inline void *nv_alloc_zero_kind(size_t n, int kind);

/* Grows a container's private backing buffer (`*slotPtr`) to `newBytes`,
 * preserving `oldUsed` bytes and leaving the tail zeroed.
 * For large blocks: expands in place via existing slack or Linux `mremap(0)`
 * with zero copy and zero extra RSS, or immediately unmaps the old large block
 * after copying to avoid 2x peak RSS during growth. */
static NV_NOINLINE void *nv_gc_realloc_buf(void **slotPtr, size_t oldUsed, size_t newBytes, int kind) {
    void *oldPtr = *slotPtr;
    if (newBytes <= NV_GC_LARGE) {
        void *p = nv_alloc_zero_kind(newBytes, kind);
        if (oldPtr && oldUsed) {
            memcpy(p, oldPtr, oldUsed);
        }
        *slotPtr = p;
        return p;
    }
    NV_MUTEX_LOCK(&nv_gc_lock);
    {
        NvRegion *r = oldPtr ? nv_gc_region_of((uintptr_t)oldPtr) : 0;
        size_t newAligned = (newBytes + 7) & ~(size_t)7;
        size_t newMap = (NV_GC_LARGE_HEADER + newAligned + NV_GC_REGION - 1) & ~(NV_GC_REGION - 1);
        if (r && r->large && oldPtr == r->cells && r->kind == (unsigned char)kind) {
            if (newMap <= r->mapSize) {
                /* Fits within existing OS mapping - zero syscalls! */
                size_t oldCell = r->cellSize;
                r->cellSize = newAligned;
                if (newAligned > oldCell) {
                    nv_atomic_add_size(&nv_gc_since, newAligned - oldCell);
                }
                if (oldCell > oldUsed) {
                    memset((char *)oldPtr + oldUsed, 0, oldCell - oldUsed);
                }
                if (!r->fresh && newAligned > oldCell) {
                    memset((char *)oldPtr + oldCell, 0, newAligned - oldCell);
                }
                NV_MUTEX_UNLOCK(&nv_gc_lock);
                return oldPtr;
            }
#if defined(__linux__) && defined(MREMAP_MAYMOVE)
            {
                /* In-place mremap (flags == 0): preserves 64 KB alignment, zero copy, zero extra RSS. */
                size_t oldMap = r->mapSize;
                size_t oldCell = r->cellSize;
                void *grown = mremap(r, oldMap, newMap, 0);
                if (grown != MAP_FAILED && grown == (void *)r) {
                    size_t delta = newMap - oldMap;
                    r->mapSize = newMap;
                    r->cellSize = newAligned;
                    if (oldCell > oldUsed) {
                        memset((char *)oldPtr + oldUsed, 0, oldCell - oldUsed);
                    }
                    if (!r->fresh && oldMap > NV_GC_LARGE_HEADER + oldCell) {
                        memset((char *)oldPtr + oldCell, 0, (oldMap - NV_GC_LARGE_HEADER) - oldCell);
                    }
                    nv_gc_dir_set((char *)r + oldMap, delta, r);
                    nv_gc_mapped += delta;
                    if (nv_gc_mapped > nv_gc_mapped_peak) {
                        nv_gc_mapped_peak = nv_gc_mapped;
                    }
                    nv_atomic_add_size(&nv_gc_since, delta);
                    NV_MUTEX_UNLOCK(&nv_gc_lock);
                    return oldPtr;
                }
            }
#endif
            /* Allocate replacement large block, copy live prefix, and unmap old block immediately. */
            {
                NvRegion *nr = nv_gc_large_map_locked(newAligned, kind);
                void *cells = nr->cells;
                if (oldUsed) {
                    memcpy(cells, oldPtr, oldUsed);
                }
                *slotPtr = cells;
                nv_gc_unlink_region_locked(r);
                nv_gc_release(r);
                nv_atomic_add_size(&nv_gc_since, newAligned);
                NV_MUTEX_UNLOCK(&nv_gc_lock);
                return cells;
            }
        }
        /* Growing from small/medium cell or NULL into a large block. */
        {
            NvRegion *nr;
            void *cells;
            nv_atomic_add_size(&nv_gc_since, newAligned);
            nv_gc_maybe_collect_locked();
            nr = nv_gc_large_map_locked(newAligned, kind);
            cells = nr->cells;
            if (oldPtr && oldUsed) {
                memcpy(cells, oldPtr, oldUsed);
            }
            *slotPtr = cells;
            NV_MUTEX_UNLOCK(&nv_gc_lock);
            return cells;
        }
    }
}

static NV_NOINLINE void *nv_alloc_slow(size_t n, int kind, int needZero) {
    NvThread *t = nv_cur_thread;
    NvTlab *tl;
    unsigned cls;
    if (NV_UNLIKELY(!t)) {
        if (!nv_gc_ready) {
            volatile char marker = 0;
            nv_gc_init((char *)&marker + 4096);
            t = nv_cur_thread;
        } else {
            t = nv_gc_thread_attach(0);
        }
    }
    if (n > NV_GC_LARGE) {
        /* Freshly mapped OS pages are already zero-filled. */
        return nv_gc_alloc_large(n, kind);
    }
    cls = nv_gc_class_of[(n + 7) >> 3];
    tl = &t->tlab[kind][cls];
    for (;;) {
        NvRegion *r;
        if (tl->region && nv_gc_take_run(tl)) {
            break;
        }
        NV_MUTEX_LOCK(&nv_gc_lock);
        nv_gc_ensure_config_locked();
        if (tl->region) {
            nv_gc_commit_tlab(tl);
            tl->region->owned = 0;
            tl->region = 0;
            tl->runStart = tl->cur = tl->end = 0;
        }
        nv_gc_maybe_collect_locked();
        r = nv_gc_region_get((int)cls, kind);
        NV_MUTEX_UNLOCK(&nv_gc_lock);
        tl->region = r;
        tl->runStart = tl->cur = tl->end = 0;
    }
    {
        char *p = tl->cur;
        tl->cur = p + tl->cellSize;
        if (needZero && !tl->fresh) {
            memset(p, 0, n);
        }
        return p;
    }
}

/* Compile-time size class lookup when `n` is a constant expression. */
static inline unsigned nv_gc_class_const(size_t n) {
    if (n <= 16) return 0;
    if (n <= 24) return 1;
    if (n <= 32) return 2;
    if (n <= 40) return 3;
    if (n <= 48) return 4;
    if (n <= 56) return 5;
    if (n <= 64) return 6;
    if (n <= 72) return 7;
    if (n <= 80) return 8;
    if (n <= 96) return 9;
    if (n <= 112) return 10;
    if (n <= 128) return 11;
    return nv_gc_class_of[(n + 7) >> 3];
}

/* Ultra-fast bump-pointer allocation (3 instructions on fast path, zero bitmap writes). */
static inline void *nv_alloc_kind(size_t n, int kind) {
    NvThread *t = nv_cur_thread;
    NvTlab *tl;
    char *p;
    unsigned cls;
    if (NV_UNLIKELY(n > NV_GC_LARGE || !t)) {
        return nv_alloc_slow(n, kind, 0);
    }
#ifdef __GNUC__
    cls = __builtin_constant_p(n) ? nv_gc_class_const(n) : nv_gc_class_of[(n + 7) >> 3];
#else
    cls = nv_gc_class_of[(n + 7) >> 3];
#endif
    tl = &t->tlab[kind][cls];
    p = tl->cur;
    if (NV_LIKELY(p < tl->end)) {
        tl->cur = p + tl->cellSize;
        return p;
    }
    return nv_alloc_slow(n, kind, 0);
}

/* Zeroed allocation: skips memset completely on freshly mapped OS regions! */
static inline void *nv_alloc_zero_kind(size_t n, int kind) {
    NvThread *t = nv_cur_thread;
    NvTlab *tl;
    char *p;
    unsigned cls;
    if (NV_UNLIKELY(n > NV_GC_LARGE || !t)) {
        return nv_alloc_slow(n, kind, 1);
    }
#ifdef __GNUC__
    cls = __builtin_constant_p(n) ? nv_gc_class_const(n) : nv_gc_class_of[(n + 7) >> 3];
#else
    cls = nv_gc_class_of[(n + 7) >> 3];
#endif
    tl = &t->tlab[kind][cls];
    p = tl->cur;
    if (NV_LIKELY(p < tl->end)) {
        tl->cur = p + tl->cellSize;
        if (!tl->fresh) {
            memset(p, 0, n);
        }
        return p;
    }
    return nv_alloc_slow(n, kind, 1);
}

static inline void *nv_alloc(size_t n) { return nv_alloc_kind(n, NV_GC_SCAN); }
static inline void *nv_alloc_ptrs(size_t n) { return nv_alloc_kind(n, NV_GC_PTRS); }
static inline void *nv_alloc_ptrs_zero(size_t n) { return nv_alloc_zero_kind(n, NV_GC_PTRS); }
static inline void *nv_alloc_zero(size_t n) { return nv_alloc_zero_kind(n, NV_GC_SCAN); }
static inline void *nv_alloc_atomic(size_t n) { return nv_alloc_kind(n, NV_GC_ATOMIC); }
static inline void *nv_alloc_atomic_zero(size_t n) { return nv_alloc_zero_kind(n, NV_GC_ATOMIC); }

static char *nv_strndup(const char *s, size_t n) {
    char *r = (char *)nv_alloc_atomic(n + 1);
    memcpy(r, s, n);
    r[n] = 0;
    return r;
}

/* Growable string buffers: capacity stored in 4 bytes right before the bytes. */
static char *nv_buf_alloc(size_t cap) {
    char *p = (char *)nv_alloc_atomic(sizeof(unsigned) + cap);
    *(unsigned *)p = (unsigned)cap;
    return p + sizeof(unsigned);
}

static inline size_t nv_buf_cap(const char *s) { return *(const unsigned *)(s - sizeof(unsigned)); }

static size_t nv_gc_used_bytes(void) { return nv_gc_live + NV_ATOMIC_LOAD(&nv_gc_since); }
static size_t nv_gc_heap_bytes(void) { return nv_gc_mapped; }

#endif /* NV_MEMORY_H */
