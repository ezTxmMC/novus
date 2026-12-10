/* nv_values.h - the value representation (NvVal, Offset-NaN-boxing, inline objects, arrays, maps, classes). Part of the Novus runtime; included by novus_rt.h. */
#ifndef NV_VALUES_H
#define NV_VALUES_H

/* ------------------------------------------------------------------ */
/* Values                                                              */
/* ------------------------------------------------------------------ */

enum { NV_NULL = 0, NV_INT, NV_FLOAT, NV_BOOL, NV_STR, NV_ARR, NV_MAP, NV_OBJ };

/* NV_F_STABLE: the bytes of this string are NUL terminated, live as long as
 * the program and nothing will ever write at or past their end. A map can
 * point its key straight at them instead of copying.
 * NV_F_CONCAT: string came from a one-shot concatenation; if appended to
 * again, grow with doubling instead of exact sizing. */
#define NV_F_STABLE 1u
#define NV_F_CONCAT 2u

typedef struct NvVal NvVal;
typedef NvVal *nv;

typedef struct NvArr {
    nv *items;
    int len;
    int cap;
} NvArr;

typedef struct NvEntry {
    const char *key;
    nv val;
} NvEntry;

/* Entries live in insertion order with an open addressing index on top, so
 * lookup and insert are O(1). Iteration (keys, values, for..in, display,
 * json) always sorts first - the compiler depends on that order, and the
 * bootstrap fixpoint depends on the compiler.
 *
 * Two ways to be in key order: `sorted` says the items themselves are, or
 * `ord` (when present) is a block whose first int counts the items it
 * covers and whose following ints list their positions in key order; the
 * items after those are new and not yet placed. Keeping sizeof(NvMap) <= 40
 * is tested by test/runtime/map_order.c. */
typedef struct NvMap {
    NvEntry *items;
    int len;
    int cap;
    int *index;   /* slot -> position + 1 in items, 0 is empty */
    int mask;     /* index capacity - 1 (a power of two), 0 when absent */
    int sorted;   /* whether items are currently in key order (ord absent) */
    int *ord;     /* [count, positions in key order...] or 0, see above */
} NvMap;

typedef struct NvClass NvClass;

/* A value header is 16 bytes. For objects (NV_OBJ), `cls` lives directly in
 * the header and the field slots follow NvVal directly at `(nv *)(v + 1)`:
 * this removes 8 bytes from every object and eliminates a pointer chase on
 * every class check and field read/write.
 *
 * On 64-bit platforms (48-bit user-space addresses), Novus uses Offset-NaN-boxing:
 *   0x0000_0000_0000_0000 .. 0x0000_ffff_ffff_ffff : raw NvVal* heap/static pointer
 *   0x0002_0000_0000_0000 .. 0xfff2_0000_0000_0000 : IEEE-754 double (+ 2^49 offset)
 *   0xfff8_0000_0000_0000 .. 0xffff_ffff_ffff_ffff : 51-bit signed int (biased at 0xfffc...)
 *
 * Every IEEE-754 double (including -0.0, +/-Inf, subnormals, extreme exponents
 * and canonical NaN) lives inline with zero heap allocation and 1-instruction
 * encode/decode. Small integers are strictly order-preserving as uint64_t, so
 * comparisons and sorting work directly without unboxing. Neither floats nor
 * ints can ever overlap the user-space heap address range (< 2^48), giving
 * zero GC false retention from immediate numbers. */
struct NvVal {
    unsigned char type;
    unsigned char owns;   /* NV_STR: s has a capacity header, see nv_buf_cap */
    unsigned short flags; /* NV_F_* */
    int slen;             /* NV_STR: length of s in bytes */
    union {
        long long i;      /* NV_INT (heap fallback) and NV_BOOL */
        double f;         /* NV_FLOAT (32-bit fallback only) */
        const char *s;    /* NV_STR: NUL terminated unless shared buffer grew */
        NvArr *a;         /* NV_ARR */
        NvMap *m;         /* NV_MAP */
        NvClass *cls;     /* NV_OBJ: field slots follow NvVal at (nv *)(v + 1) */
    };
};

/* One slot per field, in class order (see nv_field_index). */
static inline nv *nv_obj_fields(nv v) { return (nv *)(v + 1); }

#if UINTPTR_MAX > 0xffffffffu
#define NV_NANBOX 1
#define NV_IMM_FLOAT 1
#define NV_PTR_MAX       ((uint64_t)0x0001000000000000ULL)
#define NV_DOUBLE_OFFSET ((uint64_t)0x0002000000000000ULL)
#define NV_DOUBLE_SPAN   ((uint64_t)0xfff6000000000000ULL)
#define NV_CANON_NAN     ((uint64_t)0x7ff8000000000000ULL)
#define NV_INT_TAG_MIN   ((uint64_t)0xfff8000000000000ULL)
#define NV_INT_BIAS      ((uint64_t)0xfffc000000000000ULL)
#define NV_TAG_LIMIT     ((long long)1 << 50)
#else
#define NV_TAG_LIMIT     ((long long)1 << 61)
#endif

static inline int nv_is_tagged(nv v) {
#ifdef NV_NANBOX
    return (uint64_t)(uintptr_t)v >= NV_INT_TAG_MIN;
#else
    return ((uintptr_t)v & 1u) != 0;
#endif
}

static inline int nv_is_imm_float(nv v) {
#ifdef NV_NANBOX
    return ((uint64_t)(uintptr_t)v - NV_DOUBLE_OFFSET) < NV_DOUBLE_SPAN;
#else
    (void)v;
    return 0;
#endif
}

static inline int nv_is_ptr(nv v) {
#ifdef NV_NANBOX
    return (uint64_t)(uintptr_t)v < NV_PTR_MAX;
#else
    return ((uintptr_t)v & 7u) == 0;
#endif
}

static inline int nv_type_of(nv v) {
#ifdef NV_NANBOX
    uint64_t w = (uint64_t)(uintptr_t)v;
    if (w < NV_PTR_MAX) {
        return v->type;
    }
    return w >= NV_INT_TAG_MIN ? NV_INT : NV_FLOAT;
#else
    if (nv_is_tagged(v)) {
        return NV_INT;
    }
    return v->type;
#endif
}

static inline uint64_t nv_double_bits(double d) {
    uint64_t bits;
    memcpy(&bits, &d, sizeof bits);
    return bits;
}

static inline double nv_bits_double(uint64_t bits) {
    double d;
    memcpy(&d, &bits, sizeof d);
    return d;
}

/* The immediate word for `d` (always non-zero on 64-bit), or 0 on 32-bit. */
static inline nv nv_float_immediate(double d) {
#ifdef NV_NANBOX
    uint64_t bits = nv_double_bits(d);
    if (NV_UNLIKELY(d != d)) {
        bits = NV_CANON_NAN;
    }
    return (nv)(uintptr_t)(bits + NV_DOUBLE_OFFSET);
#else
    (void)d;
    return 0;
#endif
}

/* The double of an nv of type NV_FLOAT. */
static inline double nv_fval(nv v) {
#ifdef NV_NANBOX
    return nv_bits_double((uint64_t)(uintptr_t)v - NV_DOUBLE_OFFSET);
#else
    return v->f;
#endif
}

/* An integer as a double. A function, because gcc folds `0.0 - (double)n` to
 * `-(double)n` as soon as it sees the conversion - which is -0.0 where IEEE
 * says +0.0 for n == 0. The call hides the conversion from that folding and
 * costs nothing once inlined. */
static inline double nv_i2d(long long n) { return (double)n; }

/* A double as an integer: truncated toward zero. NaN and what does not fit give
 * the lowest integer, which is what x86 gives; C leaves it open, and other
 * processors saturate or give 0 - so the same program would not print the
 * same everywhere. */
static inline long long nv_d2i(double d) {
    if (d >= -9223372036854775808.0 && d < 9223372036854775808.0) {
        return (long long)d;
    }
    return -9223372036854775807LL - 1;
}

static inline long long nv_ival_tagged(nv v) {
#ifdef NV_NANBOX
    return (long long)((uint64_t)(uintptr_t)v - NV_INT_BIAS);
#else
    return (long long)(((intptr_t)v) >> 1);
#endif
}

static inline long long nv_ival(nv v) {
    return nv_is_tagged(v) ? nv_ival_tagged(v) : v->i;
}

static inline int nv_fits_tagged(long long i) {
#ifdef NV_NANBOX
    return ((uint64_t)i + ((uint64_t)1 << 50)) < ((uint64_t)1 << 51);
#else
    return i > -NV_TAG_LIMIT && i < NV_TAG_LIMIT;
#endif
}

static inline nv nv_encode_tagged(long long i) {
#ifdef NV_NANBOX
    return (nv)(uintptr_t)((uint64_t)i + NV_INT_BIAS);
#else
    return (nv)(uintptr_t)(((uintptr_t)i << 1) | 1u);
#endif
}

static const char *nv_display(nv v);
static const char *nv_bin(nv v, int *len);

typedef nv (*NvMethodFn)(nv self, nv *args, int n);

typedef struct NvMethod {
    const char *name;
    int arity;
    NvMethodFn fn;
} NvMethod;

struct NvClass {
    const char *name;
    const char *base;
    NvClass *baseClass;      /* resolved base class, cached on first lookup */
    int isAbstract;
    int isEnum;
    const char **fieldNames;
    const char **fieldTypes;
    int nfields;
    int fieldCap;
    NvMethod *methods;
    int nmethods;
    int methodCap;
    NvMethodFn ctor;
    NvMethodFn resolvedCtor; /* ctor of this class or the nearest base, cached */
    int ctorResolved;
    int ctorArity;
    NvMap *constants; /* enum constants */
    NvArr *constantOrder;
    int *order;              /* field indices sorted by name, built on demand */
    const char **flatTypes;  /* field types in slot order, built on demand */
    signed char *flatKinds;  /* 1 integer, 2 float, 3 string, 0 anything else */
    int totalFields;         /* fields of this class and its bases, -1 until counted */
    nv *defaults;            /* default value per field, built with totalFields */
};

static int nv_class_field_count(NvClass *c);
static const char *nv_field_name_at(NvClass *c, int index, const char **type);
static int nv_field_index(NvClass *c, const char *name);
static nv *nv_class_defaults(NvClass *c);
/* Field indices in name order - display and JSON keep the sorted output the
 * language always had (and the golden tests rely on). */
static int *nv_field_order(NvClass *c, int count);

/* The constant name of an enum object, NULL for anything else. */
static inline const char *nv_obj_name(nv v) {
    if (!v->cls->isEnum) {
        return 0;
    }
    return *(const char **)(nv_obj_fields(v) + nv_class_field_count(v->cls));
}

#endif /* NV_VALUES_H */
