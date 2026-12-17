/* nv_ops.h - operators, fast paths, indexing and members. Part of the Novus runtime; included by novus_rt.h. */
#ifndef NV_OPS_H
#define NV_OPS_H

/* ------------------------------------------------------------------ */
/* Operators                                                           */
/* ------------------------------------------------------------------ */

#define NV_STR_EXACT(need) ((need) + 1)
#define NV_STR_GROW(need) ((need) * 2 + 16)

static nv nv_concat(nv l, nv r) {
    char lbuf[24], rbuf[24];
    const char *ls, *rs;
    size_t ll, rl;
    int lt = nv_type_of(l);
    int rt = nv_type_of(r);
    if (lt == NV_STR) {
        ls = l->s;
        ll = (size_t)l->slen;
    } else if (lt == NV_INT) {
        ls = nv_fmt_int_buf(nv_ival(l), lbuf, &ll);
    } else {
        ls = nv_display(l);
        ll = strlen(ls);
    }
    if (rt == NV_STR) {
        rs = r->s;
        rl = (size_t)r->slen;
    } else if (rt == NV_INT) {
        rs = nv_fmt_int_buf(nv_ival(r), rbuf, &rl);
    } else {
        rs = nv_display(r);
        rl = strlen(rs);
    }
    if (rl == 0 && lt == NV_STR) {
        return l;
    }
    nv_check_text_length(ll + rl);
    if (lt == NV_STR && l->owns && l->s[l->slen] == 0 && rl > 0 && rs[0] != 0 &&
        nv_buf_cap(l->s) > ll + rl) {
        char *buf = (char *)l->s;
        nv v;
        memmove(buf + ll, rs, rl);
        buf[ll + rl] = 0;
        v = nv_new(NV_STR);
        v->s = buf;
        v->slen = (int)(ll + rl);
        v->owns = 1;
        return v;
    }
    /* Second or later step of `s = s + x` grows with doubling capacity. */
    if (lt == NV_STR && (l->owns || (l->flags & NV_F_CONCAT))) {
        size_t cap = NV_STR_GROW(ll + rl);
        char *buf = nv_buf_alloc(cap);
        nv v;
        memcpy(buf, ls, ll);
        memcpy(buf + ll, rs, rl);
        buf[ll + rl] = 0;
        v = nv_new(NV_STR);
        v->s = buf;
        v->slen = (int)(ll + rl);
        v->owns = 1;
        return v;
    }
    /* One-shot concatenation ("key" + i, etc.): single fused NV_GC_ATOMIC block
     * marked NV_F_STABLE so maps can adopt its bytes directly with zero copy. */
    {
        char *bytes;
        nv v = nv_str_alloc_fused((int)(ll + rl), &bytes);
        v->flags = NV_F_STABLE | NV_F_CONCAT;
        memcpy(bytes, ls, ll);
        memcpy(bytes + ll, rs, rl);
        return v;
    }
}

static nv nv_add(nv l, nv r);

static nv nv_add_chain(int n, ...) {
    nv parts[16];
    const char *strs[16];
    size_t lens[16];
    char ibufs[16][24];
    va_list ap;
    int i, j, first = -1, m = 0;
    nv acc;
    size_t total = 0, at;
    int firstByteNonZero = 0;
    if (n <= 0) {
        return nv_nil;
    }
    if (n > 16) {
        nv_error("too many concat operands (max 16)");
    }
    va_start(ap, n);
    for (i = 0; i < n; i++) {
        parts[i] = va_arg(ap, nv);
    }
    va_end(ap);
    for (i = 0; i < n; i++) {
        if (nv_type_of(parts[i]) == NV_STR) {
            first = i;
            break;
        }
    }
    acc = parts[0];
    if (first < 0) {
        for (i = 1; i < n; i++) {
            acc = nv_add(acc, parts[i]);
        }
        return acc;
    }
    for (i = 1; i <= first; i++) {
        acc = nv_add(acc, parts[i]);
    }
    if (nv_type_of(acc) != NV_STR) {
        for (i = first + 1; i < n; i++) {
            acc = nv_add(acc, parts[i]);
        }
        return acc;
    }
    for (i = first + 1; i < n; i++) {
        int pt = nv_type_of(parts[i]);
        if (pt == NV_STR) {
            strs[m] = parts[i]->s;
            lens[m] = (size_t)parts[i]->slen;
        } else if (pt == NV_INT) {
            strs[m] = nv_fmt_int_buf(nv_ival(parts[i]), ibufs[m], &lens[m]);
        } else {
            strs[m] = nv_display(parts[i]);
            lens[m] = strlen(strs[m]);
        }
        if (!firstByteNonZero && total == 0 && lens[m] > 0) {
            firstByteNonZero = (strs[m][0] != 0);
        }
        total += lens[m];
        m++;
    }
    if (total == 0) {
        return acc;
    }
    at = (size_t)acc->slen;
    nv_check_text_length(at + total);
    if (acc->owns && acc->s[acc->slen] == 0 && firstByteNonZero && nv_buf_cap(acc->s) > at + total) {
        char *buf = (char *)acc->s;
        nv v;
        for (j = 0; j < m; j++) {
            memmove(buf + at, strs[j], lens[j]);
            at += lens[j];
        }
        buf[at] = 0;
        v = nv_new(NV_STR);
        v->s = buf;
        v->slen = (int)at;
        v->owns = 1;
        return v;
    }
    if (acc->owns || (acc->flags & NV_F_CONCAT)) {
        size_t cap = NV_STR_GROW(at + total);
        char *buf = nv_buf_alloc(cap);
        nv v;
        memcpy(buf, acc->s, at);
        for (j = 0; j < m; j++) {
            memcpy(buf + at, strs[j], lens[j]);
            at += lens[j];
        }
        buf[at] = 0;
        v = nv_new(NV_STR);
        v->s = buf;
        v->slen = (int)at;
        v->owns = 1;
        return v;
    }
    {
        char *bytes;
        nv v = nv_str_alloc_fused((int)(at + total), &bytes);
        v->flags = NV_F_STABLE | NV_F_CONCAT;
        memcpy(bytes, acc->s, at);
        for (j = 0; j < m; j++) {
            memcpy(bytes + at, strs[j], lens[j]);
            at += lens[j];
        }
        return v;
    }
}

/* Integer arithmetic wraps around at 64 bits. Division by zero is 0 in Novus. */
static inline long long nv_iadd(long long a, long long b) { return (long long)((unsigned long long)a + (unsigned long long)b); }
static inline long long nv_isub(long long a, long long b) { return (long long)((unsigned long long)a - (unsigned long long)b); }
static inline long long nv_imul(long long a, long long b) { return (long long)((unsigned long long)a * (unsigned long long)b); }
static inline long long nv_ineg(long long a) { return (long long)(0ULL - (unsigned long long)a); }

static inline long long nv_idiv(long long a, long long b) {
    if (NV_UNLIKELY(b == -1)) {
        return nv_ineg(a);
    }
    return NV_LIKELY(b != 0) ? a / b : 0;
}
static inline long long nv_imod(long long a, long long b) {
    if (NV_UNLIKELY(b == -1)) {
        return 0;
    }
    return NV_LIKELY(b != 0) ? a % b : 0;
}

static NV_NOINLINE NV_COLD void nv_arith_check(nv l, nv r, const char *op) {
    if (!nv_is_num(l) || !nv_is_num(r)) {
        nv_error("cannot apply '%s' to %s and %s", op, nv_type_name(l), nv_type_name(r));
    }
}

static nv nv_add(nv l, nv r) {
    if (nv_is_tagged(l) && nv_is_tagged(r)) {
        return nv_int(nv_iadd(nv_ival_tagged(l), nv_ival_tagged(r)));
    }
    if (nv_type_of(l) == NV_STR || nv_type_of(r) == NV_STR) {
        return nv_concat(l, r);
    }
    nv_arith_check(l, r, "+");
    if (nv_type_of(l) == NV_FLOAT || nv_type_of(r) == NV_FLOAT) {
        return nv_float(nv_as_double(l) + nv_as_double(r));
    }
    return nv_int(nv_iadd(nv_ival(l), nv_ival(r)));
}

static nv nv_sub(nv l, nv r) {
    if (nv_is_tagged(l) && nv_is_tagged(r)) {
        return nv_int(nv_isub(nv_ival_tagged(l), nv_ival_tagged(r)));
    }
    nv_arith_check(l, r, "-");
    if (nv_type_of(l) == NV_FLOAT || nv_type_of(r) == NV_FLOAT) {
        return nv_float(nv_as_double(l) - nv_as_double(r));
    }
    return nv_int(nv_isub(nv_ival(l), nv_ival(r)));
}

static nv nv_mul(nv l, nv r) {
    if (nv_is_tagged(l) && nv_is_tagged(r)) {
        return nv_int(nv_imul(nv_ival_tagged(l), nv_ival_tagged(r)));
    }
    nv_arith_check(l, r, "*");
    if (nv_type_of(l) == NV_FLOAT || nv_type_of(r) == NV_FLOAT) {
        return nv_float(nv_as_double(l) * nv_as_double(r));
    }
    return nv_int(nv_imul(nv_ival(l), nv_ival(r)));
}

static nv nv_div(nv l, nv r) {
    nv_arith_check(l, r, "/");
    if (nv_type_of(l) == NV_FLOAT || nv_type_of(r) == NV_FLOAT) {
        double d = nv_as_double(r);
        return nv_float(d != 0.0 ? nv_as_double(l) / d : 0.0);
    }
    return nv_int(nv_idiv(nv_ival(l), nv_ival(r)));
}

static nv nv_mod(nv l, nv r) {
    nv_arith_check(l, r, "%");
    if (nv_type_of(l) == NV_FLOAT || nv_type_of(r) == NV_FLOAT) {
        double d = nv_as_double(r);
        return nv_float(d != 0.0 ? fmod(nv_as_double(l), d) : 0.0);
    }
    return nv_int(nv_imod(nv_ival(l), nv_ival(r)));
}

static nv nv_neg(nv v) {
    if (nv_type_of(v) == NV_FLOAT) {
        return nv_float(-nv_fval(v));
    }
    if (nv_type_of(v) == NV_INT) {
        return nv_int(nv_ineg(nv_ival(v)));
    }
    nv_error("cannot negate %s", nv_type_name(v));
    return nv_nil;
}

static inline nv nv_not(nv v) { return nv_bool(!nv_truthy(v)); }

static inline int nv_str_equal(nv l, nv r) {
    if (l->slen != r->slen) {
        return 0;
    }
    if (l->slen == 0 || l->s == r->s) {
        return 1;
    }
    return l->s[0] == r->s[0] && memcmp(l->s, r->s, (size_t)l->slen) == 0;
}

static inline int nv_text_compare(const char *a, size_t al, const char *b, size_t bl) {
    size_t common = al < bl ? al : bl;
    int c = common ? memcmp(a, b, common) : 0;
    if (c != 0) {
        return c < 0 ? -1 : 1;
    }
    return al < bl ? -1 : (al > bl ? 1 : 0);
}

static int nv_data_compare(nv l, nv r) {
    size_t ll, rl;
    const char *lp, *rp;
    if (nv_type_of(l) == NV_STR && nv_type_of(r) == NV_STR) {
        return nv_text_compare(l->s, (size_t)l->slen, r->s, (size_t)r->slen);
    }
    lp = nv_data_text(l, &ll);
    rp = nv_data_text(r, &rl);
    return nv_text_compare(lp, ll, rp, rl);
}

static int nv_equals(nv l, nv r) {
    int lt, rt;
    if (nv_is_tagged(l) && nv_is_tagged(r)) {
        return l == r;
    }
    lt = nv_type_of(l);
    rt = nv_type_of(r);
    if (lt == NV_STR && rt == NV_STR) {
        return nv_str_equal(l, r);
    }
    if (lt == NV_STR || rt == NV_STR) {
        return nv_data_compare(l, r) == 0;
    }
    if (lt == NV_BOOL || rt == NV_BOOL) {
        return nv_data_compare(l, r) == 0;
    }
    if (lt == NV_INT && rt == NV_INT) {
        return nv_ival(l) == nv_ival(r);
    }
    if ((lt == NV_INT || lt == NV_FLOAT) && (rt == NV_INT || rt == NV_FLOAT)) {
        return nv_as_double(l) == nv_as_double(r);
    }
    if (lt == NV_OBJ && rt == NV_OBJ) {
        const char *ln = nv_obj_name(l);
        const char *rn = nv_obj_name(r);
        if (ln && rn) {
            return strcmp(ln, rn) == 0 && l->cls == r->cls;
        }
        return l == r;
    }
    if (lt != rt) {
        return 0;
    }
    if (lt == NV_ARR) {
        return l->a == r->a;
    }
    if (lt == NV_MAP) {
        return l->m == r->m;
    }
    return 1;
}

#define NV_UNORDERED 2

static int nv_compare(nv l, nv r, const char *op) {
    int lt, rt;
    if (nv_is_tagged(l) && nv_is_tagged(r)) {
        long long a = nv_ival_tagged(l), b = nv_ival_tagged(r);
        return a < b ? -1 : (a > b ? 1 : 0);
    }
    lt = nv_type_of(l);
    rt = nv_type_of(r);
    if (lt == NV_STR || rt == NV_STR) {
        return nv_data_compare(l, r);
    }
    if (lt == NV_INT && rt == NV_INT) {
        long long a = nv_ival(l), b = nv_ival(r);
        return a < b ? -1 : (a > b ? 1 : 0);
    }
    if ((lt == NV_INT || lt == NV_FLOAT) && (rt == NV_INT || rt == NV_FLOAT)) {
        double a = nv_as_double(l), b = nv_as_double(r);
        if (a != a || b != b) {
            return NV_UNORDERED;
        }
        return a < b ? -1 : (a > b ? 1 : 0);
    }
    nv_error("cannot compare %s and %s with '%s'", nv_type_name(l), nv_type_name(r), op);
    return 0;
}

static inline int nv_order_lt(int order) { return order == -1; }
static inline int nv_order_gt(int order) { return order == 1; }
static inline int nv_order_le(int order) { return order == -1 || order == 0; }
static inline int nv_order_ge(int order) { return order == 1 || order == 0; }

/* ---------------------------------------------------------------- */
/* Fast paths: immediate integer & float arithmetic/comparisons      */
/* ---------------------------------------------------------------- */

static inline nv nv_tag(long long v) { return nv_int(v); }

static inline int nv_both_tagged(nv l, nv r) {
#ifdef NV_NANBOX
    return ((uint64_t)(uintptr_t)l & (uint64_t)(uintptr_t)r) >= NV_INT_TAG_MIN;
#else
    return ((uintptr_t)l & (uintptr_t)r & 1u) != 0;
#endif
}

static inline double nv_fdiv(double a, double b) { return NV_LIKELY(b != 0.0) ? a / b : 0.0; }
static inline double nv_fmod_(double a, double b) { return NV_LIKELY(b != 0.0) ? fmod(a, b) : 0.0; }

static inline long long nv_ishl(long long v, long long n) {
    if (n < 0) {
        return n <= -64 ? (v < 0 ? -1 : 0) : (v >> -n);
    }
    return n >= 64 ? 0 : (long long)((unsigned long long)v << n);
}

static inline long long nv_ishr(long long v, long long n) {
    if (n < 0) {
        return n <= -64 ? 0 : (long long)((unsigned long long)v << -n);
    }
    return n >= 64 ? (v < 0 ? -1 : 0) : (v >> n);
}

static inline int nv_float_operands(nv l, nv r, double *a, double *b) {
    if (nv_is_imm_float(l)) {
        *a = nv_fval(l);
        if (nv_is_imm_float(r)) {
            *b = nv_fval(r);
            return 1;
        }
        if (nv_is_tagged(r)) {
            *b = (double)nv_ival_tagged(r);
            return 1;
        }
        return 0;
    }
    if (nv_is_imm_float(r) && nv_is_tagged(l)) {
        *a = (double)nv_ival_tagged(l);
        *b = nv_fval(r);
        return 1;
    }
    return 0;
}

static inline nv nv_add_fast(nv l, nv r) {
    double a, b;
    if (NV_LIKELY(nv_both_tagged(l, r))) {
        return nv_tag(nv_ival_tagged(l) + nv_ival_tagged(r));
    }
    if (nv_float_operands(l, r, &a, &b)) {
        return nv_float(a + b);
    }
    return nv_add(l, r);
}

static inline nv nv_sub_fast(nv l, nv r) {
    double a, b;
    if (NV_LIKELY(nv_both_tagged(l, r))) {
        return nv_tag(nv_ival_tagged(l) - nv_ival_tagged(r));
    }
    if (nv_float_operands(l, r, &a, &b)) {
        return nv_float(a - b);
    }
    return nv_sub(l, r);
}

static inline nv nv_mul_fast(nv l, nv r) {
    double a, b;
    if (nv_both_tagged(l, r)) {
        long long x = nv_ival_tagged(l), y = nv_ival_tagged(r);
        if (x > -0x40000000LL && x < 0x40000000LL && y > -0x40000000LL && y < 0x40000000LL) {
            return nv_tag(x * y);
        }
    }
    if (nv_float_operands(l, r, &a, &b)) {
        return nv_float(a * b);
    }
    return nv_mul(l, r);
}

static inline nv nv_div_fast(nv l, nv r) {
    double a, b;
    if (nv_both_tagged(l, r)) {
        long long y = nv_ival_tagged(r);
        return y != 0 ? nv_tag(nv_ival_tagged(l) / y) : nv_tag(0);
    }
    if (nv_float_operands(l, r, &a, &b)) {
        return nv_float(nv_fdiv(a, b));
    }
    return nv_div(l, r);
}

static inline nv nv_mod_fast(nv l, nv r) {
    double a, b;
    if (nv_both_tagged(l, r)) {
        long long y = nv_ival_tagged(r);
        return y != 0 ? nv_tag(nv_ival_tagged(l) % y) : nv_tag(0);
    }
    if (nv_float_operands(l, r, &a, &b)) {
        return nv_float(nv_fmod_(a, b));
    }
    return nv_mod(l, r);
}

/* Order-preserving tagged int comparisons: zero unboxing on 64-bit! */
static inline int nv_lt_bool(nv l, nv r) {
    double a, b;
    if (NV_LIKELY(nv_both_tagged(l, r))) {
#ifdef NV_NANBOX
        return (uint64_t)(uintptr_t)l < (uint64_t)(uintptr_t)r;
#else
        return nv_ival_tagged(l) < nv_ival_tagged(r);
#endif
    }
    if (nv_float_operands(l, r, &a, &b)) return a < b;
    return nv_order_lt(nv_compare(l, r, "<"));
}
static inline int nv_gt_bool(nv l, nv r) {
    double a, b;
    if (NV_LIKELY(nv_both_tagged(l, r))) {
#ifdef NV_NANBOX
        return (uint64_t)(uintptr_t)l > (uint64_t)(uintptr_t)r;
#else
        return nv_ival_tagged(l) > nv_ival_tagged(r);
#endif
    }
    if (nv_float_operands(l, r, &a, &b)) return a > b;
    return nv_order_gt(nv_compare(l, r, ">"));
}
static inline int nv_le_bool(nv l, nv r) {
    double a, b;
    if (NV_LIKELY(nv_both_tagged(l, r))) {
#ifdef NV_NANBOX
        return (uint64_t)(uintptr_t)l <= (uint64_t)(uintptr_t)r;
#else
        return nv_ival_tagged(l) <= nv_ival_tagged(r);
#endif
    }
    if (nv_float_operands(l, r, &a, &b)) return a <= b;
    return nv_order_le(nv_compare(l, r, "<="));
}
static inline int nv_ge_bool(nv l, nv r) {
    double a, b;
    if (NV_LIKELY(nv_both_tagged(l, r))) {
#ifdef NV_NANBOX
        return (uint64_t)(uintptr_t)l >= (uint64_t)(uintptr_t)r;
#else
        return nv_ival_tagged(l) >= nv_ival_tagged(r);
#endif
    }
    if (nv_float_operands(l, r, &a, &b)) return a >= b;
    return nv_order_ge(nv_compare(l, r, ">="));
}
static inline int nv_eq_bool(nv l, nv r) {
    double a, b;
    if (nv_both_tagged(l, r)) return l == r;
    if (nv_float_operands(l, r, &a, &b)) return a == b;
    if (nv_is_ptr(l) && nv_is_ptr(r) && l->type == NV_STR && r->type == NV_STR) return nv_str_equal(l, r);
    return nv_equals(l, r);
}
static inline int nv_ne_bool(nv l, nv r) { return !nv_eq_bool(l, r); }

static NV_NOINLINE NV_COLD int nv_lt_int_nv_slow(long long a, nv b) { return nv_order_lt(nv_compare(nv_int(a), b, "<")); }
static NV_NOINLINE NV_COLD int nv_gt_int_nv_slow(long long a, nv b) { return nv_order_gt(nv_compare(nv_int(a), b, ">")); }
static NV_NOINLINE NV_COLD int nv_le_int_nv_slow(long long a, nv b) { return nv_order_le(nv_compare(nv_int(a), b, "<=")); }
static NV_NOINLINE NV_COLD int nv_ge_int_nv_slow(long long a, nv b) { return nv_order_ge(nv_compare(nv_int(a), b, ">=")); }

static inline int nv_lt_int_nv(long long a, nv b) { return NV_LIKELY(nv_is_tagged(b)) ? a < nv_ival_tagged(b) : nv_lt_int_nv_slow(a, b); }
static inline int nv_gt_int_nv(long long a, nv b) { return NV_LIKELY(nv_is_tagged(b)) ? a > nv_ival_tagged(b) : nv_gt_int_nv_slow(a, b); }
static inline int nv_le_int_nv(long long a, nv b) { return NV_LIKELY(nv_is_tagged(b)) ? a <= nv_ival_tagged(b) : nv_le_int_nv_slow(a, b); }
static inline int nv_ge_int_nv(long long a, nv b) { return NV_LIKELY(nv_is_tagged(b)) ? a >= nv_ival_tagged(b) : nv_ge_int_nv_slow(a, b); }

static nv nv_eq(nv l, nv r) { return nv_bool(nv_equals(l, r)); }
static nv nv_ne(nv l, nv r) { return nv_bool(!nv_equals(l, r)); }
static nv nv_lt(nv l, nv r) { return nv_bool(nv_order_lt(nv_compare(l, r, "<"))); }
static nv nv_gt(nv l, nv r) { return nv_bool(nv_order_gt(nv_compare(l, r, ">"))); }
static nv nv_le(nv l, nv r) { return nv_bool(nv_order_le(nv_compare(l, r, "<="))); }
static nv nv_ge(nv l, nv r) { return nv_bool(nv_order_ge(nv_compare(l, r, ">="))); }

/* ------------------------------------------------------------------ */
/* Indexing and members                                                */
/* ------------------------------------------------------------------ */

static nv nv_coerce_numeric_field(NvClass *c, int at, nv v);

static NV_NOINLINE nv nv_index_general(nv t, nv k) {
    int tt = nv_type_of(t);
    if (tt == NV_MAP) {
        nv v = (nv_is_ptr(k) && k->type == NV_STR) ? nv_map_get_str(t->m, k)
                                                   : nv_map_get(t->m, nv_display(k));
        if (!v) {
            nv_error("key '%s' not found in map", nv_display(k));
        }
        return v;
    }
    if (tt == NV_ARR) {
        long long i = nv_as_int(k);
        if ((unsigned long long)i >= (unsigned long long)t->a->len) {
            nv_error("array index %lld out of bounds (size %d)", i, t->a->len);
        }
        return t->a->items[i];
    }
    if (tt == NV_STR) {
        long long i = nv_as_int(k);
        if ((unsigned long long)i >= (unsigned long long)t->slen) {
            nv_error("string index %lld out of bounds (length %d)", i, t->slen);
        }
        return nv_strn(t->s + i, 1);
    }
    nv_error("cannot index into a value of type %s", nv_type_name(t));
    return nv_nil;
}

static NV_NOINLINE void nv_index_set_general(nv t, nv k, nv v) {
    int tt = nv_type_of(t);
    if (tt == NV_MAP) {
        nv_map_set_key(t->m, k, v);
        return;
    }
    if (tt == NV_ARR) {
        long long i = nv_as_int(k);
        if ((unsigned long long)i >= (unsigned long long)t->a->len) {
            nv_error("array index %lld out of bounds (size %d)", i, t->a->len);
        }
        t->a->items[i] = v;
        return;
    }
    nv_error("cannot assign by index into a value of type %s", nv_type_name(t));
}

/* Direct unboxed-index array lookup/store (used by compiler when index is KIND_INT). */
static inline nv nv_index_int(nv t, long long i) {
    if (NV_LIKELY(nv_is_ptr(t) && t->type == NV_ARR && (unsigned long long)i < (unsigned long long)t->a->len)) {
        return t->a->items[i];
    }
    return nv_index_general(t, nv_int(i));
}

static inline void nv_index_set_int(nv t, long long i, nv v) {
    if (NV_LIKELY(nv_is_ptr(t) && t->type == NV_ARR && (unsigned long long)i < (unsigned long long)t->a->len)) {
        t->a->items[i] = v;
        return;
    }
    nv_index_set_general(t, nv_int(i), v);
}

static inline nv nv_index(nv t, nv k) {
    if (NV_LIKELY(nv_is_ptr(t))) {
        if (t->type == NV_ARR && nv_is_tagged(k)) {
            long long i = nv_ival_tagged(k);
            if (NV_LIKELY((unsigned long long)i < (unsigned long long)t->a->len)) {
                return t->a->items[i];
            }
        } else if (t->type == NV_MAP && nv_is_ptr(k) && k->type == NV_STR) {
            nv v = nv_map_get_str(t->m, k);
            if (NV_LIKELY(v != 0)) {
                return v;
            }
        }
    }
    return nv_index_general(t, k);
}

static inline void nv_index_set(nv t, nv k, nv v) {
    if (NV_LIKELY(nv_is_ptr(t))) {
        if (t->type == NV_ARR && nv_is_tagged(k)) {
            long long i = nv_ival_tagged(k);
            if (NV_LIKELY((unsigned long long)i < (unsigned long long)t->a->len)) {
                t->a->items[i] = v;
                return;
            }
        } else if (t->type == NV_MAP) {
            nv_map_set_key(t->m, k, v);
            return;
        }
    }
    nv_index_set_general(t, k, v);
}

static nv nv_get_member(nv t, const char *name) {
    nv v = 0;
    if (nv_type_of(t) == NV_OBJ) {
        int at = nv_field_index(t->cls, name);
        if (at < 0) {
            nv_error("no property '%s' on value of type %s", name, t->cls->name);
        }
        return nv_obj_fields(t)[at];
    }
    if (nv_type_of(t) == NV_MAP) {
        v = nv_map_get(t->m, name);
        if (!v) {
            nv_error("no property '%s' in map", name);
        }
        return v;
    }
    nv_error("no property '%s' on value of type %s", name, nv_type_name(t));
    return nv_nil;
}

static void nv_set_member(nv t, const char *name, nv v) {
    if (nv_type_of(t) == NV_OBJ) {
        int at = nv_field_index(t->cls, name);
        if (at < 0) {
            nv_error("no field '%s' on %s", name, t->cls->name);
        }
        nv_obj_fields(t)[at] = nv_coerce_numeric_field(t->cls, at, v);
        return;
    }
    if (nv_type_of(t) == NV_MAP) {
        nv_map_set(t->m, name, v);
        return;
    }
    nv_error("cannot set property '%s' on value of type %s", name, nv_type_name(t));
}

#endif /* NV_OPS_H */
