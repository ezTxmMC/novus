/* nv_ffi.h - native C / C++ library interop: raw pointers, typed memory buffers,
 * boxes and the C++17 auto-FFI marshalling bridge. Part of the Novus runtime;
 * included by novus_rt.h. */
#ifndef NV_FFI_H
#define NV_FFI_H

#ifdef __cplusplus
#include <string>
#include <type_traits>
#endif

static void *nv_ffi_to_ptr(nv v) {
    int type;
    if (!v || v == nv_nil) {
        return 0;
    }
    type = nv_type_of(v);
    if (type == NV_NULL) {
        return 0;
    }
    if (type == NV_INT) {
        return (void *)(uintptr_t)nv_ival(v);
    }
    if (type == NV_STR) {
        return (void *)nv_cstr(v);
    }
    if (type == NV_OBJ && v->cls) {
        int slot = nv_field_index(v->cls, "raw");
        if (slot >= 0) {
            nv rawVal = nv_obj_fields(v)[slot];
            if (rawVal && nv_type_of(rawVal) == NV_INT) {
                return (void *)(uintptr_t)nv_ival(rawVal);
            }
        }
    }
    return 0;
}

static inline nv nv_ffi_from_ptr(const void *p) {
    return nv_int((long long)(uintptr_t)p);
}

static inline nv nv_ffi_from_cstr(const char *s) {
    return s ? nv_str(s) : nv_nil;
}

static nv nv_ffi_alloc(nv sizeVal) {
    long long n = nv_as_int(sizeVal);
    void *p;
    if (n <= 0) {
        return nv_int(0);
    }
    p = malloc((size_t)n);
    if (!p) {
        nv_error("ffi.alloc: out of memory (%lld bytes)", n);
    }
    return nv_ffi_from_ptr(p);
}

static nv nv_ffi_calloc(nv countVal, nv elemSizeVal) {
    long long count = nv_as_int(countVal);
    long long elemSize = nv_as_int(elemSizeVal);
    void *p;
    if (count <= 0 || elemSize <= 0) {
        return nv_int(0);
    }
    p = calloc((size_t)count, (size_t)elemSize);
    if (!p) {
        nv_error("ffi.calloc: out of memory");
    }
    return nv_ffi_from_ptr(p);
}

static nv nv_ffi_free(nv ptrVal) {
    void *p = nv_ffi_to_ptr(ptrVal);
    if (p) {
        free(p);
    }
    return nv_nil;
}

static nv nv_ffi_offset(nv ptrVal, nv byteOffsetVal) {
    unsigned char *base = (unsigned char *)nv_ffi_to_ptr(ptrVal);
    long long off = nv_as_int(byteOffsetVal);
    if (!base) {
        return nv_int(0);
    }
    return nv_ffi_from_ptr(base + off);
}

static nv nv_ffi_copy(nv dstVal, nv srcVal, nv lenVal) {
    void *dst = nv_ffi_to_ptr(dstVal);
    void *src = nv_ffi_to_ptr(srcVal);
    long long len = nv_as_int(lenVal);
    if (dst && src && len > 0) {
        memmove(dst, src, (size_t)len);
    }
    return nv_nil;
}

static nv nv_ffi_memset(nv dstVal, nv byteVal, nv lenVal) {
    void *dst = nv_ffi_to_ptr(dstVal);
    int b = (int)(nv_as_int(byteVal) & 0xff);
    long long len = nv_as_int(lenVal);
    if (dst && len > 0) {
        memset(dst, b, (size_t)len);
    }
    return nv_nil;
}

static nv nv_ffi_read_u8(nv ptrVal, nv idxVal) {
    uint8_t *p = (uint8_t *)nv_ffi_to_ptr(ptrVal);
    long long idx = nv_as_int(idxVal);
    if (!p) { nv_error("ffi: null pointer read"); }
    return nv_int((long long)p[idx]);
}

static nv nv_ffi_write_u8(nv ptrVal, nv idxVal, nv val) {
    uint8_t *p = (uint8_t *)nv_ffi_to_ptr(ptrVal);
    long long idx = nv_as_int(idxVal);
    if (!p) { nv_error("ffi: null pointer write"); }
    p[idx] = (uint8_t)(nv_as_int(val) & 0xff);
    return nv_nil;
}

static nv nv_ffi_read_u16(nv ptrVal, nv idxVal) {
    uint16_t *p = (uint16_t *)nv_ffi_to_ptr(ptrVal);
    long long idx = nv_as_int(idxVal);
    if (!p) { nv_error("ffi: null pointer read"); }
    return nv_int((long long)p[idx]);
}

static nv nv_ffi_write_u16(nv ptrVal, nv idxVal, nv val) {
    uint16_t *p = (uint16_t *)nv_ffi_to_ptr(ptrVal);
    long long idx = nv_as_int(idxVal);
    if (!p) { nv_error("ffi: null pointer write"); }
    p[idx] = (uint16_t)(nv_as_int(val) & 0xffff);
    return nv_nil;
}

static nv nv_ffi_read_u32(nv ptrVal, nv idxVal) {
    uint32_t *p = (uint32_t *)nv_ffi_to_ptr(ptrVal);
    long long idx = nv_as_int(idxVal);
    if (!p) { nv_error("ffi: null pointer read"); }
    return nv_int((long long)p[idx]);
}

static nv nv_ffi_write_u32(nv ptrVal, nv idxVal, nv val) {
    uint32_t *p = (uint32_t *)nv_ffi_to_ptr(ptrVal);
    long long idx = nv_as_int(idxVal);
    if (!p) { nv_error("ffi: null pointer write"); }
    p[idx] = (uint32_t)nv_as_int(val);
    return nv_nil;
}

static nv nv_ffi_read_u64(nv ptrVal, nv idxVal) {
    uint64_t *p = (uint64_t *)nv_ffi_to_ptr(ptrVal);
    long long idx = nv_as_int(idxVal);
    if (!p) { nv_error("ffi: null pointer read"); }
    return nv_int((long long)p[idx]);
}

static nv nv_ffi_write_u64(nv ptrVal, nv idxVal, nv val) {
    uint64_t *p = (uint64_t *)nv_ffi_to_ptr(ptrVal);
    long long idx = nv_as_int(idxVal);
    if (!p) { nv_error("ffi: null pointer write"); }
    p[idx] = (uint64_t)nv_as_int(val);
    return nv_nil;
}

static nv nv_ffi_read_i32(nv ptrVal, nv idxVal) {
    int32_t *p = (int32_t *)nv_ffi_to_ptr(ptrVal);
    long long idx = nv_as_int(idxVal);
    if (!p) {
        nv_error("ffi: null pointer read");
    }
    return nv_int((long long)p[idx]);
}

static nv nv_ffi_write_i32(nv ptrVal, nv idxVal, nv val) {
    int32_t *p = (int32_t *)nv_ffi_to_ptr(ptrVal);
    long long idx = nv_as_int(idxVal);
    if (!p) {
        nv_error("ffi: null pointer write");
    }
    p[idx] = (int32_t)nv_as_int(val);
    return nv_nil;
}

static nv nv_ffi_read_i64(nv ptrVal, nv idxVal) {
    int64_t *p = (int64_t *)nv_ffi_to_ptr(ptrVal);
    long long idx = nv_as_int(idxVal);
    if (!p) {
        nv_error("ffi: null pointer read");
    }
    return nv_int((long long)p[idx]);
}

static nv nv_ffi_write_i64(nv ptrVal, nv idxVal, nv val) {
    int64_t *p = (int64_t *)nv_ffi_to_ptr(ptrVal);
    long long idx = nv_as_int(idxVal);
    if (!p) {
        nv_error("ffi: null pointer write");
    }
    p[idx] = (int64_t)nv_as_int(val);
    return nv_nil;
}

static nv nv_ffi_read_f32(nv ptrVal, nv idxVal) {
    float *p = (float *)nv_ffi_to_ptr(ptrVal);
    long long idx = nv_as_int(idxVal);
    if (!p) {
        nv_error("ffi: null pointer read");
    }
    return nv_float((double)p[idx]);
}

static nv nv_ffi_write_f32(nv ptrVal, nv idxVal, nv val) {
    float *p = (float *)nv_ffi_to_ptr(ptrVal);
    long long idx = nv_as_int(idxVal);
    if (!p) {
        nv_error("ffi: null pointer write");
    }
    p[idx] = (float)nv_as_double(val);
    return nv_nil;
}

static nv nv_ffi_read_f64(nv ptrVal, nv idxVal) {
    double *p = (double *)nv_ffi_to_ptr(ptrVal);
    long long idx = nv_as_int(idxVal);
    if (!p) {
        nv_error("ffi: null pointer read");
    }
    return nv_float(p[idx]);
}

static nv nv_ffi_write_f64(nv ptrVal, nv idxVal, nv val) {
    double *p = (double *)nv_ffi_to_ptr(ptrVal);
    long long idx = nv_as_int(idxVal);
    if (!p) {
        nv_error("ffi: null pointer write");
    }
    p[idx] = nv_as_double(val);
    return nv_nil;
}

static nv nv_ffi_read_ptr(nv ptrVal, nv idxVal) {
    void **p = (void **)nv_ffi_to_ptr(ptrVal);
    long long idx = nv_as_int(idxVal);
    if (!p) {
        nv_error("ffi: null pointer read");
    }
    return nv_ffi_from_ptr(p[idx]);
}

static nv nv_ffi_write_ptr(nv ptrVal, nv idxVal, nv val) {
    void **p = (void **)nv_ffi_to_ptr(ptrVal);
    long long idx = nv_as_int(idxVal);
    if (!p) {
        nv_error("ffi: null pointer write");
    }
    p[idx] = nv_ffi_to_ptr(val);
    return nv_nil;
}

static nv nv_ffi_read_cstr(nv ptrVal) {
    const char *s = (const char *)nv_ffi_to_ptr(ptrVal);
    return s ? nv_str(s) : nv_nil;
}

static nv nv_ffi_read_bytes(nv ptrVal, nv lenVal) {
    const char *p = (const char *)nv_ffi_to_ptr(ptrVal);
    long long n = nv_as_int(lenVal);
    if (!p || n <= 0) {
        return nv_str("");
    }
    return nv_strn(p, (int)n);
}

static nv nv_ffi_write_bytes(nv ptrVal, nv dataVal) {
    void *p = nv_ffi_to_ptr(ptrVal);
    int n = 0;
    const char *src = nv_bin(dataVal, &n);
    if (p && src && n > 0) {
        memcpy(p, src, (size_t)n);
    }
    return nv_int((long long)n);
}

static nv nv_ffi_ptr_size(void) {
    return nv_int((long long)sizeof(void *));
}

static nv nv_ffi_fill_u8(nv ptrVal, nv countVal, nv val) {
    uint8_t *p = (uint8_t *)nv_ffi_to_ptr(ptrVal);
    long long n = nv_as_int(countVal);
    if (p && n > 0) { memset(p, (int)(nv_as_int(val) & 0xff), (size_t)n); }
    return nv_nil;
}

static nv nv_ffi_fill_u16(nv ptrVal, nv countVal, nv val) {
    uint16_t *p = (uint16_t *)nv_ffi_to_ptr(ptrVal);
    long long n = nv_as_int(countVal);
    uint16_t v = (uint16_t)(nv_as_int(val) & 0xffff);
    long long i;
    if (p && n > 0) { for (i = 0; i < n; i++) { p[i] = v; } }
    return nv_nil;
}

static nv nv_ffi_fill_i32(nv ptrVal, nv countVal, nv val) {
    int32_t *p = (int32_t *)nv_ffi_to_ptr(ptrVal);
    long long n = nv_as_int(countVal);
    int32_t v = (int32_t)nv_as_int(val);
    long long i;
    if (p && n > 0) { for (i = 0; i < n; i++) { p[i] = v; } }
    return nv_nil;
}

static nv nv_ffi_fill_f32(nv ptrVal, nv countVal, nv val) {
    float *p = (float *)nv_ffi_to_ptr(ptrVal);
    long long n = nv_as_int(countVal);
    float v = (float)nv_as_double(val);
    long long i;
    if (p && n > 0) { for (i = 0; i < n; i++) { p[i] = v; } }
    return nv_nil;
}

static nv nv_ffi_fill_f64(nv ptrVal, nv countVal, nv val) {
    double *p = (double *)nv_ffi_to_ptr(ptrVal);
    long long n = nv_as_int(countVal);
    double v = nv_as_double(val);
    long long i;
    if (p && n > 0) { for (i = 0; i < n; i++) { p[i] = v; } }
    return nv_nil;
}

static nv nv_ffi_all_finite_f32(nv ptrVal, nv countVal) {
    const float *p = (const float *)nv_ffi_to_ptr(ptrVal);
    long long n = nv_as_int(countVal);
    long long i;
    if (!p && n > 0) { return nv_bool(0); }
    for (i = 0; i < n; i++) {
        if (!isfinite(p[i])) { return nv_bool(0); }
    }
    return nv_bool(1);
}

static nv nv_ffi_max_abs_diff_f32(nv ptrVal, nv countVal, nv expectedVal) {
    const float *p = (const float *)nv_ffi_to_ptr(ptrVal);
    long long n = nv_as_int(countVal);
    double exp = nv_as_double(expectedVal);
    double maxErr = 0.0;
    long long i;
    if (!p || n <= 0) { return nv_float(0.0); }
    for (i = 0; i < n; i++) {
        double diff = fabs((double)p[i] - exp);
        if (diff > maxErr) { maxErr = diff; }
    }
    return nv_float(maxErr);
}

static nv nv_ffi_all_equal_f32(nv ptrVal, nv countVal, nv expectedVal) {
    const float *p = (const float *)nv_ffi_to_ptr(ptrVal);
    long long n = nv_as_int(countVal);
    float exp = (float)nv_as_double(expectedVal);
    long long i;
    if (!p && n > 0) { return nv_bool(0); }
    for (i = 0; i < n; i++) {
        if (p[i] != exp) { return nv_bool(0); }
    }
    return nv_bool(1);
}

static inline uint16_t nv_f32_to_bf16_u16(float f) {
    uint32_t bits = 0;
    memcpy(&bits, &f, 4);
    if ((bits & 0x7fffffffu) > 0x7f800000u) {
        return (uint16_t)((bits >> 16) | 0x0040u);
    }
    bits += 0x7fffu + ((bits >> 16) & 1u);
    return (uint16_t)(bits >> 16);
}

static inline float nv_bf16_u16_to_f32(uint16_t u) {
    uint32_t bits = ((uint32_t)u) << 16;
    float f = 0.0f;
    memcpy(&f, &bits, 4);
    return f;
}

static inline uint8_t nv_f32_to_fp8e4m3_u8(float f) {
    uint32_t bits = 0;
    uint32_t sign, exp, mant;
    int newExp;
    memcpy(&bits, &f, 4);
    sign = (bits >> 24) & 0x80u;
    exp = (bits >> 23) & 0xffu;
    mant = bits & 0x7fffffu;
    if (exp == 0xffu) { return (uint8_t)(sign | 0x7fu); }
    if (exp == 0u && mant == 0u) { return (uint8_t)sign; }
    newExp = (int)exp - 127 + 7;
    if (newExp >= 15) { return (uint8_t)(sign | 0x7eu); }
    if (newExp <= 0) {
        uint32_t full = 0x800000u | mant;
        int shift = 20 + (1 - newExp);
        if (shift >= 32) { return (uint8_t)sign; }
        return (uint8_t)(sign | ((full >> shift) & 0x07u));
    }
    {
        uint32_t rounded = mant + 0x80000u;
        if (rounded >= 0x800000u) {
            rounded = 0;
            newExp++;
            if (newExp >= 15) { return (uint8_t)(sign | 0x7eu); }
        }
        return (uint8_t)(sign | (((uint32_t)newExp & 0x0fu) << 3) | ((rounded >> 20) & 0x07u));
    }
}

static inline float nv_fp8e4m3_u8_to_f32(uint8_t u) {
    uint32_t sign = ((uint32_t)(u & 0x80u)) << 24;
    uint32_t exp = (u >> 3) & 0x0fu;
    uint32_t mant = u & 0x07u;
    uint32_t bits = 0;
    float f = 0.0f;
    if (exp == 0x0fu && mant == 0x07u) {
        bits = sign | 0x7fc00000u;
    } else if (exp == 0u) {
        if (mant == 0u) {
            bits = sign;
        } else {
            f = (float)mant * (1.0f / 512.0f);
            return sign ? -f : f;
        }
    } else {
        bits = sign | ((exp + 120u) << 23) | (mant << 20);
    }
    memcpy(&f, &bits, 4);
    return f;
}

static nv nv_ffi_f32_to_bits(nv val) {
    float f = (float)nv_as_double(val);
    uint32_t bits = 0;
    memcpy(&bits, &f, 4);
    return nv_int((long long)bits);
}

static nv nv_ffi_f32_from_bits(nv bitsVal) {
    uint32_t bits = (uint32_t)nv_as_int(bitsVal);
    float f = 0.0f;
    memcpy(&f, &bits, 4);
    return nv_float((double)f);
}

static nv nv_ffi_bf16_from_f32(nv val) {
    return nv_int((long long)nv_f32_to_bf16_u16((float)nv_as_double(val)));
}

static nv nv_ffi_bf16_to_f32(nv val) {
    return nv_float((double)nv_bf16_u16_to_f32((uint16_t)(nv_as_int(val) & 0xffff)));
}

static nv nv_ffi_bf16_to_f32_arr(nv srcVal, nv dstVal, nv countVal) {
    const uint16_t *src = (const uint16_t *)nv_ffi_to_ptr(srcVal);
    float *dst = (float *)nv_ffi_to_ptr(dstVal);
    long long n = nv_as_int(countVal);
    long long i;
    if (src && dst && n > 0) {
        for (i = 0; i < n; i++) { dst[i] = nv_bf16_u16_to_f32(src[i]); }
    }
    return nv_nil;
}

static nv nv_ffi_f32_to_bf16_arr(nv srcVal, nv dstVal, nv countVal) {
    const float *src = (const float *)nv_ffi_to_ptr(srcVal);
    uint16_t *dst = (uint16_t *)nv_ffi_to_ptr(dstVal);
    long long n = nv_as_int(countVal);
    long long i;
    if (src && dst && n > 0) {
        for (i = 0; i < n; i++) { dst[i] = nv_f32_to_bf16_u16(src[i]); }
    }
    return nv_nil;
}

static nv nv_ffi_fp8e4m3_from_f32(nv val) {
    return nv_int((long long)nv_f32_to_fp8e4m3_u8((float)nv_as_double(val)));
}

static nv nv_ffi_fp8e4m3_to_f32(nv val) {
    return nv_float((double)nv_fp8e4m3_u8_to_f32((uint8_t)(nv_as_int(val) & 0xff)));
}

static nv nv_ffi_fp8e4m3_to_f32_arr(nv srcVal, nv dstVal, nv countVal) {
    const uint8_t *src = (const uint8_t *)nv_ffi_to_ptr(srcVal);
    float *dst = (float *)nv_ffi_to_ptr(dstVal);
    long long n = nv_as_int(countVal);
    long long i;
    if (src && dst && n > 0) {
        for (i = 0; i < n; i++) { dst[i] = nv_fp8e4m3_u8_to_f32(src[i]); }
    }
    return nv_nil;
}

static nv nv_ffi_f32_to_fp8e4m3_arr(nv srcVal, nv dstVal, nv countVal) {
    const float *src = (const float *)nv_ffi_to_ptr(srcVal);
    uint8_t *dst = (uint8_t *)nv_ffi_to_ptr(dstVal);
    long long n = nv_as_int(countVal);
    long long i;
    if (src && dst && n > 0) {
        for (i = 0; i < n; i++) { dst[i] = nv_f32_to_fp8e4m3_u8(src[i]); }
    }
    return nv_nil;
}

static nv nv_ffi_load_f32_arr(nv dstVal, nv arrVal) {
    float *dst = (float *)nv_ffi_to_ptr(dstVal);
    int i;
    if (!dst || !arrVal || nv_type_of(arrVal) != NV_ARR) { return nv_int(0); }
    for (i = 0; i < arrVal->a->len; i++) {
        dst[i] = (float)nv_as_double(arrVal->a->items[i]);
    }
    return nv_int((long long)arrVal->a->len);
}

static nv nv_ffi_dump_f32_arr(nv srcVal, nv countVal) {
    const float *src = (const float *)nv_ffi_to_ptr(srcVal);
    long long n = nv_as_int(countVal);
    nv out = nv_arr();
    long long i;
    if (!src || n <= 0) { return out; }
    for (i = 0; i < n; i++) {
        nv_arr_push(out->a, nv_float((double)src[i]));
    }
    return out;
}

static inline void nv_ffi_dim3_xyz(nv spec, unsigned int *x, unsigned int *y, unsigned int *z) {
    *x = 1u; *y = 1u; *z = 1u;
    if (!spec || spec == nv_nil) { return; }
    if (nv_type_of(spec) == NV_ARR && spec->a) {
        if (spec->a->len >= 1) { *x = (unsigned int)nv_as_int(spec->a->items[0]); }
        if (spec->a->len >= 2) { *y = (unsigned int)nv_as_int(spec->a->items[1]); }
        if (spec->a->len >= 3) { *z = (unsigned int)nv_as_int(spec->a->items[2]); }
        return;
    }
    *x = (unsigned int)nv_as_int(spec);
}

#ifdef __cplusplus
struct NvFfiArg {
    nv v;
    operator bool() const { return nv_truthy(v) != 0; }
    operator char() const { return (char)nv_as_int(v); }
    operator signed char() const { return (signed char)nv_as_int(v); }
    operator unsigned char() const { return (unsigned char)nv_as_int(v); }
    operator short() const { return (short)nv_as_int(v); }
    operator unsigned short() const { return (unsigned short)nv_as_int(v); }
    operator int() const { return (int)nv_as_int(v); }
    operator unsigned int() const { return (unsigned int)nv_as_int(v); }
    operator long() const { return (long)nv_as_int(v); }
    operator unsigned long() const { return (unsigned long)nv_as_int(v); }
    operator long long() const { return nv_as_int(v); }
    operator unsigned long long() const { return (unsigned long long)nv_as_int(v); }
    operator float() const { return (float)nv_as_double(v); }
    operator double() const { return nv_as_double(v); }
    operator long double() const { return (long double)nv_as_double(v); }
    operator const char *() const { return nv_type_of(v) == NV_STR ? nv_cstr(v) : (const char *)nv_ffi_to_ptr(v); }
    operator char *() const { return (char *)(nv_type_of(v) == NV_STR ? nv_cstr(v) : nv_ffi_to_ptr(v)); }
    operator std::string() const { return std::string(nv_cstr(v)); }
    template <typename T, typename = std::enable_if_t<!std::is_same_v<std::remove_cv_t<T>, char>>>
    operator T *() const { return (T *)nv_ffi_to_ptr(v); }
    template <typename E, typename = std::enable_if_t<std::is_enum_v<E>>>
    operator E() const { return static_cast<E>(nv_as_int(v)); }
};

template <typename T>
static inline nv nv_ffi_ret(const T &val) {
    using D = std::decay_t<T>;
    if constexpr (std::is_same_v<D, bool>) {
        return nv_bool(val ? 1 : 0);
    } else if constexpr (std::is_same_v<D, const char *> || std::is_same_v<D, char *>) {
        return val ? nv_str(val) : nv_nil;
    } else if constexpr (std::is_same_v<D, std::string>) {
        return nv_strn(val.data(), (int)val.size());
    } else if constexpr (std::is_pointer_v<D>) {
        return nv_ffi_from_ptr((const void *)val);
    } else if constexpr (std::is_floating_point_v<D>) {
        return nv_float((double)val);
    } else if constexpr (std::is_enum_v<D> || std::is_integral_v<D>) {
        return nv_int((long long)val);
    } else {
        return nv_nil;
    }
}

template <typename Fn>
static inline nv nv_ffi_invoke(Fn &&fn) {
    if constexpr (std::is_void_v<decltype(fn())>) {
        fn();
        return nv_nil;
    } else {
        return nv_ffi_ret(fn());
    }
}

#define NV_FFI_EVAL(expr) nv_ffi_invoke([&]() -> decltype(auto) { return (expr); })
#define NV_FFI_CONST(expr) (nv_ffi_ret((expr)))
#endif

#endif /* NV_FFI_H */
