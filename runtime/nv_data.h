/* nv_data.h - string builder, errors, value constructors, arrays and maps. Part of the Novus runtime; included by novus_rt.h. */
#ifndef NV_DATA_H
#define NV_DATA_H

/* ------------------------------------------------------------------ */
/* Fast stack-buffered integer formatting                              */
/* ------------------------------------------------------------------ */

static const char nv_digits200[201] =
    "0001020304050607080910111213141516171819"
    "2021222324252627282930313233343536373839"
    "4041424344454647484950515253545556575859"
    "6061626364656667686970717273747576777879"
    "8081828384858687888990919293949596979899";

/* Formats `i` into `buf[24]` (NUL-terminated), returning pointer to first char
 * and writing byte length (excluding NUL) to `*outLen`. Zero heap allocations. */
static inline char *nv_fmt_int_buf(long long i, char buf[24], size_t *outLen) {
    char *end = buf + 23;
    char *p = end;
    unsigned long long u = i < 0 ? 0ULL - (unsigned long long)i : (unsigned long long)i;
    *p = 0;
    while (u >= 100ULL) {
        unsigned q = (unsigned)(u % 100ULL) * 2u;
        u /= 100ULL;
        *--p = nv_digits200[q + 1];
        *--p = nv_digits200[q];
    }
    if (u >= 10ULL) {
        unsigned q = (unsigned)u * 2u;
        *--p = nv_digits200[q + 1];
        *--p = nv_digits200[q];
    } else {
        *--p = (char)('0' + (unsigned)u);
    }
    if (i < 0) {
        *--p = '-';
    }
    *outLen = (size_t)(end - p);
    return p;
}

/* ------------------------------------------------------------------ */
/* String builder (with 256-byte inline stack buffer)                  */
/* ------------------------------------------------------------------ */

#define NV_SB_INLINE 256

typedef struct NvSb {
    char *buf;
    int len;
    int cap;
    char inlineBuf[NV_SB_INLINE];
} NvSb;

static inline void nv_sb_init(NvSb *sb) {
    sb->buf = sb->inlineBuf;
    sb->cap = NV_SB_INLINE;
    sb->len = 0;
    sb->inlineBuf[0] = 0;
}

static inline void nv_sb_free(NvSb *sb) {
    if (sb->buf && sb->buf != sb->inlineBuf) {
        free(sb->buf);
    }
    sb->buf = 0;
}

#define NV_SB_MAX_BYTES ((size_t)INT_MAX)

/* defined below */
static NV_NOINLINE NV_COLD NV_NORETURN void nv_error(const char *fmt, ...);

static void nv_check_text_length(size_t bytes) {
    if (NV_UNLIKELY(bytes > NV_SB_MAX_BYTES - 1)) {
        nv_error("text is longer than %lld bytes", (long long)(NV_SB_MAX_BYTES - 1));
    }
}

static NV_NOINLINE void nv_sb_grow(NvSb *sb, size_t needed) {
    size_t cap = (size_t)sb->cap;
    char *grown;
    if (needed > NV_SB_MAX_BYTES) {
        nv_sb_free(sb);
        nv_check_text_length(needed);
    }
    while (cap < needed) {
        cap *= 2;
    }
    if (cap > NV_SB_MAX_BYTES) {
        cap = NV_SB_MAX_BYTES;
    }
    if (sb->buf == sb->inlineBuf) {
        grown = (char *)malloc(cap);
        if (!grown) {
            nv_error("out of memory");
        }
        memcpy(grown, sb->inlineBuf, (size_t)sb->len + 1);
    } else {
        grown = (char *)realloc(sb->buf, cap);
        if (!grown) {
            nv_sb_free(sb);
            nv_error("out of memory");
        }
    }
    sb->buf = grown;
    sb->cap = (int)cap;
}

static inline void nv_sb_addn(NvSb *sb, const char *s, int n) {
    size_t needed = (size_t)sb->len + (size_t)n + 1;
    if (NV_UNLIKELY(needed > (size_t)sb->cap)) {
        nv_sb_grow(sb, needed);
    }
    memcpy(sb->buf + sb->len, s, (size_t)n);
    sb->len += n;
    sb->buf[sb->len] = 0;
}

static inline void nv_sb_add(NvSb *sb, const char *s) { nv_sb_addn(sb, s, (int)strlen(s)); }

static inline void nv_sb_addc(NvSb *sb, char c) {
    if (NV_UNLIKELY(sb->len + 2 > sb->cap)) {
        nv_sb_grow(sb, (size_t)sb->len + 2);
    }
    sb->buf[sb->len++] = c;
    sb->buf[sb->len] = 0;
}

static const char *nv_sb_finish(NvSb *sb) {
    const char *r = nv_strndup(sb->buf, (size_t)sb->len);
    nv_sb_free(sb);
    return r;
}

/* ------------------------------------------------------------------ */
/* Errors                                                              */
/* ------------------------------------------------------------------ */

static NV_TLS jmp_buf *nv_trap = 0;
#define NV_TRAP_MESSAGE_BYTES 4096
static NV_TLS char nv_trap_message[NV_TRAP_MESSAGE_BYTES];
static NV_TLS int nv_trap_failed = 0;
static NV_TLS nv nv_trap_value_fallback = 0;
static NV_TLS int nv_trap_has_value = 0;

static inline nv nv_trap_value_get(void) {
    return nv_cur_thread ? nv_cur_thread->trapValue : nv_trap_value_fallback;
}

static inline void nv_trap_value_set(nv val) {
    if (nv_cur_thread) {
        nv_cur_thread->trapValue = val;
    } else {
        nv_trap_value_fallback = val;
    }
}

/* TLS stack of currently held `sync` locks so `try`/`catch` and `defer`
 * unwind every acquired lock on `longjmp` without deadlocking. */
typedef void (*NvSyncLeaveFn)(void *);
#define NV_SYNC_STACK_MAX 64
static NV_TLS void *nv_sync_locks[NV_SYNC_STACK_MAX];
static NV_TLS NvSyncLeaveFn nv_sync_leave_fn = 0;
static NV_TLS int nv_sync_depth = 0;

static inline int nv_sync_depth_get(void) { return nv_sync_depth; }

static inline void nv_sync_push(void *lock, NvSyncLeaveFn leaveFn) {
    nv_sync_leave_fn = leaveFn;
    if (nv_sync_depth < NV_SYNC_STACK_MAX) {
        nv_sync_locks[nv_sync_depth] = lock;
    }
    nv_sync_depth++;
}

static inline void nv_sync_pop(void) {
    if (nv_sync_depth > 0) {
        nv_sync_depth--;
        if (nv_sync_depth < NV_SYNC_STACK_MAX) {
            nv_sync_locks[nv_sync_depth] = 0;
        }
    }
}

static void nv_sync_unwind_to(int saved) {
    while (nv_sync_depth > saved) {
        nv_sync_depth--;
        if (nv_sync_depth < NV_SYNC_STACK_MAX && nv_sync_leave_fn && nv_sync_locks[nv_sync_depth]) {
            void *l = nv_sync_locks[nv_sync_depth];
            nv_sync_locks[nv_sync_depth] = 0;
            nv_sync_leave_fn(l);
        }
    }
}

/* Optional runtime call trace enabled via NOVUS_TRACE=1. Zero overhead when off. */
#define NV_TRACE_MAX 64
static NV_TLS const char *nv_trace_frames[NV_TRACE_MAX];
static NV_TLS int nv_trace_depth = 0;
static int nv_trace_flag = -1;

static inline int nv_trace_on(void) {
    if (NV_UNLIKELY(nv_trace_flag < 0)) {
        const char *e = getenv("NOVUS_TRACE");
        nv_trace_flag = (e && e[0] && strcmp(e, "0") != 0 && strcmp(e, "off") != 0) ? 1 : 0;
    }
    return nv_trace_flag;
}

static inline void nv_trace_enter(const char *loc) {
    if (NV_UNLIKELY(nv_trace_on())) {
        if (nv_trace_depth < NV_TRACE_MAX) {
            nv_trace_frames[nv_trace_depth] = loc;
        }
        nv_trace_depth++;
    }
}

static inline void nv_trace_leave(void) {
    if (NV_UNLIKELY(nv_trace_flag > 0 && nv_trace_depth > 0)) {
        nv_trace_depth--;
    }
}

static inline int nv_trace_depth_get(void) { return nv_trace_depth; }

static inline void nv_trace_unwind_to(int saved) {
    if (NV_UNLIKELY(nv_trace_depth > saved)) {
        nv_trace_depth = saved;
    }
}

static NV_NOINLINE NV_COLD NV_NORETURN void nv_error(const char *fmt, ...) {
    va_list ap;
    if (nv_trap) {
        va_start(ap, fmt);
        vsnprintf(nv_trap_message, sizeof(nv_trap_message), fmt, ap);
        va_end(ap);
        nv_trap_value_set(0);
        nv_trap_has_value = 0;
        longjmp(*nv_trap, 1);
    }
    fflush(stdout);
    fprintf(stderr, "error: ");
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fprintf(stderr, "\n");
    if (NV_UNLIKELY(nv_trace_on() && nv_trace_depth > 0)) {
        int top = nv_trace_depth < NV_TRACE_MAX ? nv_trace_depth : NV_TRACE_MAX;
        int i;
        fprintf(stderr, "stack trace:\n");
        for (i = top - 1; i >= 0; i--) {
            fprintf(stderr, "  at %s\n", nv_trace_frames[i]);
        }
    }
    nv_terminate(1);
}

typedef struct NvTrapState {
    char *message;
    int failed;
} NvTrapState;

static void nv_trap_save(NvTrapState *state) {
    state->failed = nv_trap_failed;
    state->message = nv_trap_failed ? nv_strndup(nv_trap_message, strlen(nv_trap_message)) : 0;
}

static void nv_trap_restore(const NvTrapState *state) {
    nv_trap_failed = state->failed;
    if (state->message) {
        strcpy(nv_trap_message, state->message);
    }
}

/* ------------------------------------------------------------------ */
/* Constructors                                                        */
/* ------------------------------------------------------------------ */

static NvVal nv_nil_val = {NV_NULL, 0, 0, 0, {0}};
static NvVal nv_true_val = {NV_BOOL, 0, 0, 0, {1}};
static NvVal nv_false_val = {NV_BOOL, 0, 0, 0, {0}};
static NvVal nv_empty_str_val = {NV_STR, 0, NV_F_STABLE, 0, {.s = ""}};
static nv nv_nil = &nv_nil_val;

/* Static table of all 256 single-byte strings: zero heap allocations and zero
 * GC root scanning at startup. */
#define NV_CB1(i) (char)(i), 0
#define NV_CB4(i) NV_CB1(i), NV_CB1((i) + 1), NV_CB1((i) + 2), NV_CB1((i) + 3)
#define NV_CB16(i) NV_CB4(i), NV_CB4((i) + 4), NV_CB4((i) + 8), NV_CB4((i) + 12)
#define NV_CB64(i) NV_CB16(i), NV_CB16((i) + 16), NV_CB16((i) + 32), NV_CB16((i) + 48)
static const char nv_char_bytes[512] = {
    NV_CB64(0), NV_CB64(64), NV_CB64(128), NV_CB64(192)
};
#undef NV_CB1
#undef NV_CB4
#undef NV_CB16
#undef NV_CB64

#define NV_CV1(i) {NV_STR, 0, NV_F_STABLE, 1, {.s = nv_char_bytes + ((i) * 2)}}
#define NV_CV4(i) NV_CV1(i), NV_CV1((i) + 1), NV_CV1((i) + 2), NV_CV1((i) + 3)
#define NV_CV16(i) NV_CV4(i), NV_CV4((i) + 4), NV_CV4((i) + 8), NV_CV4((i) + 12)
#define NV_CV64(i) NV_CV16(i), NV_CV16((i) + 16), NV_CV16((i) + 32), NV_CV16((i) + 48)
static NvVal nv_char_vals[256] = {
    NV_CV64(0), NV_CV64(64), NV_CV64(128), NV_CV64(192)
};
#undef NV_CV1
#undef NV_CV4
#undef NV_CV16
#undef NV_CV64

static inline nv nv_new(int type) {
    nv v = (nv)nv_alloc(sizeof(NvVal));
    v->type = (unsigned char)type;
    v->owns = 0;
    v->flags = 0;
    v->slen = 0;
    v->i = 0;
    return v;
}

static inline nv nv_new_number(int type) {
    nv v = (nv)nv_alloc_atomic(sizeof(NvVal));
    v->type = (unsigned char)type;
    v->owns = 0;
    v->flags = 0;
    v->slen = 0;
    v->i = 0;
    return v;
}

static NV_NOINLINE nv nv_int_heap(long long i) {
    nv v = nv_new_number(NV_INT);
    v->i = i;
    return v;
}

static inline nv nv_int(long long i) {
    if (NV_LIKELY(nv_fits_tagged(i))) {
        return nv_encode_tagged(i);
    }
    return nv_int_heap(i);
}

static int nv_exit_code(nv v) { return nv_type_of(v) == NV_INT ? (int)nv_ival(v) : 0; }

static inline nv nv_float(double f) {
#ifdef NV_NANBOX
    return nv_float_immediate(f);
#else
    nv v = nv_new_number(NV_FLOAT);
    v->f = f;
    return v;
#endif
}

static inline nv nv_bool(int b) { return b ? &nv_true_val : &nv_false_val; }

/* Allocates a single fused NV_GC_ATOMIC block for an immutable NUL-terminated
 * string (NvVal + bytes), returning the nv and writing the byte buffer to `*out`. */
static inline nv nv_str_alloc_fused(int n, char **out) {
    nv v = (nv)nv_alloc_atomic(sizeof(NvVal) + (size_t)n + 1);
    char *bytes = (char *)(v + 1);
    v->type = NV_STR;
    v->owns = 0;
    v->flags = NV_F_STABLE;
    v->slen = n;
    v->s = bytes;
    bytes[n] = 0;
    *out = bytes;
    return v;
}

static inline nv nv_strn(const char *s, int n) {
    nv v;
    char *bytes;
    if (n == 1) {
        return &nv_char_vals[(unsigned char)s[0]];
    }
    if (n <= 0) {
        return &nv_empty_str_val;
    }
    v = nv_str_alloc_fused(n, &bytes);
    memcpy(bytes, s, (size_t)n);
    return v;
}

static inline nv nv_str(const char *s) { return nv_strn(s, (int)strlen(s)); }

static void nv_init_literals(NvVal *vals, const char *const *texts, int n) {
    int i;
    for (i = 0; i < n; i++) {
        vals[i].type = NV_STR;
        vals[i].owns = 0;
        vals[i].flags = NV_F_STABLE;
        vals[i].slen = (int)strlen(texts[i]);
        vals[i].s = texts[i];
    }
}

static inline nv nv_str_own(const char *s, int n) {
    nv v = nv_new(NV_STR);
    v->s = s;
    v->slen = n;
    return v;
}

static inline nv nv_sb_finish_val(NvSb *sb) {
    int len = sb->len;
    nv v = nv_strn(sb->buf, len);
    nv_sb_free(sb);
    return v;
}

static const char *nv_cstr(nv v) {
    if (nv_type_of(v) != NV_STR) {
        return nv_display(v);
    }
    if (v->s[v->slen] == 0) {
        return v->s;
    }
    return nv_strndup(v->s, (size_t)v->slen);
}

/* ------------------------------------------------------------------ */
/* Arrays (fused NvVal + NvArr in one 32-byte NV_GC_PTRS cell)         */
/* ------------------------------------------------------------------ */

typedef struct NvArrBlock {
    NvVal val;
    NvArr arr;
} NvArrBlock;

static inline nv *nv_items_alloc(int cap) {
    return (nv *)nv_alloc_ptrs_zero(sizeof(nv) * (size_t)cap);
}

static inline NvArr *nv_arr_new_cap(int cap) {
    NvArr *a = (NvArr *)nv_alloc_ptrs(sizeof(NvArr));
    a->len = 0;
    a->cap = cap < 0 ? 0 : cap;
    a->items = a->cap > 0 ? nv_items_alloc(a->cap) : 0;
    return a;
}

static inline NvArr *nv_arr_new(void) { return nv_arr_new_cap(0); }

static NV_NOINLINE void nv_arr_grow(NvArr *a) {
    int cap = a->cap < 4 ? 4 : a->cap * 2;
    nv_gc_realloc_buf((void **)&a->items, sizeof(nv) * (size_t)a->len,
                      sizeof(nv) * (size_t)cap, NV_GC_PTRS);
    a->cap = cap;
}

static inline void nv_arr_push(NvArr *a, nv v) {
    if (NV_UNLIKELY(a->len == a->cap)) {
        nv_arr_grow(a);
    }
    a->items[a->len++] = v;
}

static inline nv nv_arr_val_cap(int cap) {
    NvArrBlock *b = (NvArrBlock *)nv_alloc_ptrs(sizeof(NvArrBlock));
    b->val.type = NV_ARR;
    b->val.owns = 0;
    b->val.flags = 0;
    b->val.slen = 0;
    b->val.a = &b->arr;
    b->arr.len = 0;
    b->arr.cap = cap < 0 ? 0 : cap;
    b->arr.items = b->arr.cap > 0 ? nv_items_alloc(b->arr.cap) : 0;
    return &b->val;
}

static inline nv nv_arr(void) { return nv_arr_val_cap(0); }

static nv nv_arr_of(int count, ...) {
    nv v = nv_arr_val_cap(count);
    va_list ap;
    int i;
    va_start(ap, count);
    for (i = 0; i < count; i++) {
        v->a->items[i] = va_arg(ap, nv);
    }
    v->a->len = count;
    va_end(ap);
    return v;
}

/* ------------------------------------------------------------------ */
/* Maps (fused NvVal + NvMap, single-hash lookup/insert, fast hash)    */
/* ------------------------------------------------------------------ */

typedef struct NvMapBlock {
    NvVal val;
    NvMap map;
} NvMapBlock;

static inline unsigned nv_key_hash_n(const char *key, size_t len) {
    const unsigned char *p = (const unsigned char *)key;
    unsigned h = 2166136261u ^ (unsigned)len;
    while (len >= 4) {
        unsigned w;
        memcpy(&w, p, 4);
        h = (h ^ w) * 0x9e3779b1u;
        p += 4;
        len -= 4;
    }
    while (len--) {
        h = (h ^ *p++) * 16777619u;
    }
    h ^= h >> 15;
    h *= 0x85ebca77u;
    h ^= h >> 13;
    h *= 0xc2b2ae3du;
    h ^= h >> 16;
    return h;
}

static inline unsigned nv_key_hash(const char *key) {
    return nv_key_hash_n(key, strlen(key));
}

static inline NvMap *nv_map_new_cap(int cap) {
    NvMap *m = (NvMap *)nv_alloc_ptrs(sizeof(NvMap));
    m->len = 0;
    m->cap = cap < 0 ? 0 : cap;
    m->items = m->cap > 0 ? (NvEntry *)nv_alloc_zero(sizeof(NvEntry) * (size_t)m->cap) : 0;
    m->index = 0;
    m->mask = 0;
    m->sorted = 1;
    m->ord = 0;
    return m;
}

static inline NvMap *nv_map_new(void) { return nv_map_new_cap(0); }

#define NV_MAP_SLOTS_FOR(len) ((len) + 1 + ((len) + 1) / 2)

static void nv_map_reindex(NvMap *m, int slots) {
    int i;
    int *oldIndex = m->index;
    while (slots < NV_MAP_SLOTS_FOR(m->len)) {
        slots *= 2;
    }
    m->mask = slots - 1;
    m->index = (int *)nv_alloc_atomic_zero(sizeof(int) * (size_t)slots);
    for (i = 0; i < m->len; i++) {
        unsigned slot = nv_key_hash(m->items[i].key) & (unsigned)m->mask;
        while (m->index[slot]) {
            slot = (slot + 1) & (unsigned)m->mask;
        }
        m->index[slot] = i + 1;
    }
    if (oldIndex) {
        nv_gc_free_large(oldIndex);
    }
}

#define NV_MAP_LINEAR 8

/* Position of NUL-terminated `key` (with precomputed hash `h`), or -1. */
static inline int nv_map_find_h(NvMap *m, const char *key, unsigned h) {
    unsigned slot;
    if (m->len == 0) {
        return -1;
    }
    if (!m->index) {
        int i;
        if (m->len <= NV_MAP_LINEAR) {
            for (i = 0; i < m->len; i++) {
                const char *ek = m->items[i].key;
                if (ek == key || (ek[0] == key[0] && strcmp(ek, key) == 0)) {
                    return i;
                }
            }
            return -1;
        }
        nv_map_reindex(m, 16);
    }
    slot = h & (unsigned)m->mask;
    while (m->index[slot]) {
        int at = m->index[slot] - 1;
        const char *ek = m->items[at].key;
        if (ek == key || (ek[0] == key[0] && strcmp(ek, key) == 0)) {
            return at;
        }
        slot = (slot + 1) & (unsigned)m->mask;
    }
    return -1;
}

/* Safe equality between a NUL-terminated map key `ek` and a length-delimited
 * string `(key, len)` without ever reading past `ek`'s NUL terminator. */
static inline int nv_cstr_eq_len(const char *ek, const char *s, size_t len) {
    size_t i;
    if (len == 0) {
        return ek[0] == 0;
    }
    if (ek[0] != s[0]) {
        return 0;
    }
    for (i = 1; i < len; i++) {
        if (ek[i] != s[i] || ek[i] == 0) {
            return 0;
        }
    }
    return ek[len] == 0;
}

/* Position of length-delimited `key` (need not be NUL-terminated), or -1. */
static inline int nv_map_find_len(NvMap *m, const char *key, size_t len, unsigned h) {
    unsigned slot;
    if (m->len == 0) {
        return -1;
    }
    if (!m->index) {
        int i;
        if (m->len <= NV_MAP_LINEAR) {
            for (i = 0; i < m->len; i++) {
                const char *ek = m->items[i].key;
                if ((ek == key && ek[len] == 0) || nv_cstr_eq_len(ek, key, len)) {
                    return i;
                }
            }
            return -1;
        }
        nv_map_reindex(m, 16);
    }
    slot = h & (unsigned)m->mask;
    while (m->index[slot]) {
        int at = m->index[slot] - 1;
        const char *ek = m->items[at].key;
        if ((ek == key && ek[len] == 0) || nv_cstr_eq_len(ek, key, len)) {
            return at;
        }
        slot = (slot + 1) & (unsigned)m->mask;
    }
    return -1;
}

static inline int nv_map_find(NvMap *m, const char *key) {
    if (m->len == 0) {
        return -1;
    }
    if (!m->index && m->len <= NV_MAP_LINEAR) {
        int i;
        for (i = 0; i < m->len; i++) {
            const char *ek = m->items[i].key;
            if (ek == key || (ek[0] == key[0] && strcmp(ek, key) == 0)) {
                return i;
            }
        }
        return -1;
    }
    return nv_map_find_h(m, key, nv_key_hash(key));
}

#define NV_MAP_ORD_MIN 64

static inline int nv_map_nord(const NvMap *m) { return m->ord[0]; }
static inline int *nv_map_ord_slots(NvMap *m) { return m->ord + 1; }

static void nv_map_grow_ord(NvMap *m) {
    int *ord, *oldOrd;
    if (!m->ord) {
        return;
    }
    oldOrd = m->ord;
    ord = (int *)nv_alloc_atomic(sizeof(int) * ((size_t)m->cap + 1));
    memcpy(ord, oldOrd, sizeof(int) * ((size_t)nv_map_nord(m) + 1));
    m->ord = ord;
    nv_gc_free_large(oldOrd);
}

static void nv_map_unsort(NvMap *m) {
    int i;
    m->sorted = 0;
    if (m->len - 1 < NV_MAP_ORD_MIN) {
        return;
    }
    m->ord = (int *)nv_alloc_atomic(sizeof(int) * ((size_t)m->cap + 1));
    m->ord[0] = m->len - 1;
    for (i = 0; i < m->len - 1; i++) {
        nv_map_ord_slots(m)[i] = i;
    }
}

static void nv_map_append_h(NvMap *m, const char *key, nv val, unsigned h, int haveHash) {
    unsigned slot;
    if (NV_UNLIKELY(m->len == m->cap)) {
        int cap = m->cap < 4 ? 4 : m->cap * 2;
        nv_gc_realloc_buf((void **)&m->items, sizeof(NvEntry) * (size_t)m->len,
                          sizeof(NvEntry) * (size_t)cap, NV_GC_SCAN);
        m->cap = cap;
        nv_map_grow_ord(m);
    }
    m->items[m->len].key = key;
    m->items[m->len].val = val;
    m->len++;
    if (m->sorted && m->len > 1 && strcmp(m->items[m->len - 2].key, key) > 0) {
        nv_map_unsort(m);
    }
    if (!m->index) {
        if (m->len <= NV_MAP_LINEAR) {
            return;
        }
        nv_map_reindex(m, 16);
        return;
    }
    if (NV_UNLIKELY(NV_MAP_SLOTS_FOR(m->len) > m->mask + 1)) {
        nv_map_reindex(m, m->mask + 1);
        return;
    }
    slot = (haveHash ? h : nv_key_hash(key)) & (unsigned)m->mask;
    while (m->index[slot]) {
        slot = (slot + 1) & (unsigned)m->mask;
    }
    m->index[slot] = m->len;
}

static void nv_map_set_static(NvMap *m, const char *key, nv val) {
    unsigned h = 0;
    int haveHash = 0;
    int at;
    if (m->index || m->len >= NV_MAP_LINEAR) {
        h = nv_key_hash(key);
        haveHash = 1;
        at = nv_map_find_h(m, key, h);
    } else {
        at = nv_map_find(m, key);
    }
    if (at >= 0) {
        m->items[at].val = val;
        return;
    }
    nv_map_append_h(m, key, val, h, haveHash);
}

static void nv_map_set(NvMap *m, const char *key, nv val) {
    size_t klen = strlen(key);
    unsigned h = 0;
    int haveHash = 0;
    int at;
    if (m->index || m->len >= NV_MAP_LINEAR) {
        h = nv_key_hash_n(key, klen);
        haveHash = 1;
        at = nv_map_find_h(m, key, h);
    } else {
        at = nv_map_find(m, key);
    }
    if (at >= 0) {
        m->items[at].val = val;
        return;
    }
    nv_map_append_h(m, nv_strndup(key, klen), val, h, haveHash);
}

static inline nv nv_map_key_view(const char *key) {
    nv v = nv_new(NV_STR);
    v->flags = NV_F_STABLE;
    v->s = key;
    v->slen = (int)strlen(key);
    return v;
}

/* 1-entry TLS last-lookup cache for repeated map.has(k) / m[k] / m[k] = v
 * on the same map & string value. Validated by pointer identity + GC epoch. */
static NV_TLS NvMap *nv_mlast_m = 0;
static NV_TLS nv nv_mlast_k = 0;
static NV_TLS const char *nv_mlast_ek = 0;
static NV_TLS int nv_mlast_at = -1;
static NV_TLS long long nv_mlast_epoch = -1;

/* Effective NUL-terminated length of a map key so hash and strcmp always agree
 * even when a string value contains an embedded NUL byte. */
static inline size_t nv_map_key_len(const char *s, size_t slen) {
    const char *nul = slen > 0 ? (const char *)memchr(s, 0, slen) : 0;
    return nul ? (size_t)(nul - s) : slen;
}

static inline void nv_map_set_key(NvMap *m, nv key, nv val) {
    if (NV_LIKELY(nv_is_ptr(key) && key->type == NV_STR)) {
        size_t klen;
        unsigned h = 0;
        int haveHash = 0;
        int at;
        if (NV_LIKELY(m == nv_mlast_m && key == nv_mlast_k && nv_mlast_epoch == nv_gc_epoch)) {
            int cat = nv_mlast_at;
            if (NV_LIKELY((unsigned)cat < (unsigned)m->len && m->items[cat].key == nv_mlast_ek)) {
                m->items[cat].val = val;
                return;
            }
        }
        klen = nv_map_key_len(key->s, (size_t)key->slen);
        if (m->index || m->len >= NV_MAP_LINEAR) {
            h = nv_key_hash_n(key->s, klen);
            haveHash = 1;
        }
        if (key->flags & NV_F_STABLE) {
            at = haveHash ? nv_map_find_h(m, key->s, h) : nv_map_find(m, key->s);
            if (at >= 0) {
                m->items[at].val = val;
            } else {
                at = m->len;
                nv_map_append_h(m, key->s, val, h, haveHash);
            }
        } else {
            at = haveHash ? nv_map_find_len(m, key->s, klen, h) : nv_map_find_len(m, key->s, klen, 0);
            if (at >= 0) {
                m->items[at].val = val;
            } else {
                at = m->len;
                nv_map_append_h(m, nv_strndup(key->s, klen), val, h, haveHash);
            }
        }
        nv_mlast_m = m;
        nv_mlast_k = key;
        nv_mlast_at = at;
        nv_mlast_ek = m->items[at].key;
        nv_mlast_epoch = nv_gc_epoch;
        return;
    }
    nv_map_set(m, nv_display(key), val);
}

static inline nv nv_map_get_str(NvMap *m, nv key) {
    size_t klen;
    int at;
    if (m->len == 0) {
        return 0;
    }
    if (NV_LIKELY(m == nv_mlast_m && key == nv_mlast_k && nv_mlast_epoch == nv_gc_epoch)) {
        int cat = nv_mlast_at;
        if (NV_LIKELY((unsigned)cat < (unsigned)m->len && m->items[cat].key == nv_mlast_ek)) {
            return m->items[cat].val;
        }
    }
    klen = nv_map_key_len(key->s, (size_t)key->slen);
    if (!m->index && m->len <= NV_MAP_LINEAR) {
        at = nv_map_find_len(m, key->s, klen, 0);
    } else {
        unsigned h = nv_key_hash_n(key->s, klen);
        at = (key->flags & NV_F_STABLE) ? nv_map_find_h(m, key->s, h)
                                        : nv_map_find_len(m, key->s, klen, h);
    }
    if (at >= 0) {
        nv_mlast_m = m;
        nv_mlast_k = key;
        nv_mlast_at = at;
        nv_mlast_ek = m->items[at].key;
        nv_mlast_epoch = nv_gc_epoch;
        return m->items[at].val;
    }
    return 0;
}

static inline nv nv_map_get(NvMap *m, const char *key) {
    int at = nv_map_find(m, key);
    return at >= 0 ? m->items[at].val : 0;
}

static inline int nv_map_has(NvMap *m, const char *key) { return nv_map_find(m, key) >= 0; }

static inline int nv_map_has_val(NvMap *m, nv key) {
    if (NV_LIKELY(nv_is_ptr(key) && key->type == NV_STR)) {
        return nv_map_get_str(m, key) != 0;
    }
    return nv_map_find(m, nv_display(key)) >= 0;
}

static unsigned nv_map_slot_of(NvMap *m, int at) {
    unsigned slot = nv_key_hash(m->items[at].key) & (unsigned)m->mask;
    while (m->index[slot] != at + 1) {
        slot = (slot + 1) & (unsigned)m->mask;
    }
    return slot;
}

static void nv_map_index_close(NvMap *m, unsigned hole) {
    unsigned next = (hole + 1) & (unsigned)m->mask;
    while (m->index[next]) {
        unsigned wanted = nv_key_hash(m->items[m->index[next] - 1].key) & (unsigned)m->mask;
        unsigned probed = (next - wanted) & (unsigned)m->mask;
        unsigned gap = (next - hole) & (unsigned)m->mask;
        if (probed >= gap) {
            m->index[hole] = m->index[next];
            hole = next;
        }
        next = (next + 1) & (unsigned)m->mask;
    }
    m->index[hole] = 0;
}

static void nv_map_drop_ord(NvMap *m) {
    if (m->ord) {
        nv_gc_free_large(m->ord);
        m->ord = 0;
    }
    m->sorted = 0;
}

static void nv_map_remove(NvMap *m, const char *key) {
    int at = nv_map_find(m, key);
    if (nv_mlast_m == m) {
        nv_mlast_m = 0;
    }
    int last;
    if (at < 0) {
        return;
    }
    last = m->len - 1;
    if (m->ord && (at != last || last < nv_map_nord(m))) {
        nv_map_drop_ord(m);
    }
    if (m->index) {
        nv_map_index_close(m, nv_map_slot_of(m, at));
    }
    if (at != last) {
        if (m->index) {
            m->index[nv_map_slot_of(m, last)] = at + 1;
        }
        m->items[at] = m->items[last];
        m->sorted = 0;
    }
    memset(m->items + last, 0, sizeof(NvEntry));
    m->len--;
}

static int nv_entry_cmp(const void *a, const void *b) {
    return strcmp(((const NvEntry *)a)->key, ((const NvEntry *)b)->key);
}

#define NV_MAP_INSERT_MAX 32

static int nv_map_ord_lower_bound(NvMap *m, const char *key) {
    int low = 0;
    int high = nv_map_nord(m);
    while (low < high) {
        int mid = low + (high - low) / 2;
        if (strcmp(m->items[nv_map_ord_slots(m)[mid]].key, key) < 0) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return low;
}

static void nv_map_ord_place_pending(NvMap *m) {
    while (nv_map_nord(m) < m->len) {
        int covered = nv_map_nord(m);
        int slot = nv_map_ord_lower_bound(m, m->items[covered].key);
        int *slots = nv_map_ord_slots(m);
        memmove(slots + slot + 1, slots + slot, sizeof(int) * (size_t)(covered - slot));
        slots[slot] = covered;
        m->ord[0] = covered + 1;
    }
}

static inline int nv_map_in_order(NvMap *m) { return m->ord ? nv_map_nord(m) == m->len : m->sorted; }

static void nv_map_sort_items(NvMap *m) {
    if (m->len <= 16) {
        int i, j;
        for (i = 1; i < m->len; i++) {
            NvEntry cur = m->items[i];
            for (j = i; j > 0 && strcmp(m->items[j - 1].key, cur.key) > 0; j--) {
                m->items[j] = m->items[j - 1];
            }
            m->items[j] = cur;
        }
    } else {
        qsort(m->items, (size_t)m->len, sizeof(NvEntry), nv_entry_cmp);
    }
    m->sorted = 1;
    if (m->ord) {
        nv_gc_free_large(m->ord);
        m->ord = 0;
    }
    if (m->index) {
        nv_map_reindex(m, m->mask + 1);
    }
}

static void nv_map_order(NvMap *m) {
    if (nv_map_in_order(m)) {
        return;
    }
    if (m->ord && m->len - nv_map_nord(m) <= NV_MAP_INSERT_MAX) {
        nv_map_ord_place_pending(m);
        return;
    }
    nv_map_sort_items(m);
}

static inline NvEntry *nv_map_nth(NvMap *m, int i) { return m->items + (m->ord ? nv_map_ord_slots(m)[i] : i); }

static inline nv nv_map_val_cap(int cap) {
    NvMapBlock *b = (NvMapBlock *)nv_alloc_ptrs(sizeof(NvMapBlock));
    b->val.type = NV_MAP;
    b->val.owns = 0;
    b->val.flags = 0;
    b->val.slen = 0;
    b->val.m = &b->map;
    b->map.len = 0;
    b->map.cap = cap < 0 ? 0 : cap;
    b->map.items = b->map.cap > 0 ? (NvEntry *)nv_alloc_zero(sizeof(NvEntry) * (size_t)b->map.cap) : 0;
    b->map.index = 0;
    b->map.mask = 0;
    b->map.sorted = 1;
    b->map.ord = 0;
    return &b->val;
}

static inline nv nv_map(void) { return nv_map_val_cap(0); }

static nv nv_map_of(int pairs, ...) {
    nv v = nv_map_val_cap(pairs);
    va_list ap;
    int i;
    va_start(ap, pairs);
    for (i = 0; i < pairs; i++) {
        nv k = va_arg(ap, nv);
        nv val = va_arg(ap, nv);
        nv_map_set_key(v->m, k, val);
    }
    va_end(ap);
    return v;
}

#endif /* NV_DATA_H */
