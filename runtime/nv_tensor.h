/* nv_tensor.h - GC-managed 64-byte aligned f32/f64 tensors and SIMD/BLAS AI math natives.
 * Part of the Novus runtime; included by novus_rt.h. */
#ifndef NV_TENSOR_H
#define NV_TENSOR_H

#include "nv_tensor_simd.h"
#include "nv_tensor_gemm.h"

#define NV_TENSOR_MAGIC 0x4E56544Eu
#define NV_TENSOR_F32 0
#define NV_TENSOR_F64 1

typedef struct NvTensorHdr {
    uint32_t magic;
    int dtype;
    int rows;
    int cols;
    int len;
    int dataOff;
    int ndim;
    int pad;
} NvTensorHdr;

static inline float *nv_tensor_f32(NvTensorHdr *h) {
    return (float *)((char *)h + h->dataOff);
}

static inline double *nv_tensor_f64(NvTensorHdr *h) {
    return (double *)((char *)h + h->dataOff);
}

static NV_NOINLINE NV_COLD NV_NORETURN void nv_tensor_invalid(const char *msg) {
    nv_error("%s", msg);
}

static inline NvTensorHdr *nv_tensor_hdr(nv v) {
    if (NV_LIKELY(nv_is_ptr(v) && v->type == NV_OBJ && v->cls && v->cls->nfields > 0)) {
        v = nv_obj_fields(v)[0];
    }
    if (NV_UNLIKELY(!nv_is_ptr(v) || v->type != NV_STR || v->slen < (int)sizeof(NvTensorHdr))) {
        nv_tensor_invalid("expected a Tensor");
    }
    NvTensorHdr *h = (NvTensorHdr *)(void *)v->s;
    if (NV_UNLIKELY(h->magic != NV_TENSOR_MAGIC)) {
        nv_tensor_invalid("invalid Tensor handle");
    }
    return h;
}

static nv nv_tensor_alloc(int rows, int cols, int ndim, int dtype, int zeroInit) {
    if (rows < 0 || cols < 0) {
        nv_error("tensor dimensions must be non-negative (got %d x %d)", rows, cols);
    }
    long long len64 = (long long)rows * (long long)cols;
    if (len64 > 268435456LL) {
        nv_error("tensor too large (%lld elements)", len64);
    }
    int len = (int)len64;
    size_t elemSize = (dtype == NV_TENSOR_F64) ? sizeof(double) : sizeof(float);
    size_t total = sizeof(NvTensorHdr) + 64u + (size_t)len * elemSize;
    char *raw = (char *)(zeroInit ? nv_alloc_atomic_zero(total) : nv_alloc_atomic(total));
    uintptr_t aligned = ((uintptr_t)(raw + sizeof(NvTensorHdr)) + 63u) & ~(uintptr_t)63u;
    NvTensorHdr *h = (NvTensorHdr *)(void *)raw;
    h->magic = NV_TENSOR_MAGIC;
    h->dtype = dtype;
    h->rows = rows;
    h->cols = cols;
    h->len = len;
    h->dataOff = (int)(aligned - (uintptr_t)raw);
    h->ndim = ndim;
    h->pad = 0;
    nv v = nv_new(NV_STR);
    v->s = raw;
    v->slen = (int)sizeof(NvTensorHdr);
    v->owns = 0;
    return v;
}

/* ------------------------------------------------------------------ */
/* Creation, initialization & inspection                               */
/* ------------------------------------------------------------------ */

static nv nv_tensor_zeros(nv rowsV, nv colsV, nv dtypeV) {
    int r = (int)nv_as_int(rowsV), c = (int)nv_as_int(colsV), dt = (int)nv_as_int(dtypeV);
    return nv_tensor_alloc(r, c, (r == 1 && dt >= 2) ? 1 : 2, dt & 1, 1);
}

static nv nv_tensor_full(nv rowsV, nv colsV, nv valV, nv dtypeV) {
    int r = (int)nv_as_int(rowsV), c = (int)nv_as_int(colsV), dt = (int)nv_as_int(dtypeV) & 1;
    double val = nv_as_double(valV);
    nv out = nv_tensor_alloc(r, c, 2, dt, 0);
    NvTensorHdr *h = nv_tensor_hdr(out);
    int i;
    if (dt == NV_TENSOR_F64) {
        double *d = nv_tensor_f64(h);
        for (i = 0; i < h->len; i++) d[i] = val;
    } else {
        float *f = nv_tensor_f32(h), fv = (float)val;
        for (i = 0; i < h->len; i++) f[i] = fv;
    }
    return out;
}

static nv nv_tensor_arange(nv startV, nv endV, nv stepV) {
    double s = nv_as_double(startV), e = nv_as_double(endV), st = nv_as_double(stepV);
    if (st == 0.0) nv_error("tensor.arange: step must not be 0");
    int n = 0;
    if ((st > 0.0 && e > s) || (st < 0.0 && e < s)) {
        n = (int)ceil((e - s) / st);
        if (n < 0) n = 0;
    }
    nv out = nv_tensor_alloc(1, n, 1, NV_TENSOR_F32, 0);
    float *f = nv_tensor_f32(nv_tensor_hdr(out));
    int i;
    for (i = 0; i < n; i++) f[i] = (float)(s + (double)i * st);
    return out;
}

static nv nv_tensor_from_array(nv rowsV, nv colsV, nv arrV, nv dtypeV) {
    NvArr *a = nv_iter_live(arrV);
    int r = (int)nv_as_int(rowsV), c = (int)nv_as_int(colsV), dt = (int)nv_as_int(dtypeV) & 1;
    int ndim = 2;
    if (r <= 0 && c <= 0) { r = 1; c = a->len; ndim = 1; }
    if ((long long)r * (long long)c != (long long)a->len) {
        nv_error("tensor shape %dx%d does not match array length %d", r, c, a->len);
    }
    nv out = nv_tensor_alloc(r, c, ndim, dt, 0);
    NvTensorHdr *h = nv_tensor_hdr(out);
    int i;
    if (dt == NV_TENSOR_F64) {
        double *d = nv_tensor_f64(h);
        for (i = 0; i < h->len; i++) d[i] = nv_as_double(a->items[i]);
    } else {
        float *f = nv_tensor_f32(h);
        for (i = 0; i < h->len; i++) f[i] = (float)nv_as_double(a->items[i]);
    }
    return out;
}

static inline uint64_t nv_splitmix64(uint64_t *st) {
    uint64_t z = (*st += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

static nv nv_tensor_randn(nv rowsV, nv colsV, nv scaleV, nv seedV) {
    int r = (int)nv_as_int(rowsV), c = (int)nv_as_int(colsV);
    double scale = nv_as_double(scaleV);
    uint64_t st = (uint64_t)nv_as_int(seedV) ^ 0x517cc1b727220a95ULL;
    nv out = nv_tensor_alloc(r, c, 2, NV_TENSOR_F32, 0);
    NvTensorHdr *h = nv_tensor_hdr(out);
    float *f = nv_tensor_f32(h);
    int i = 0;
    while (i < h->len) {
        double u1 = ((double)(nv_splitmix64(&st) >> 11) + 0.5) * (1.0 / 9007199254740992.0);
        double u2 = ((double)(nv_splitmix64(&st) >> 11) + 0.5) * (1.0 / 9007199254740992.0);
        double mag = sqrt(-2.0 * log(u1)) * scale;
        double ang = 6.2831853071795864769 * u2;
        f[i++] = (float)(mag * cos(ang));
        if (i < h->len) f[i++] = (float)(mag * sin(ang));
    }
    return out;
}

static nv nv_tensor_rows(nv t) { return nv_int(nv_tensor_hdr(t)->rows); }
static nv nv_tensor_cols(nv t) { return nv_int(nv_tensor_hdr(t)->cols); }
static nv nv_tensor_len(nv t) { return nv_int(nv_tensor_hdr(t)->len); }
static nv nv_tensor_dtype(nv t) { return nv_str(nv_tensor_hdr(t)->dtype == NV_TENSOR_F64 ? "f64" : "f32"); }
static nv nv_tensor_byte_len(nv t) {
    NvTensorHdr *h = nv_tensor_hdr(t);
    return nv_int((long long)h->len * (h->dtype == NV_TENSOR_F64 ? 8LL : 4LL));
}
static nv nv_tensor_data_ptr(nv t) {
    NvTensorHdr *h = nv_tensor_hdr(t);
    return nv_int((long long)(uintptr_t)((char *)h + h->dataOff));
}

static inline double nv_tensor_get_raw(nv t, long long i) {
    NvTensorHdr *h = nv_tensor_hdr(t);
    if (NV_UNLIKELY((unsigned long long)i >= (unsigned long long)h->len)) {
        nv_error("tensor index %lld out of bounds (%d)", i, h->len);
    }
    return h->dtype == NV_TENSOR_F64 ? nv_tensor_f64(h)[i] : (double)nv_tensor_f32(h)[i];
}

static inline nv nv_tensor_set_raw(nv t, long long i, double val) {
    NvTensorHdr *h = nv_tensor_hdr(t);
    if (NV_UNLIKELY((unsigned long long)i >= (unsigned long long)h->len)) {
        nv_error("tensor index %lld out of bounds (%d)", i, h->len);
    }
    if (h->dtype == NV_TENSOR_F64) nv_tensor_f64(h)[i] = val;
    else nv_tensor_f32(h)[i] = (float)val;
    return nv_nil;
}

static inline double nv_tensor_at_raw(nv t, long long r, long long c) {
    NvTensorHdr *h = nv_tensor_hdr(t);
    if (NV_UNLIKELY((unsigned long long)r >= (unsigned long long)h->rows || (unsigned long long)c >= (unsigned long long)h->cols)) {
        nv_error("tensor index (%lld, %lld) out of bounds (%d x %d)", r, c, h->rows, h->cols);
    }
    long long idx = r * (long long)h->cols + c;
    return h->dtype == NV_TENSOR_F64 ? nv_tensor_f64(h)[idx] : (double)nv_tensor_f32(h)[idx];
}

static inline nv nv_tensor_put_raw(nv t, long long r, long long c, double val) {
    NvTensorHdr *h = nv_tensor_hdr(t);
    if (NV_UNLIKELY((unsigned long long)r >= (unsigned long long)h->rows || (unsigned long long)c >= (unsigned long long)h->cols)) {
        nv_error("tensor index (%lld, %lld) out of bounds (%d x %d)", r, c, h->rows, h->cols);
    }
    long long idx = r * (long long)h->cols + c;
    if (h->dtype == NV_TENSOR_F64) nv_tensor_f64(h)[idx] = val;
    else nv_tensor_f32(h)[idx] = (float)val;
    return nv_nil;
}

static nv nv_tensor_get(nv t, nv idxV) { return nv_float(nv_tensor_get_raw(t, nv_as_int(idxV))); }
static nv nv_tensor_set(nv t, nv idxV, nv valV) { return nv_tensor_set_raw(t, nv_as_int(idxV), nv_as_double(valV)); }
static nv nv_tensor_at(nv t, nv rV, nv cV) { return nv_float(nv_tensor_at_raw(t, nv_as_int(rV), nv_as_int(cV))); }
static nv nv_tensor_put(nv t, nv rV, nv cV, nv valV) { return nv_tensor_put_raw(t, nv_as_int(rV), nv_as_int(cV), nv_as_double(valV)); }

static nv nv_tensor_to_array(nv t) {
    NvTensorHdr *h = nv_tensor_hdr(t);
    nv arr = nv_arr_val_cap(h->len);
    int i;
    if (h->dtype == NV_TENSOR_F64) {
        double *d = nv_tensor_f64(h);
        for (i = 0; i < h->len; i++) arr->a->items[i] = nv_float(d[i]);
    } else {
        float *f = nv_tensor_f32(h);
        for (i = 0; i < h->len; i++) arr->a->items[i] = nv_float((double)f[i]);
    }
    arr->a->len = h->len;
    return arr;
}

static nv nv_tensor_clone(nv t) {
    NvTensorHdr *h = nv_tensor_hdr(t);
    nv out = nv_tensor_alloc(h->rows, h->cols, h->ndim, h->dtype, 0);
    NvTensorHdr *oh = nv_tensor_hdr(out);
    size_t bytes = (size_t)h->len * (h->dtype == NV_TENSOR_F64 ? sizeof(double) : sizeof(float));
    memcpy((char *)oh + oh->dataOff, (char *)h + h->dataOff, bytes);
    return out;
}

static nv nv_tensor_reshape(nv t, nv rowsV, nv colsV) {
    NvTensorHdr *h = nv_tensor_hdr(t);
    int r = (int)nv_as_int(rowsV), c = (int)nv_as_int(colsV);
    if ((long long)r * (long long)c != (long long)h->len) {
        nv_error("cannot reshape tensor of length %d to %dx%d", h->len, r, c);
    }
    nv out = nv_tensor_alloc(r, c, 2, h->dtype, 0);
    NvTensorHdr *oh = nv_tensor_hdr(out);
    size_t bytes = (size_t)h->len * (h->dtype == NV_TENSOR_F64 ? sizeof(double) : sizeof(float));
    memcpy((char *)oh + oh->dataOff, (char *)h + h->dataOff, bytes);
    return out;
}

static nv nv_tensor_transpose(nv t) {
    NvTensorHdr *h = nv_tensor_hdr(t);
    int R = h->rows, C = h->cols, i, j, ii, jj;
    nv out = nv_tensor_alloc(C, R, 2, h->dtype, 0);
    NvTensorHdr *oh = nv_tensor_hdr(out);
    if (h->dtype == NV_TENSOR_F64) {
        const double *s = nv_tensor_f64(h);
        double *d = nv_tensor_f64(oh);
        for (i = 0; i < R; i += 16) for (j = 0; j < C; j += 16) {
            int im = (i + 16 < R) ? i + 16 : R, jm = (j + 16 < C) ? j + 16 : C;
            for (ii = i; ii < im; ii++) for (jj = j; jj < jm; jj++) d[(size_t)jj * (size_t)R + (size_t)ii] = s[(size_t)ii * (size_t)C + (size_t)jj];
        }
    } else {
        const float *s = nv_tensor_f32(h);
        float *d = nv_tensor_f32(oh);
        for (i = 0; i < R; i += 32) for (j = 0; j < C; j += 32) {
            int im = (i + 32 < R) ? i + 32 : R, jm = (j + 32 < C) ? j + 32 : C;
            for (ii = i; ii < im; ii++) for (jj = j; jj < jm; jj++) d[(size_t)jj * (size_t)R + (size_t)ii] = s[(size_t)ii * (size_t)C + (size_t)jj];
        }
    }
    return out;
}

/* ------------------------------------------------------------------ */
/* Matrix multiplication, Linear, GEMV & Elementwise ops               */
/* ------------------------------------------------------------------ */

static nv nv_tensor_matmul_ex(nv aV, nv bV, int transB) {
    NvTensorHdr *a = nv_tensor_hdr(aV), *b = nv_tensor_hdr(bV);
    if (a->dtype != b->dtype) nv_error("tensor matmul dtype mismatch");
    int M = a->rows, K = a->cols;
    int K2 = transB ? b->cols : b->rows;
    int N  = transB ? b->rows : b->cols;
    if (K != K2) nv_error("tensor matmul shape mismatch: (%dx%d) vs (%dx%d)", a->rows, a->cols, b->rows, b->cols);
    nv out = nv_tensor_alloc(M, N, 2, a->dtype, 0);
    NvTensorHdr *c = nv_tensor_hdr(out);
    if (a->dtype == NV_TENSOR_F64) nv_gemm_f64(nv_tensor_f64(a), nv_tensor_f64(b), nv_tensor_f64(c), M, N, K, transB);
    else nv_gemm_f32(nv_tensor_f32(a), nv_tensor_f32(b), nv_tensor_f32(c), M, N, K, transB);
    return out;
}

static nv nv_tensor_matmul(nv a, nv b) { return nv_tensor_matmul_ex(a, b, 0); }
static nv nv_tensor_matmul_t(nv a, nv b) { return nv_tensor_matmul_ex(a, b, 1); }

static nv nv_tensor_matmul_into(nv aV, nv bV, nv outV) {
    NvTensorHdr *a = nv_tensor_hdr(aV), *b = nv_tensor_hdr(bV), *c = nv_tensor_hdr(outV);
    if (a->dtype != b->dtype || a->dtype != c->dtype || a->cols != b->rows || c->rows != a->rows || c->cols != b->cols) {
        nv_error("tensor matmulInto shape/dtype mismatch");
    }
    if (a->dtype == NV_TENSOR_F64) nv_gemm_f64(nv_tensor_f64(a), nv_tensor_f64(b), nv_tensor_f64(c), a->rows, b->cols, a->cols, 0);
    else nv_gemm_f32(nv_tensor_f32(a), nv_tensor_f32(b), nv_tensor_f32(c), a->rows, b->cols, a->cols, 0);
    return outV;
}

static nv nv_tensor_add_row_bias_ip(nv aV, nv biasV) {
    NvTensorHdr *a = nv_tensor_hdr(aV), *b = nv_tensor_hdr(biasV);
    if (a->dtype != NV_TENSOR_F32 || b->dtype != NV_TENSOR_F32) nv_error("addRowBias requires f32 tensors");
    if (b->len != a->cols) nv_error("bias length %d does not match cols %d", b->len, a->cols);
    float *ad = nv_tensor_f32(a);
    const float *bd = nv_tensor_f32(b);
    int r;
    for (r = 0; r < a->rows; r++) nv_f32_binop(ad + (size_t)r * (size_t)a->cols, ad + (size_t)r * (size_t)a->cols, bd, a->cols, NV_EOP_ADD);
    return aV;
}

static nv nv_tensor_matmul_add(nv a, nv b, nv bias) {
    nv out = nv_tensor_matmul_ex(a, b, 0);
    nv_tensor_add_row_bias_ip(out, bias);
    return out;
}

static nv nv_tensor_matvec(nv aV, nv xV) {
    NvTensorHdr *a = nv_tensor_hdr(aV), *x = nv_tensor_hdr(xV);
    if (a->dtype != NV_TENSOR_F32 || x->dtype != NV_TENSOR_F32) nv_error("matvec requires f32 tensors");
    if (a->cols != x->len) nv_error("matvec shape mismatch: (%dx%d) vs (%d)", a->rows, a->cols, x->len);
    nv out = nv_tensor_alloc(1, a->rows, 1, NV_TENSOR_F32, 0);
    nv_gemv_f32(nv_tensor_f32(a), nv_tensor_f32(x), nv_tensor_f32(nv_tensor_hdr(out)), a->rows, a->cols);
    return out;
}

static nv nv_tensor_binop_fn(nv aV, nv bV, int op, int inPlace) {
    NvTensorHdr *a = nv_tensor_hdr(aV), *b = nv_tensor_hdr(bV);
    if (a->dtype != b->dtype || a->len != b->len) {
        nv_error("tensor binary op mismatch (%dx%d vs %dx%d)", a->rows, a->cols, b->rows, b->cols);
    }
    nv out = inPlace ? aV : nv_tensor_alloc(a->rows, a->cols, a->ndim, a->dtype, 0);
    NvTensorHdr *c = nv_tensor_hdr(out);
    if (a->dtype == NV_TENSOR_F64) {
        const double *ap = nv_tensor_f64(a), *bp = nv_tensor_f64(b);
        double *cp = nv_tensor_f64(c);
        int i;
        if (op == NV_EOP_ADD)      { for (i = 0; i < a->len; i++) cp[i] = ap[i] + bp[i]; }
        else if (op == NV_EOP_SUB) { for (i = 0; i < a->len; i++) cp[i] = ap[i] - bp[i]; }
        else if (op == NV_EOP_MUL) { for (i = 0; i < a->len; i++) cp[i] = ap[i] * bp[i]; }
        else                       { for (i = 0; i < a->len; i++) cp[i] = ap[i] / bp[i]; }
    } else {
        nv_f32_binop(nv_tensor_f32(c), nv_tensor_f32(a), nv_tensor_f32(b), a->len, op);
    }
    return out;
}

static nv nv_tensor_add(nv a, nv b) { return nv_tensor_binop_fn(a, b, NV_EOP_ADD, 0); }
static nv nv_tensor_sub(nv a, nv b) { return nv_tensor_binop_fn(a, b, NV_EOP_SUB, 0); }
static nv nv_tensor_mul(nv a, nv b) { return nv_tensor_binop_fn(a, b, NV_EOP_MUL, 0); }
static nv nv_tensor_div(nv a, nv b) { return nv_tensor_binop_fn(a, b, NV_EOP_DIV, 0); }
static nv nv_tensor_add_ip(nv a, nv b) { return nv_tensor_binop_fn(a, b, NV_EOP_ADD, 1); }
static nv nv_tensor_sub_ip(nv a, nv b) { return nv_tensor_binop_fn(a, b, NV_EOP_SUB, 1); }
static nv nv_tensor_mul_ip(nv a, nv b) { return nv_tensor_binop_fn(a, b, NV_EOP_MUL, 1); }

static nv nv_tensor_axpy_ip(nv dstV, nv alphaV, nv xV) {
    NvTensorHdr *d = nv_tensor_hdr(dstV), *x = nv_tensor_hdr(xV);
    if (d->len != x->len || d->dtype != x->dtype) nv_error("axpy shape/dtype mismatch");
    if (d->dtype == NV_TENSOR_F64) {
        double a = nv_as_double(alphaV), *dp = nv_tensor_f64(d);
        const double *xp = nv_tensor_f64(x);
        int i; for (i = 0; i < d->len; i++) dp[i] += a * xp[i];
    } else {
        nv_f32_axpy(nv_tensor_f32(d), nv_tensor_f32(x), (float)nv_as_double(alphaV), d->len);
    }
    return dstV;
}

static nv nv_tensor_axpby_ip(nv dstV, nv alphaV, nv xV, nv betaV) {
    NvTensorHdr *d = nv_tensor_hdr(dstV), *x = nv_tensor_hdr(xV);
    if (d->len != x->len || d->dtype != x->dtype) nv_error("axpby shape/dtype mismatch");
    if (d->dtype == NV_TENSOR_F64) {
        double a = nv_as_double(alphaV), b = nv_as_double(betaV), *dp = nv_tensor_f64(d);
        const double *xp = nv_tensor_f64(x);
        int i; for (i = 0; i < d->len; i++) dp[i] = b * dp[i] + a * xp[i];
    } else {
        nv_f32_axpby(nv_tensor_f32(d), nv_tensor_f32(x), (float)nv_as_double(alphaV), (float)nv_as_double(betaV), d->len);
    }
    return dstV;
}

static nv nv_tensor_affine_fn(nv aV, nv scaleV, nv biasV, int inPlace) {
    NvTensorHdr *a = nv_tensor_hdr(aV);
    double s = nv_as_double(scaleV), b = nv_as_double(biasV);
    nv out = inPlace ? aV : nv_tensor_alloc(a->rows, a->cols, a->ndim, a->dtype, 0);
    NvTensorHdr *c = nv_tensor_hdr(out);
    if (a->dtype == NV_TENSOR_F64) {
        const double *ap = nv_tensor_f64(a); double *cp = nv_tensor_f64(c);
        int i; for (i = 0; i < a->len; i++) cp[i] = ap[i] * s + b;
    } else {
        nv_f32_affine(nv_tensor_f32(c), nv_tensor_f32(a), (float)s, (float)b, a->len);
    }
    return out;
}

static nv nv_tensor_scale(nv a, nv s) { return nv_tensor_affine_fn(a, s, nv_float(0.0), 0); }
static nv nv_tensor_scale_ip(nv a, nv s) { return nv_tensor_affine_fn(a, s, nv_float(0.0), 1); }
static nv nv_tensor_add_scalar(nv a, nv b) { return nv_tensor_affine_fn(a, nv_float(1.0), b, 0); }

static nv nv_tensor_clamp(nv aV, nv loV, nv hiV) {
    NvTensorHdr *a = nv_tensor_hdr(aV);
    nv out = nv_tensor_alloc(a->rows, a->cols, a->ndim, a->dtype, 0);
    NvTensorHdr *c = nv_tensor_hdr(out);
    double lo = nv_as_double(loV), hi = nv_as_double(hiV);
    int i;
    if (a->dtype == NV_TENSOR_F64) {
        const double *ap = nv_tensor_f64(a); double *cp = nv_tensor_f64(c);
        for (i = 0; i < a->len; i++) cp[i] = ap[i] < lo ? lo : (ap[i] > hi ? hi : ap[i]);
    } else {
        const float *ap = nv_tensor_f32(a); float *cp = nv_tensor_f32(c), fl = (float)lo, fh = (float)hi;
        for (i = 0; i < a->len; i++) cp[i] = ap[i] < fl ? fl : (ap[i] > fh ? fh : ap[i]);
    }
    return out;
}

/* ------------------------------------------------------------------ */
/* Activations, Softmax, RMSNorm, LayerNorm, Attention, Loss, Optim    */
/* ------------------------------------------------------------------ */

static nv nv_tensor_act_fn(nv aV, int act, double param, int inPlace) {
    NvTensorHdr *a = nv_tensor_hdr(aV);
    if (a->dtype != NV_TENSOR_F32) nv_error("activation requires f32 tensor");
    nv out = inPlace ? aV : nv_tensor_alloc(a->rows, a->cols, a->ndim, NV_TENSOR_F32, 0);
    nv_f32_act(nv_tensor_f32(nv_tensor_hdr(out)), nv_tensor_f32(a), a->len, act, (float)param);
    return out;
}

static nv nv_tensor_act_bwd_fn(nv xV, nv gV, int act) {
    NvTensorHdr *x = nv_tensor_hdr(xV), *g = nv_tensor_hdr(gV);
    if (x->dtype != NV_TENSOR_F32 || g->dtype != NV_TENSOR_F32 || x->len != g->len) nv_error("activation backward mismatch");
    nv out = nv_tensor_alloc(x->rows, x->cols, x->ndim, NV_TENSOR_F32, 0);
    nv_f32_act_bwd(nv_tensor_f32(nv_tensor_hdr(out)), nv_tensor_f32(x), nv_tensor_f32(g), x->len, act);
    return out;
}

static nv nv_tensor_relu(nv a) { return nv_tensor_act_fn(a, NV_ACT_RELU, 0.0, 0); }
static nv nv_tensor_relu_ip(nv a) { return nv_tensor_act_fn(a, NV_ACT_RELU, 0.0, 1); }
static nv nv_tensor_leaky_relu(nv a, nv p) { return nv_tensor_act_fn(a, NV_ACT_LEAKY_RELU, nv_as_double(p), 0); }
static nv nv_tensor_sigmoid(nv a) { return nv_tensor_act_fn(a, NV_ACT_SIGMOID, 0.0, 0); }
static nv nv_tensor_sigmoid_ip(nv a) { return nv_tensor_act_fn(a, NV_ACT_SIGMOID, 0.0, 1); }
static nv nv_tensor_silu(nv a) { return nv_tensor_act_fn(a, NV_ACT_SILU, 0.0, 0); }
static nv nv_tensor_silu_ip(nv a) { return nv_tensor_act_fn(a, NV_ACT_SILU, 0.0, 1); }
static nv nv_tensor_gelu(nv a) { return nv_tensor_act_fn(a, NV_ACT_GELU, 0.0, 0); }
static nv nv_tensor_gelu_ip(nv a) { return nv_tensor_act_fn(a, NV_ACT_GELU, 0.0, 1); }
static nv nv_tensor_tanh(nv a) { return nv_tensor_act_fn(a, NV_ACT_TANH, 0.0, 0); }
static nv nv_tensor_exp(nv a) { return nv_tensor_act_fn(a, NV_ACT_EXP, 0.0, 0); }
static nv nv_tensor_sqrt(nv a) { return nv_tensor_act_fn(a, NV_ACT_SQRT, 0.0, 0); }
static nv nv_tensor_abs(nv a) { return nv_tensor_act_fn(a, NV_ACT_ABS, 0.0, 0); }
static nv nv_tensor_neg(nv a) { return nv_tensor_act_fn(a, NV_ACT_NEG, 0.0, 0); }
static nv nv_tensor_softplus(nv a) { return nv_tensor_act_fn(a, NV_ACT_SOFTPLUS, 0.0, 0); }
static nv nv_tensor_elu(nv a, nv p) { return nv_tensor_act_fn(a, NV_ACT_ELU, nv_as_double(p), 0); }
static nv nv_tensor_mish(nv a) { return nv_tensor_act_fn(a, NV_ACT_MISH, 0.0, 0); }

static nv nv_tensor_act_into(nv aV, nv outV, int act, double param) {
    NvTensorHdr *a = nv_tensor_hdr(aV), *o = nv_tensor_hdr(outV);
    if (a->dtype != NV_TENSOR_F32 || o->dtype != NV_TENSOR_F32 || a->len != o->len) nv_error("activationInto mismatch");
    nv_f32_act(nv_tensor_f32(o), nv_tensor_f32(a), a->len, act, (float)param);
    return outV;
}

static nv nv_tensor_relu_into(nv a, nv out) { return nv_tensor_act_into(a, out, NV_ACT_RELU, 0.0); }
static nv nv_tensor_sigmoid_into(nv a, nv out) { return nv_tensor_act_into(a, out, NV_ACT_SIGMOID, 0.0); }
static nv nv_tensor_silu_into(nv a, nv out) { return nv_tensor_act_into(a, out, NV_ACT_SILU, 0.0); }
static nv nv_tensor_gelu_into(nv a, nv out) { return nv_tensor_act_into(a, out, NV_ACT_GELU, 0.0); }

static nv nv_tensor_softmax_into(nv aV, nv outV) {
    NvTensorHdr *a = nv_tensor_hdr(aV), *o = nv_tensor_hdr(outV);
    if (a->dtype != NV_TENSOR_F32 || o->dtype != NV_TENSOR_F32 || a->rows != o->rows || a->cols != o->cols) nv_error("softmaxInto mismatch");
    nv_f32_softmax_rows(nv_tensor_f32(o), nv_tensor_f32(a), a->rows, a->cols, 0);
    return outV;
}

static nv nv_tensor_rmsnorm_into(nv aV, nv wV, nv epsV, nv outV) {
    NvTensorHdr *a = nv_tensor_hdr(aV), *o = nv_tensor_hdr(outV);
    if (a->dtype != NV_TENSOR_F32 || o->dtype != NV_TENSOR_F32 || a->rows != o->rows || a->cols != o->cols) nv_error("rmsNormInto mismatch");
    const float *wp = 0;
    if (nv_type_of(wV) != NV_NULL) {
        NvTensorHdr *w = nv_tensor_hdr(wV);
        if (w->dtype != NV_TENSOR_F32 || w->len != a->cols) nv_error("rmsNorm weight mismatch");
        wp = nv_tensor_f32(w);
    }
    nv_f32_rmsnorm(nv_tensor_f32(o), nv_tensor_f32(a), wp, a->rows, a->cols, (float)nv_as_double(epsV));
    return outV;
}

static nv nv_tensor_relu_bwd(nv x, nv g) { return nv_tensor_act_bwd_fn(x, g, NV_ACT_RELU); }
static nv nv_tensor_sigmoid_bwd(nv x, nv g) { return nv_tensor_act_bwd_fn(x, g, NV_ACT_SIGMOID); }
static nv nv_tensor_silu_bwd(nv x, nv g) { return nv_tensor_act_bwd_fn(x, g, NV_ACT_SILU); }
static nv nv_tensor_gelu_bwd(nv x, nv g) { return nv_tensor_act_bwd_fn(x, g, NV_ACT_GELU); }

static nv nv_tensor_softmax_fn(nv aV, int logMode, int inPlace) {
    NvTensorHdr *a = nv_tensor_hdr(aV);
    if (a->dtype != NV_TENSOR_F32) nv_error("softmax requires f32 tensor");
    nv out = inPlace ? aV : nv_tensor_alloc(a->rows, a->cols, a->ndim, NV_TENSOR_F32, 0);
    nv_f32_softmax_rows(nv_tensor_f32(nv_tensor_hdr(out)), nv_tensor_f32(a), a->rows, a->cols, logMode);
    return out;
}

static nv nv_tensor_softmax(nv a) { return nv_tensor_softmax_fn(a, 0, 0); }
static nv nv_tensor_softmax_ip(nv a) { return nv_tensor_softmax_fn(a, 0, 1); }
static nv nv_tensor_log_softmax(nv a) { return nv_tensor_softmax_fn(a, 1, 0); }

static nv nv_tensor_rmsnorm(nv aV, nv wV, nv epsV) {
    NvTensorHdr *a = nv_tensor_hdr(aV);
    if (a->dtype != NV_TENSOR_F32) nv_error("rmsNorm requires f32 tensor");
    const float *wp = 0;
    if (nv_type_of(wV) != NV_NULL) {
        NvTensorHdr *w = nv_tensor_hdr(wV);
        if (w->dtype != NV_TENSOR_F32 || w->len != a->cols) nv_error("rmsNorm weight length mismatch");
        wp = nv_tensor_f32(w);
    }
    nv out = nv_tensor_alloc(a->rows, a->cols, a->ndim, NV_TENSOR_F32, 0);
    nv_f32_rmsnorm(nv_tensor_f32(nv_tensor_hdr(out)), nv_tensor_f32(a), wp, a->rows, a->cols, (float)nv_as_double(epsV));
    return out;
}

static nv nv_tensor_layernorm(nv aV, nv wV, nv bV, nv epsV) {
    NvTensorHdr *a = nv_tensor_hdr(aV);
    if (a->dtype != NV_TENSOR_F32) nv_error("layerNorm requires f32 tensor");
    const float *wp = 0, *bp = 0;
    if (nv_type_of(wV) != NV_NULL) {
        NvTensorHdr *w = nv_tensor_hdr(wV);
        if (w->dtype != NV_TENSOR_F32 || w->len != a->cols) nv_error("layerNorm weight mismatch");
        wp = nv_tensor_f32(w);
    }
    if (nv_type_of(bV) != NV_NULL) {
        NvTensorHdr *b = nv_tensor_hdr(bV);
        if (b->dtype != NV_TENSOR_F32 || b->len != a->cols) nv_error("layerNorm bias mismatch");
        bp = nv_tensor_f32(b);
    }
    nv out = nv_tensor_alloc(a->rows, a->cols, a->ndim, NV_TENSOR_F32, 0);
    nv_f32_layernorm(nv_tensor_f32(nv_tensor_hdr(out)), nv_tensor_f32(a), wp, bp, a->rows, a->cols, (float)nv_as_double(epsV));
    return out;
}

/* Scaled Dot-Product Attention: softmax((Q @ K^T) / sqrt(d) + mask) @ V */
static nv nv_tensor_attention(nv qV, nv kV, nv vV, nv causalV) {
    NvTensorHdr *q = nv_tensor_hdr(qV), *k = nv_tensor_hdr(kV), *v = nv_tensor_hdr(vV);
    if (q->dtype != NV_TENSOR_F32 || k->dtype != NV_TENSOR_F32 || v->dtype != NV_TENSOR_F32) nv_error("attention requires f32");
    if (q->cols != k->cols || k->rows != v->rows) nv_error("attention shape mismatch");
    int seqQ = q->rows, seqK = k->rows, d = q->cols, dv = v->cols;
    int causal = nv_truthy(causalV);
    nv scoresV = nv_tensor_alloc(seqQ, seqK, 2, NV_TENSOR_F32, 0);
    float *scores = nv_tensor_f32(nv_tensor_hdr(scoresV));
    nv_gemm_f32(nv_tensor_f32(q), nv_tensor_f32(k), scores, seqQ, seqK, d, 1);
    float scale = 1.0f / sqrtf((float)d);
    nv_f32_affine(scores, scores, scale, 0.0f, seqQ * seqK);
    if (causal) {
        int r, c;
        for (r = 0; r < seqQ; r++) {
            for (c = r + 1; c < seqK; c++) scores[(size_t)r * (size_t)seqK + (size_t)c] = -INFINITY;
        }
    }
    nv_f32_softmax_rows(scores, scores, seqQ, seqK, 0);
    nv out = nv_tensor_alloc(seqQ, dv, 2, NV_TENSOR_F32, 0);
    nv_gemm_f32(scores, nv_tensor_f32(v), nv_tensor_f32(nv_tensor_hdr(out)), seqQ, dv, seqK, 0);
    return out;
}

static nv nv_tensor_dot(nv aV, nv bV) {
    NvTensorHdr *a = nv_tensor_hdr(aV), *b = nv_tensor_hdr(bV);
    if (a->len != b->len || a->dtype != b->dtype) nv_error("dot shape/dtype mismatch");
    if (a->dtype == NV_TENSOR_F64) {
        const double *ap = nv_tensor_f64(a), *bp = nv_tensor_f64(b);
        double s = 0.0; int i; for (i = 0; i < a->len; i++) s += ap[i] * bp[i];
        return nv_float(s);
    }
    return nv_float(nv_f32_dot(nv_tensor_f32(a), nv_tensor_f32(b), a->len));
}

static nv nv_tensor_sum(nv aV) {
    NvTensorHdr *a = nv_tensor_hdr(aV);
    if (a->dtype == NV_TENSOR_F64) {
        const double *ap = nv_tensor_f64(a); double s = 0.0; int i;
        for (i = 0; i < a->len; i++) s += ap[i];
        return nv_float(s);
    }
    return nv_float(nv_f32_sum(nv_tensor_f32(a), a->len));
}

static nv nv_tensor_mean(nv aV) {
    NvTensorHdr *a = nv_tensor_hdr(aV);
    if (a->len == 0) return nv_float(0.0);
    return nv_float(nv_as_double(nv_tensor_sum(aV)) / (double)a->len);
}

static nv nv_tensor_max(nv aV) {
    NvTensorHdr *a = nv_tensor_hdr(aV);
    if (a->len == 0) nv_error("max of empty tensor");
    int i;
    if (a->dtype == NV_TENSOR_F64) {
        const double *p = nv_tensor_f64(a); double m = p[0];
        for (i = 1; i < a->len; i++) if (p[i] > m) m = p[i];
        return nv_float(m);
    }
    const float *p = nv_tensor_f32(a); float m = p[0];
    for (i = 1; i < a->len; i++) if (p[i] > m) m = p[i];
    return nv_float((double)m);
}

static nv nv_tensor_min(nv aV) {
    NvTensorHdr *a = nv_tensor_hdr(aV);
    if (a->len == 0) nv_error("min of empty tensor");
    int i;
    if (a->dtype == NV_TENSOR_F64) {
        const double *p = nv_tensor_f64(a); double m = p[0];
        for (i = 1; i < a->len; i++) if (p[i] < m) m = p[i];
        return nv_float(m);
    }
    const float *p = nv_tensor_f32(a); float m = p[0];
    for (i = 1; i < a->len; i++) if (p[i] < m) m = p[i];
    return nv_float((double)m);
}

static nv nv_tensor_argmax(nv aV) {
    NvTensorHdr *a = nv_tensor_hdr(aV);
    if (a->len == 0) nv_error("argmax of empty tensor");
    int best = 0, i;
    if (a->dtype == NV_TENSOR_F64) {
        const double *p = nv_tensor_f64(a); double m = p[0];
        for (i = 1; i < a->len; i++) if (p[i] > m) { m = p[i]; best = i; }
    } else {
        const float *p = nv_tensor_f32(a); float m = p[0];
        for (i = 1; i < a->len; i++) if (p[i] > m) { m = p[i]; best = i; }
    }
    return nv_int(best);
}

static nv nv_tensor_l2norm(nv aV) {
    NvTensorHdr *a = nv_tensor_hdr(aV);
    if (a->dtype == NV_TENSOR_F64) {
        const double *p = nv_tensor_f64(a); double s = 0.0; int i;
        for (i = 0; i < a->len; i++) s += p[i] * p[i];
        return nv_float(sqrt(s));
    }
    return nv_float(sqrt(nv_f32_dot(nv_tensor_f32(a), nv_tensor_f32(a), a->len)));
}

static nv nv_tensor_mse_loss(nv predV, nv targV) {
    NvTensorHdr *p = nv_tensor_hdr(predV), *t = nv_tensor_hdr(targV);
    if (p->len != t->len || p->dtype != NV_TENSOR_F32 || t->dtype != NV_TENSOR_F32) nv_error("mseLoss mismatch");
    const float *pp = nv_tensor_f32(p), *tp = nv_tensor_f32(t);
    double sum = 0.0; int i;
    for (i = 0; i < p->len; i++) { double d = (double)pp[i] - (double)tp[i]; sum += d * d; }
    return nv_float(p->len > 0 ? sum / (double)p->len : 0.0);
}

/* Fused Cross-Entropy Loss + optional gradient wrt logits (if gradOut != null).
 * Uses numerically stable log-sum-exp directly without allocating an extra probs tensor. */
static nv nv_tensor_cross_entropy(nv logitsV, nv targetsV, nv gradOutV) {
    NvTensorHdr *l = nv_tensor_hdr(logitsV);
    NvArr *targets = nv_iter_live(targetsV);
    if (l->dtype != NV_TENSOR_F32 || targets->len != l->rows) nv_error("crossEntropy shape mismatch");
    int rows = l->rows, cols = l->cols, r, c;
    if (rows == 0) return nv_float(0.0);
    if (cols <= 0) nv_error("crossEntropy requires non-empty classes");
    float *grad = 0;
    if (nv_type_of(gradOutV) != NV_NULL) {
        NvTensorHdr *g = nv_tensor_hdr(gradOutV);
        if (g->rows != rows || g->cols != cols || g->dtype != NV_TENSOR_F32) nv_error("crossEntropy grad shape mismatch");
        grad = nv_tensor_f32(g);
    }
    const float *x = nv_tensor_f32(l);
    double totalLoss = 0.0;
    float invRows = 1.0f / (float)rows;
    if (grad) {
        nv_f32_softmax_rows(grad, x, rows, cols, 0);
        for (r = 0; r < rows; r++) {
            long long t = nv_as_int(targets->items[r]);
            if (t < 0 || t >= cols) nv_error("crossEntropy target %lld out of range [0, %d)", t, cols);
            const float *xr = x + (size_t)r * (size_t)cols;
            float *gr = grad + (size_t)r * (size_t)cols;
            float maxv = xr[0];
            for (c = 1; c < cols; c++) if (xr[c] > maxv) maxv = xr[c];
            double sumExp = 0.0;
            for (c = 0; c < cols; c++) sumExp += exp((double)(xr[c] - maxv));
            double lse = (double)maxv + log(sumExp);
            totalLoss += lse - (double)xr[t];
            for (c = 0; c < cols; c++) gr[c] *= invRows;
            gr[t] -= invRows;
        }
        return nv_float(totalLoss / (double)rows);
    }
    for (r = 0; r < rows; r++) {
        long long t = nv_as_int(targets->items[r]);
        if (t < 0 || t >= cols) nv_error("crossEntropy target %lld out of range [0, %d)", t, cols);
        const float *xr = x + (size_t)r * (size_t)cols;
        float maxv = xr[0];
        for (c = 1; c < cols; c++) if (xr[c] > maxv) maxv = xr[c];
        double sumExp = 0.0;
        for (c = 0; c < cols; c++) sumExp += exp((double)(xr[c] - maxv));
        totalLoss += ((double)maxv + log(sumExp)) - (double)xr[t];
    }
    return nv_float(totalLoss / (double)rows);
}

static nv nv_tensor_sgd_step(nv pV, nv gV, nv lrV, nv wdV) {
    NvTensorHdr *p = nv_tensor_hdr(pV), *g = nv_tensor_hdr(gV);
    if (p->len != g->len || p->dtype != NV_TENSOR_F32 || g->dtype != NV_TENSOR_F32) nv_error("sgdStep mismatch");
    float lr = (float)nv_as_double(lrV), wd = (float)nv_as_double(wdV);
    float *pp = nv_tensor_f32(p);
    if (wd != 0.0f) nv_f32_affine(pp, pp, 1.0f - lr * wd, 0.0f, p->len);
    nv_f32_axpy(pp, nv_tensor_f32(g), -lr, p->len);
    return nv_nil;
}

static nv nv_tensor_adamw_step(nv pV, nv gV, nv mV, nv vV, nv lrV, nv b1V, nv b2V, nv epsV, nv wdV, nv stepV) {
    NvTensorHdr *p = nv_tensor_hdr(pV), *g = nv_tensor_hdr(gV), *m = nv_tensor_hdr(mV), *v = nv_tensor_hdr(vV);
    if (p->dtype != NV_TENSOR_F32 || g->dtype != NV_TENSOR_F32 || m->dtype != NV_TENSOR_F32 || v->dtype != NV_TENSOR_F32) {
        nv_error("adamwStep requires f32 tensors");
    }
    if (p->len != g->len || p->len != m->len || p->len != v->len) nv_error("adamwStep shape mismatch");
    nv_f32_adamw(nv_tensor_f32(p), nv_tensor_f32(g), nv_tensor_f32(m), nv_tensor_f32(v), p->len,
                 (float)nv_as_double(lrV), (float)nv_as_double(b1V), (float)nv_as_double(b2V),
                 (float)nv_as_double(epsV), (float)nv_as_double(wdV), (int)nv_as_int(stepV));
    return nv_nil;
}

static nv nv_tensor_set_threads(nv nV) {
    int n = (int)nv_as_int(nV);
    if (n <= 0) {
#ifdef _WIN32
        SYSTEM_INFO si; GetSystemInfo(&si); n = (int)si.dwNumberOfProcessors;
#else
        long c = sysconf(_SC_NPROCESSORS_ONLN); n = (c > 0) ? (int)c : 1;
#endif
    }
    if (n < 1) n = 1;
    if (n > 64) n = 64;
    nv_tensor_num_threads = n;
    return nv_int(n);
}

static nv nv_tensor_get_threads(void) { return nv_int(nv_tensor_num_threads); }

static nv nv_tensor_simd_info(void) {
    int level = nv_tensor_simd_level();
    const char *isa = "scalar";
    int l32 = 1, l64 = 1;
    if (level == NV_SIMD_AVX512) { isa = "avx512"; l32 = 16; l64 = 8; }
    else if (level == NV_SIMD_AVX2) { isa = "avx2"; l32 = 8; l64 = 4; }
    else if (level == NV_SIMD_NEON) { isa = "neon"; l32 = 4; l64 = 2; }
    nv m = nv_map_val_cap(4);
    nv_map_set_static(m->m, "isa", nv_str(isa));
    nv_map_set_static(m->m, "lanes32", nv_int(l32));
    nv_map_set_static(m->m, "lanes64", nv_int(l64));
    nv_map_set_static(m->m, "threads", nv_int(nv_tensor_num_threads));
    return m;
}

#endif /* NV_TENSOR_H */
