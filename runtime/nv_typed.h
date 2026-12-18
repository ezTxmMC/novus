/* nv_typed.h - unboxed numbers, typed fields, typed array reads and class guards. Part of the Novus runtime; included by novus_rt.h. */
#ifndef NV_TYPED_H
#define NV_TYPED_H

/* ------------------------------------------------------------------ */
/* Declared numbers read out of fields and typed arrays                */
/* ------------------------------------------------------------------ */

#ifdef NV_NANBOX
static NV_NOINLINE NV_COLD NV_NORETURN void nv_unbox_float_fail(nv v) {
    nv_error("expected a float but found %s", nv_type_name(v));
}

static inline double nv_unbox_float(nv v) {
    if (NV_LIKELY(nv_is_imm_float(v))) {
        return nv_fval(v);
    }
    nv_unbox_float_fail(v);
}
#else
static NV_NOINLINE NV_COLD double nv_unbox_float_slow(nv v) {
    if (nv_type_of(v) == NV_FLOAT) {
        return nv_fval(v);
    }
    nv_error("expected a float but found %s", nv_type_name(v));
}

static inline double nv_unbox_float(nv v) {
    return NV_LIKELY(nv_is_imm_float(v)) ? nv_fval(v) : nv_unbox_float_slow(v);
}
#endif

static NV_NOINLINE NV_COLD long long nv_unbox_int_slow(nv v) {
    if (nv_type_of(v) == NV_INT) {
        return nv_ival(v);
    }
    nv_error("expected an integer but found %s", nv_type_name(v));
    return 0;
}

static inline long long nv_unbox_int(nv v) {
    return NV_LIKELY(nv_is_tagged(v)) ? nv_ival_tagged(v) : nv_unbox_int_slow(v);
}

static inline int nv_is_obj_of(nv t, NvClass *cls) {
    return nv_is_ptr(t) && t->type == NV_OBJ && t->cls == cls;
}

/* `target.name()` where the compiler guessed the class of `target`. */
static NV_NOINLINE NV_COLD nv nv_get_field_slow(NvIc *ic, nv t, const char *name) {
    return nv_ic0(ic, t, name);
}

static inline nv nv_get_field(NvIc *ic, nv t, NvClass *cls, int slot, const char *name) {
    if (NV_LIKELY(nv_is_obj_of(t, cls))) {
        return nv_obj_fields(t)[slot];
    }
    return nv_get_field_slow(ic, t, name);
}

static NV_NOINLINE NV_COLD double nv_get_field_float_slow(NvIc *ic, nv t, const char *name) {
    return nv_unbox_float(nv_ic0(ic, t, name));
}

static inline double nv_get_field_float(NvIc *ic, nv t, NvClass *cls, int slot, const char *name) {
    if (NV_LIKELY(nv_is_obj_of(t, cls))) {
        return nv_unbox_float(nv_obj_fields(t)[slot]);
    }
    return nv_get_field_float_slow(ic, t, name);
}

static NV_NOINLINE NV_COLD long long nv_get_field_int_slow(NvIc *ic, nv t, const char *name) {
    return nv_unbox_int(nv_ic0(ic, t, name));
}

static inline long long nv_get_field_int(NvIc *ic, nv t, NvClass *cls, int slot, const char *name) {
    if (NV_LIKELY(nv_is_obj_of(t, cls))) {
        return nv_unbox_int(nv_obj_fields(t)[slot]);
    }
    return nv_get_field_int_slow(ic, t, name);
}

/* Typed field setters: skip nv_ic1, TLS lookup and nv_coerce_kind on fast path. */
static NV_NOINLINE NV_COLD nv nv_set_field_float_slow(NvIc *ic, nv t, const char *name, double val) {
    return nv_ic1(ic, t, name, nv_float(val));
}

static inline nv nv_set_field_float(NvIc *ic, nv t, NvClass *cls, int slot, const char *name, double val) {
    if (NV_LIKELY(nv_is_obj_of(t, cls))) {
        nv_obj_fields(t)[slot] = nv_float(val);
        return nv_nil;
    }
    return nv_set_field_float_slow(ic, t, name, val);
}

static NV_NOINLINE NV_COLD nv nv_set_field_int_slow(NvIc *ic, nv t, const char *name, long long val) {
    return nv_ic1(ic, t, name, nv_int(val));
}

static inline nv nv_set_field_int(NvIc *ic, nv t, NvClass *cls, int slot, const char *name, long long val) {
    if (NV_LIKELY(nv_is_obj_of(t, cls))) {
        nv_obj_fields(t)[slot] = nv_int(val);
        return nv_nil;
    }
    return nv_set_field_int_slow(ic, t, name, val);
}

/* ------------------------------------------------------------------ */
/* A float on one side, any value on the other                         */
/* ------------------------------------------------------------------ */

static inline int nv_numeric_double(nv v, double *d) {
    if (NV_LIKELY(nv_is_imm_float(v))) {
        *d = nv_fval(v);
        return 1;
    }
    if (nv_is_tagged(v)) {
        *d = (double)nv_ival_tagged(v);
        return 1;
    }
    if (!nv_is_num(v)) {
        return 0;
    }
    *d = nv_as_double(v);
    return 1;
}

static NV_NOINLINE NV_COLD NV_NORETURN void nv_mixed_fail_right(nv r, const char *op) {
    nv_error("cannot apply '%s' to float and %s", op, nv_type_name(r));
}

static NV_NOINLINE NV_COLD NV_NORETURN void nv_mixed_fail_left(nv l, const char *op) {
    nv_error("cannot apply '%s' to %s and float", op, nv_type_name(l));
}

#define NV_MIXED_OPERATOR(name, op_text, expr)                              \
    static inline double nv_f##name##_du(double a, nv r) {                  \
        double b;                                                           \
        if (NV_LIKELY(nv_numeric_double(r, &b))) {                          \
            return expr;                                                    \
        }                                                                   \
        nv_mixed_fail_right(r, op_text);                                    \
    }                                                                       \
    static inline double nv_f##name##_ud(nv l, double b) {                  \
        double a;                                                           \
        if (NV_LIKELY(nv_numeric_double(l, &a))) {                          \
            return expr;                                                    \
        }                                                                   \
        nv_mixed_fail_left(l, op_text);                                     \
    }

NV_MIXED_OPERATOR(sub, "-", a - b)
NV_MIXED_OPERATOR(mul, "*", a * b)
NV_MIXED_OPERATOR(div, "/", nv_fdiv(a, b))
NV_MIXED_OPERATOR(mod, "%", nv_fmod_(a, b))

/* ------------------------------------------------------------------ */
/* The numeric natives of the math module on unboxed numbers           */
/* ------------------------------------------------------------------ */

static inline double nv_to_float32(double x) { return (double)(float)x; }
static inline long long nv_floor_int(double x) { return nv_d2i(floor(x)); }
static inline long long nv_ceil_int(double x) { return nv_d2i(ceil(x)); }
static inline long long nv_round_int(double x) { return nv_d2i(floor(x + 0.5)); }
static inline double nv_rsqrt(double x) { return 1.0 / sqrt(x); }
static inline double nv_fclamp(double x, double lo, double hi) {
    return x < lo ? lo : (x > hi ? hi : x);
}
static inline double nv_sigmoid(double x) {
    if (x >= 0.0) {
        double z = exp(-x);
        return 1.0 / (1.0 + z);
    }
    double z = exp(x);
    return z / (1.0 + z);
}
static inline double nv_relu(double x) { return x > 0.0 ? x : 0.0; }
static inline double nv_leaky_relu(double x, double alpha) { return x > 0.0 ? x : alpha * x; }
static inline double nv_silu(double x) { return x * nv_sigmoid(x); }
static inline double nv_gelu(double x) {
    double c = 0.7978845608028654 * (x + 0.044715 * x * x * x);
    return 0.5 * x * (1.0 + tanh(c));
}
static inline double nv_softplus(double x) {
    if (x > 20.0) { return x; }
    if (x < -20.0) { return exp(x); }
    return log1p(exp(x));
}
static inline double nv_elu(double x, double alpha) { return x > 0.0 ? x : alpha * expm1(x); }
static inline double nv_mish(double x) { return x * tanh(nv_softplus(x)); }
static inline double nv_hard_sigmoid(double x) { return nv_fclamp(x * (1.0 / 6.0) + 0.5, 0.0, 1.0); }
static inline double nv_hard_swish(double x) { return x * nv_hard_sigmoid(x); }
static inline double nv_sigmoid_grad(double y) { return y * (1.0 - y); }
static inline double nv_relu_grad(double x) { return x > 0.0 ? 1.0 : 0.0; }
static inline double nv_silu_grad(double x) {
    double s = nv_sigmoid(x);
    return s * (1.0 + x * (1.0 - s));
}
static inline double nv_gelu_grad(double x) {
    double x2 = x * x;
    double k = 0.7978845608028654;
    double u = k * (x + 0.044715 * x * x2);
    double t = tanh(u);
    double du = k * (1.0 + 0.134145 * x2);
    return 0.5 * (1.0 + t) + 0.5 * x * (1.0 - t * t) * du;
}
static inline double nv_tanh_grad(double y) { return 1.0 - y * y; }

/* ------------------------------------------------------------------ */
/* Unboxed primitive local array buffers (NV_GC_ATOMIC, zero boxing)   */
/* ------------------------------------------------------------------ */

static NV_NOINLINE NV_COLD NV_NORETURN void nv_buf_oob(long long i, int len) {
    nv_error("array index %lld out of bounds (size %d)", i, len);
}

typedef struct NvIntBuf {
    long long *items;
    int len;
    int cap;
} NvIntBuf;

typedef struct NvFloatBuf {
    double *items;
    int len;
    int cap;
} NvFloatBuf;

typedef struct NvByteBuf {
    unsigned char *items;
    int len;
    int cap;
} NvByteBuf;

static NV_NOINLINE void nv_ibuf_grow(NvIntBuf *b) {
    int cap = b->cap < 8 ? 8 : b->cap * 2;
    nv_gc_realloc_buf((void **)&b->items, sizeof(long long) * (size_t)b->len,
                      sizeof(long long) * (size_t)cap, NV_GC_ATOMIC);
    b->cap = cap;
}

static inline void nv_ibuf_push(NvIntBuf *b, long long v) {
    if (NV_UNLIKELY(b->len == b->cap)) {
        nv_ibuf_grow(b);
    }
    b->items[b->len++] = v;
}

static inline long long nv_ibuf_get(const NvIntBuf *b, long long i) {
    if (NV_UNLIKELY((unsigned long long)i >= (unsigned long long)b->len)) {
        nv_buf_oob(i, b->len);
    }
    return b->items[i];
}

static inline void nv_ibuf_set(NvIntBuf *b, long long i, long long v) {
    if (NV_UNLIKELY((unsigned long long)i >= (unsigned long long)b->len)) {
        nv_buf_oob(i, b->len);
    }
    b->items[i] = v;
}

static NV_NOINLINE void nv_fbuf_grow(NvFloatBuf *b) {
    int cap = b->cap < 8 ? 8 : b->cap * 2;
    nv_gc_realloc_buf((void **)&b->items, sizeof(double) * (size_t)b->len,
                      sizeof(double) * (size_t)cap, NV_GC_ATOMIC);
    b->cap = cap;
}

static inline void nv_fbuf_push(NvFloatBuf *b, double v) {
    if (NV_UNLIKELY(b->len == b->cap)) {
        nv_fbuf_grow(b);
    }
    b->items[b->len++] = v;
}

static inline double nv_fbuf_get(const NvFloatBuf *b, long long i) {
    if (NV_UNLIKELY((unsigned long long)i >= (unsigned long long)b->len)) {
        nv_buf_oob(i, b->len);
    }
    return b->items[i];
}

static inline void nv_fbuf_set(NvFloatBuf *b, long long i, double v) {
    if (NV_UNLIKELY((unsigned long long)i >= (unsigned long long)b->len)) {
        nv_buf_oob(i, b->len);
    }
    b->items[i] = v;
}

static NV_NOINLINE void nv_bbuf_grow(NvByteBuf *b) {
    int cap = b->cap < 16 ? 16 : b->cap * 2;
    nv_gc_realloc_buf((void **)&b->items, (size_t)b->len, (size_t)cap, NV_GC_ATOMIC);
    b->cap = cap;
}

static inline void nv_bbuf_push(NvByteBuf *b, long long v) {
    if (NV_UNLIKELY(b->len == b->cap)) {
        nv_bbuf_grow(b);
    }
    b->items[b->len++] = (unsigned char)v;
}

static inline long long nv_bbuf_get(const NvByteBuf *b, long long i) {
    if (NV_UNLIKELY((unsigned long long)i >= (unsigned long long)b->len)) {
        nv_buf_oob(i, b->len);
    }
    return (long long)b->items[i];
}

static inline void nv_bbuf_set(NvByteBuf *b, long long i, long long v) {
    if (NV_UNLIKELY((unsigned long long)i >= (unsigned long long)b->len)) {
        nv_buf_oob(i, b->len);
    }
    b->items[i] = (unsigned char)v;
}

#endif /* NV_TYPED_H */
