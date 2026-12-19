/* nv_ffi.h - native C / C++ library interop: raw pointers, typed memory buffers,
 * boxes, BF16/FP8 bulk conversions and the C++17 auto-FFI marshalling bridge.
 * Part of the Novus runtime; included by novus_rt.h. */
#ifndef NV_FFI_H
#define NV_FFI_H

#ifdef __cplusplus
#include <string>
#include <string_view>
#include <type_traits>
#endif

static inline void *nv_ffi_to_ptr(nv v) {
    int type;
    if (NV_UNLIKELY(!v || v == nv_nil)) {
        return 0;
    }
    type = nv_type_of(v);
    if (NV_LIKELY(type == NV_INT)) {
        return (void *)(uintptr_t)nv_ival(v);
    }
    if (type == NV_OBJ && v->cls) {
        NvClass *cls = v->cls;
        int slot;
        if (NV_LIKELY(!cls->base && cls->nfields > 0 && cls->fieldNames[0] &&
                      cls->fieldNames[0][0] == 'r' && strcmp(cls->fieldNames[0], "raw") == 0)) {
            slot = 0;
        } else {
            slot = nv_field_index(cls, "raw");
        }
        if (slot >= 0) {
            nv rawVal = nv_obj_fields(v)[slot];
            if (rawVal && nv_type_of(rawVal) == NV_INT) {
                return (void *)(uintptr_t)nv_ival(rawVal);
            }
        }
        return 0;
    }
    if (type == NV_STR) {
        return (void *)nv_cstr(v);
    }
    return 0;
}

static inline void *nv_ffi_to_mut_ptr(nv v, const char *op) {
    if (v && v != nv_nil && nv_type_of(v) == NV_STR) {
        nv_error("%s: cannot mutate or free an immutable Novus string", op);
    }
    return nv_ffi_to_ptr(v);
}

static inline void *nv_ffi_check_ptr(void *p, const char *op) {
    if (NV_UNLIKELY(!p)) {
        nv_error("%s: null pointer", op);
    }
    return p;
}

static inline nv nv_ffi_from_ptr(const void *p) {
    return nv_int((long long)(uintptr_t)p);
}

static inline nv nv_ffi_from_cstr(const char *s) {
    return s ? nv_str(s) : nv_nil;
}

static nv nv_ffi_trap(nv msgVal) {
    nv_error("%s", nv_display(msgVal));
    return nv_nil;
}

static nv nv_ffi_calloc_bytes(long long count, size_t elemSize) {
    void *p;
    if (count < 0 || elemSize == 0) {
        nv_error("ffi: invalid allocation count (%lld)", count);
    }
    if (count == 0) {
        return nv_int(0);
    }
    if ((size_t)count > ((size_t)-1) / elemSize) {
        nv_error("ffi: allocation size overflow (%lld * %zu)", count, elemSize);
    }
    p = calloc((size_t)count, elemSize);
    if (!p) {
        nv_error("ffi: out of memory (%lld * %zu bytes)", count, elemSize);
    }
    return nv_ffi_from_ptr(p);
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
    if (count <= 0 || elemSize <= 0) {
        return nv_int(0);
    }
    return nv_ffi_calloc_bytes(count, (size_t)elemSize);
}

static nv nv_ffi_free(nv ptrVal) {
    void *p = nv_ffi_to_mut_ptr(ptrVal, "ffi.free");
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
    return nv_ffi_from_ptr(base + (ptrdiff_t)off);
}

static nv nv_ffi_copy(nv dstVal, nv srcVal, nv lenVal) {
    void *dst = nv_ffi_to_mut_ptr(dstVal, "ffi.copy");
    void *src = nv_ffi_to_ptr(srcVal);
    long long len = nv_as_int(lenVal);
    if (dst && src && len > 0) {
        memmove(dst, src, (size_t)len);
    }
    return nv_nil;
}

static nv nv_ffi_memset(nv dstVal, nv byteVal, nv lenVal) {
    void *dst = nv_ffi_to_mut_ptr(dstVal, "ffi.memset");
    int b = (int)(nv_as_int(byteVal) & 0xff);
    long long len = nv_as_int(lenVal);
    if (dst && len > 0) {
        memset(dst, b, (size_t)len);
    }
    return nv_nil;
}

static nv nv_ffi_read_u8(nv ptrVal, nv idxVal) {
    const uint8_t *p = (const uint8_t *)nv_ffi_check_ptr(nv_ffi_to_ptr(ptrVal), "ffi.readUint8");
    return nv_int((long long)p[(ptrdiff_t)nv_as_int(idxVal)]);
}

static nv nv_ffi_write_u8(nv ptrVal, nv idxVal, nv val) {
    uint8_t *p = (uint8_t *)nv_ffi_check_ptr(nv_ffi_to_mut_ptr(ptrVal, "ffi.writeUint8"), "ffi.writeUint8");
    p[(ptrdiff_t)nv_as_int(idxVal)] = (uint8_t)(nv_as_int(val) & 0xff);
    return nv_nil;
}

static nv nv_ffi_read_u16(nv ptrVal, nv idxVal) {
    const unsigned char *p = (const unsigned char *)nv_ffi_check_ptr(nv_ffi_to_ptr(ptrVal), "ffi.readUint16");
    uint16_t out = 0;
    memcpy(&out, p + (ptrdiff_t)nv_as_int(idxVal) * (ptrdiff_t)sizeof(out), sizeof(out));
    return nv_int((long long)out);
}

static nv nv_ffi_write_u16(nv ptrVal, nv idxVal, nv val) {
    unsigned char *p = (unsigned char *)nv_ffi_check_ptr(nv_ffi_to_mut_ptr(ptrVal, "ffi.writeUint16"), "ffi.writeUint16");
    uint16_t v = (uint16_t)(nv_as_int(val) & 0xffff);
    memcpy(p + (ptrdiff_t)nv_as_int(idxVal) * (ptrdiff_t)sizeof(v), &v, sizeof(v));
    return nv_nil;
}

static nv nv_ffi_read_u32(nv ptrVal, nv idxVal) {
    const unsigned char *p = (const unsigned char *)nv_ffi_check_ptr(nv_ffi_to_ptr(ptrVal), "ffi.readUint32");
    uint32_t out = 0;
    memcpy(&out, p + (ptrdiff_t)nv_as_int(idxVal) * (ptrdiff_t)sizeof(out), sizeof(out));
    return nv_int((long long)out);
}

static nv nv_ffi_write_u32(nv ptrVal, nv idxVal, nv val) {
    unsigned char *p = (unsigned char *)nv_ffi_check_ptr(nv_ffi_to_mut_ptr(ptrVal, "ffi.writeUint32"), "ffi.writeUint32");
    uint32_t v = (uint32_t)nv_as_int(val);
    memcpy(p + (ptrdiff_t)nv_as_int(idxVal) * (ptrdiff_t)sizeof(v), &v, sizeof(v));
    return nv_nil;
}

static nv nv_ffi_read_u64(nv ptrVal, nv idxVal) {
    const unsigned char *p = (const unsigned char *)nv_ffi_check_ptr(nv_ffi_to_ptr(ptrVal), "ffi.readUint64");
    uint64_t out = 0;
    memcpy(&out, p + (ptrdiff_t)nv_as_int(idxVal) * (ptrdiff_t)sizeof(out), sizeof(out));
    return nv_int((long long)out);
}

static nv nv_ffi_write_u64(nv ptrVal, nv idxVal, nv val) {
    unsigned char *p = (unsigned char *)nv_ffi_check_ptr(nv_ffi_to_mut_ptr(ptrVal, "ffi.writeUint64"), "ffi.writeUint64");
    uint64_t v = (uint64_t)nv_as_int(val);
    memcpy(p + (ptrdiff_t)nv_as_int(idxVal) * (ptrdiff_t)sizeof(v), &v, sizeof(v));
    return nv_nil;
}

static nv nv_ffi_read_i32(nv ptrVal, nv idxVal) {
    const unsigned char *p = (const unsigned char *)nv_ffi_check_ptr(nv_ffi_to_ptr(ptrVal), "ffi.readInt32");
    int32_t out = 0;
    memcpy(&out, p + (ptrdiff_t)nv_as_int(idxVal) * (ptrdiff_t)sizeof(out), sizeof(out));
    return nv_int((long long)out);
}

static nv nv_ffi_write_i32(nv ptrVal, nv idxVal, nv val) {
    unsigned char *p = (unsigned char *)nv_ffi_check_ptr(nv_ffi_to_mut_ptr(ptrVal, "ffi.writeInt32"), "ffi.writeInt32");
    int32_t v = (int32_t)nv_as_int(val);
    memcpy(p + (ptrdiff_t)nv_as_int(idxVal) * (ptrdiff_t)sizeof(v), &v, sizeof(v));
    return nv_nil;
}

static nv nv_ffi_read_i64(nv ptrVal, nv idxVal) {
    const unsigned char *p = (const unsigned char *)nv_ffi_check_ptr(nv_ffi_to_ptr(ptrVal), "ffi.readInt64");
    int64_t out = 0;
    memcpy(&out, p + (ptrdiff_t)nv_as_int(idxVal) * (ptrdiff_t)sizeof(out), sizeof(out));
    return nv_int((long long)out);
}

static nv nv_ffi_write_i64(nv ptrVal, nv idxVal, nv val) {
    unsigned char *p = (unsigned char *)nv_ffi_check_ptr(nv_ffi_to_mut_ptr(ptrVal, "ffi.writeInt64"), "ffi.writeInt64");
    int64_t v = (int64_t)nv_as_int(val);
    memcpy(p + (ptrdiff_t)nv_as_int(idxVal) * (ptrdiff_t)sizeof(v), &v, sizeof(v));
    return nv_nil;
}

static nv nv_ffi_read_f32(nv ptrVal, nv idxVal) {
    const unsigned char *p = (const unsigned char *)nv_ffi_check_ptr(nv_ffi_to_ptr(ptrVal), "ffi.readFloat32");
    float out = 0.0f;
    memcpy(&out, p + (ptrdiff_t)nv_as_int(idxVal) * (ptrdiff_t)sizeof(out), sizeof(out));
    return nv_float((double)out);
}

static nv nv_ffi_write_f32(nv ptrVal, nv idxVal, nv val) {
    unsigned char *p = (unsigned char *)nv_ffi_check_ptr(nv_ffi_to_mut_ptr(ptrVal, "ffi.writeFloat32"), "ffi.writeFloat32");
    float v = (float)nv_as_double(val);
    memcpy(p + (ptrdiff_t)nv_as_int(idxVal) * (ptrdiff_t)sizeof(v), &v, sizeof(v));
    return nv_nil;
}

static nv nv_ffi_read_f64(nv ptrVal, nv idxVal) {
    const unsigned char *p = (const unsigned char *)nv_ffi_check_ptr(nv_ffi_to_ptr(ptrVal), "ffi.readFloat64");
    double out = 0.0;
    memcpy(&out, p + (ptrdiff_t)nv_as_int(idxVal) * (ptrdiff_t)sizeof(out), sizeof(out));
    return nv_float(out);
}

static nv nv_ffi_write_f64(nv ptrVal, nv idxVal, nv val) {
    unsigned char *p = (unsigned char *)nv_ffi_check_ptr(nv_ffi_to_mut_ptr(ptrVal, "ffi.writeFloat64"), "ffi.writeFloat64");
    double v = nv_as_double(val);
    memcpy(p + (ptrdiff_t)nv_as_int(idxVal) * (ptrdiff_t)sizeof(v), &v, sizeof(v));
    return nv_nil;
}

static nv nv_ffi_read_ptr(nv ptrVal, nv idxVal) {
    const unsigned char *p = (const unsigned char *)nv_ffi_check_ptr(nv_ffi_to_ptr(ptrVal), "ffi.readPtr");
    void *out = 0;
    memcpy(&out, p + (ptrdiff_t)nv_as_int(idxVal) * (ptrdiff_t)sizeof(out), sizeof(out));
    return nv_ffi_from_ptr(out);
}

static nv nv_ffi_write_ptr(nv ptrVal, nv idxVal, nv val) {
    unsigned char *p = (unsigned char *)nv_ffi_check_ptr(nv_ffi_to_mut_ptr(ptrVal, "ffi.writePtr"), "ffi.writePtr");
    void *v = nv_ffi_to_ptr(val);
    memcpy(p + (ptrdiff_t)nv_as_int(idxVal) * (ptrdiff_t)sizeof(v), &v, sizeof(v));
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
    if (n > (long long)INT_MAX) {
        nv_error("ffi.readBytes: length exceeds maximum string size (%lld)", n);
    }
    return nv_strn(p, (int)n);
}

static nv nv_ffi_write_bytes(nv ptrVal, nv dataVal) {
    void *p = nv_ffi_to_mut_ptr(ptrVal, "ffi.writeBytes");
    int n = 0;
    const char *src = nv_bin(dataVal, &n);
    if (p && src && n > 0) {
        memcpy(p, src, (size_t)n);
    }
    return nv_int((long long)n);
}

static nv nv_ffi_write_bytes_n(nv ptrVal, nv maxBytesVal, nv dataVal) {
    void *p = nv_ffi_to_mut_ptr(ptrVal, "FfiBuffer.writeBytes");
    long long cap = nv_as_int(maxBytesVal);
    int n = 0;
    const char *src = nv_bin(dataVal, &n);
    if (cap < 0 || (long long)n > cap) {
        nv_error("FfiBuffer.writeBytes: data length %d exceeds buffer capacity %lld", n, cap);
    }
    if (p && src && n > 0) {
        memcpy(p, src, (size_t)n);
    }
    return nv_int((long long)n);
}

static nv nv_ffi_ptr_size(void) {
    return nv_int((long long)sizeof(void *));
}

static nv nv_ffi_fill_u8(nv ptrVal, nv countVal, nv val) {
    uint8_t *NV_RESTRICT p = (uint8_t *)nv_ffi_to_mut_ptr(ptrVal, "ffi.fillUint8");
    long long n = nv_as_int(countVal);
    if (p && n > 0) { memset(p, (int)(nv_as_int(val) & 0xff), (size_t)n); }
    return nv_nil;
}

static nv nv_ffi_fill_u16(nv ptrVal, nv countVal, nv val) {
    uint16_t *NV_RESTRICT p = (uint16_t *)nv_ffi_to_mut_ptr(ptrVal, "ffi.fillUint16");
    long long n = nv_as_int(countVal);
    uint16_t v = (uint16_t)(nv_as_int(val) & 0xffff);
    long long i;
    if (p && n > 0) { for (i = 0; i < n; i++) { p[i] = v; } }
    return nv_nil;
}

static nv nv_ffi_fill_i32(nv ptrVal, nv countVal, nv val) {
    int32_t *NV_RESTRICT p = (int32_t *)nv_ffi_to_mut_ptr(ptrVal, "ffi.fillInt32");
    long long n = nv_as_int(countVal);
    int32_t v = (int32_t)nv_as_int(val);
    long long i;
    if (p && n > 0) { for (i = 0; i < n; i++) { p[i] = v; } }
    return nv_nil;
}

static nv nv_ffi_fill_f32(nv ptrVal, nv countVal, nv val) {
    float *NV_RESTRICT p = (float *)nv_ffi_to_mut_ptr(ptrVal, "ffi.fillFloat32");
    long long n = nv_as_int(countVal);
    float v = (float)nv_as_double(val);
    long long i;
    if (p && n > 0) { for (i = 0; i < n; i++) { p[i] = v; } }
    return nv_nil;
}

static nv nv_ffi_fill_f64(nv ptrVal, nv countVal, nv val) {
    double *NV_RESTRICT p = (double *)nv_ffi_to_mut_ptr(ptrVal, "ffi.fillFloat64");
    long long n = nv_as_int(countVal);
    double v = nv_as_double(val);
    long long i;
    if (p && n > 0) { for (i = 0; i < n; i++) { p[i] = v; } }
    return nv_nil;
}

static nv nv_ffi_all_finite_f32(nv ptrVal, nv countVal) {
    const float *NV_RESTRICT p = (const float *)nv_ffi_to_ptr(ptrVal);
    long long n = nv_as_int(countVal);
    long long i;
    if (!p && n > 0) { return nv_bool(0); }
    for (i = 0; i < n; i++) {
        if (!isfinite(p[i])) { return nv_bool(0); }
    }
    return nv_bool(1);
}

static nv nv_ffi_max_abs_diff_f32(nv ptrVal, nv countVal, nv expectedVal) {
    const float *NV_RESTRICT p = (const float *)nv_ffi_to_ptr(ptrVal);
    long long n = nv_as_int(countVal);
    double exp = nv_as_double(expectedVal);
    double maxErr = 0.0;
    long long i;
    if (!p || n <= 0) { return nv_float(0.0); }
    for (i = 0; i < n; i++) {
        double diff = fabs((double)p[i] - exp);
        if (NV_UNLIKELY(!(diff <= maxErr))) {
            if (isnan(diff)) { return nv_float(diff); }
            maxErr = diff;
        }
    }
    return nv_float(maxErr);
}

static nv nv_ffi_all_equal_f32(nv ptrVal, nv countVal, nv expectedVal) {
    const float *NV_RESTRICT p = (const float *)nv_ffi_to_ptr(ptrVal);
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

/* OCP FP8 E4M3FN: bias=7, exp=15 mant=0..6 => 256..448, exp=15 mant=7 (0x7f) => NaN. */
static inline uint8_t nv_f32_to_fp8e4m3_u8(float f) {
    uint32_t bits = 0;
    uint32_t sign, absBits, exp, mant, q, lsb, roundBits;
    int newExp;
    memcpy(&bits, &f, 4);
    sign = (bits >> 24) & 0x80u;
    absBits = bits & 0x7fffffffu;
    exp = absBits >> 23;
    mant = absBits & 0x7fffffu;
    if (exp == 0xffu) { return (uint8_t)(sign | 0x7fu); }
    if (absBits == 0u) { return (uint8_t)sign; }
    if (absBits >= 0x43e00000u) { return (uint8_t)(sign | 0x7eu); }
    newExp = (int)exp - 127 + 7;
    if (newExp <= 0) {
        float scaled = fabsf(f) * 512.0f;
        float rem;
        q = (uint32_t)scaled;
        rem = scaled - (float)q;
        if (rem > 0.5f || (rem == 0.5f && (q & 1u))) { q++; }
        if (q >= 8u) { return (uint8_t)(sign | 0x08u); }
        return (uint8_t)(sign | (q & 0x07u));
    }
    q = mant >> 20;
    roundBits = mant & 0xfffffu;
    lsb = q & 1u;
    if (roundBits > 0x80000u || (roundBits == 0x80000u && lsb)) {
        q++;
        if (q >= 8u) {
            q = 0u;
            newExp++;
        }
    }
    if (newExp > 15 || (newExp == 15 && q >= 7u)) {
        return (uint8_t)(sign | 0x7eu);
    }
    return (uint8_t)(sign | (((uint32_t)newExp & 0x0fu) << 3) | (q & 0x07u));
}

#ifdef __GNUC__
#define NV_FP8_NAN __builtin_nanf("")
#else
#define NV_FP8_NAN ((float)NAN)
#endif

static const float NV_FP8E4M3_LUT[256] = {
    0.0f, 0.001953125f, 0.00390625f, 0.005859375f, 0.0078125f, 0.009765625f, 0.01171875f, 0.013671875f,
    0.015625f, 0.017578125f, 0.01953125f, 0.021484375f, 0.0234375f, 0.025390625f, 0.02734375f, 0.029296875f,
    0.03125f, 0.03515625f, 0.0390625f, 0.04296875f, 0.046875f, 0.05078125f, 0.0546875f, 0.05859375f,
    0.0625f, 0.0703125f, 0.078125f, 0.0859375f, 0.09375f, 0.1015625f, 0.109375f, 0.1171875f,
    0.125f, 0.140625f, 0.15625f, 0.171875f, 0.1875f, 0.203125f, 0.21875f, 0.234375f,
    0.25f, 0.28125f, 0.3125f, 0.34375f, 0.375f, 0.40625f, 0.4375f, 0.46875f,
    0.5f, 0.5625f, 0.625f, 0.6875f, 0.75f, 0.8125f, 0.875f, 0.9375f,
    1.0f, 1.125f, 1.25f, 1.375f, 1.5f, 1.625f, 1.75f, 1.875f,
    2.0f, 2.25f, 2.5f, 2.75f, 3.0f, 3.25f, 3.5f, 3.75f,
    4.0f, 4.5f, 5.0f, 5.5f, 6.0f, 6.5f, 7.0f, 7.5f,
    8.0f, 9.0f, 10.0f, 11.0f, 12.0f, 13.0f, 14.0f, 15.0f,
    16.0f, 18.0f, 20.0f, 22.0f, 24.0f, 26.0f, 28.0f, 30.0f,
    32.0f, 36.0f, 40.0f, 44.0f, 48.0f, 52.0f, 56.0f, 60.0f,
    64.0f, 72.0f, 80.0f, 88.0f, 96.0f, 104.0f, 112.0f, 120.0f,
    128.0f, 144.0f, 160.0f, 176.0f, 192.0f, 208.0f, 224.0f, 240.0f,
    256.0f, 288.0f, 320.0f, 352.0f, 384.0f, 416.0f, 448.0f, NV_FP8_NAN,
    -0.0f, -0.001953125f, -0.00390625f, -0.005859375f, -0.0078125f, -0.009765625f, -0.01171875f, -0.013671875f,
    -0.015625f, -0.017578125f, -0.01953125f, -0.021484375f, -0.0234375f, -0.025390625f, -0.02734375f, -0.029296875f,
    -0.03125f, -0.03515625f, -0.0390625f, -0.04296875f, -0.046875f, -0.05078125f, -0.0546875f, -0.05859375f,
    -0.0625f, -0.0703125f, -0.078125f, -0.0859375f, -0.09375f, -0.1015625f, -0.109375f, -0.1171875f,
    -0.125f, -0.140625f, -0.15625f, -0.171875f, -0.1875f, -0.203125f, -0.21875f, -0.234375f,
    -0.25f, -0.28125f, -0.3125f, -0.34375f, -0.375f, -0.40625f, -0.4375f, -0.46875f,
    -0.5f, -0.5625f, -0.625f, -0.6875f, -0.75f, -0.8125f, -0.875f, -0.9375f,
    -1.0f, -1.125f, -1.25f, -1.375f, -1.5f, -1.625f, -1.75f, -1.875f,
    -2.0f, -2.25f, -2.5f, -2.75f, -3.0f, -3.25f, -3.5f, -3.75f,
    -4.0f, -4.5f, -5.0f, -5.5f, -6.0f, -6.5f, -7.0f, -7.5f,
    -8.0f, -9.0f, -10.0f, -11.0f, -12.0f, -13.0f, -14.0f, -15.0f,
    -16.0f, -18.0f, -20.0f, -22.0f, -24.0f, -26.0f, -28.0f, -30.0f,
    -32.0f, -36.0f, -40.0f, -44.0f, -48.0f, -52.0f, -56.0f, -60.0f,
    -64.0f, -72.0f, -80.0f, -88.0f, -96.0f, -104.0f, -112.0f, -120.0f,
    -128.0f, -144.0f, -160.0f, -176.0f, -192.0f, -208.0f, -224.0f, -240.0f,
    -256.0f, -288.0f, -320.0f, -352.0f, -384.0f, -416.0f, -448.0f, NV_FP8_NAN
};

static inline float nv_fp8e4m3_u8_to_f32(uint8_t u) {
    return NV_FP8E4M3_LUT[u];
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
    const uint16_t *NV_RESTRICT src = (const uint16_t *)nv_ffi_to_ptr(srcVal);
    float *NV_RESTRICT dst = (float *)nv_ffi_to_mut_ptr(dstVal, "ffi.bf16ToFloat32");
    long long n = nv_as_int(countVal);
    long long i;
    if (src && dst && n > 0) {
        for (i = 0; i < n; i++) { dst[i] = nv_bf16_u16_to_f32(src[i]); }
    }
    return nv_nil;
}

static nv nv_ffi_f32_to_bf16_arr(nv srcVal, nv dstVal, nv countVal) {
    const float *NV_RESTRICT src = (const float *)nv_ffi_to_ptr(srcVal);
    uint16_t *NV_RESTRICT dst = (uint16_t *)nv_ffi_to_mut_ptr(dstVal, "ffi.float32ToBf16");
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
    const uint8_t *NV_RESTRICT src = (const uint8_t *)nv_ffi_to_ptr(srcVal);
    float *NV_RESTRICT dst = (float *)nv_ffi_to_mut_ptr(dstVal, "ffi.fp8e4m3ToFloat32");
    long long n = nv_as_int(countVal);
    long long i;
    if (src && dst && n > 0) {
        for (i = 0; i < n; i++) { dst[i] = NV_FP8E4M3_LUT[src[i]]; }
    }
    return nv_nil;
}

static nv nv_ffi_f32_to_fp8e4m3_arr(nv srcVal, nv dstVal, nv countVal) {
    const float *NV_RESTRICT src = (const float *)nv_ffi_to_ptr(srcVal);
    uint8_t *NV_RESTRICT dst = (uint8_t *)nv_ffi_to_mut_ptr(dstVal, "ffi.float32ToFp8e4m3");
    long long n = nv_as_int(countVal);
    long long i;
    if (src && dst && n > 0) {
        for (i = 0; i < n; i++) { dst[i] = nv_f32_to_fp8e4m3_u8(src[i]); }
    }
    return nv_nil;
}

static nv nv_ffi_load_f32_arr(nv dstVal, nv arrVal) {
    float *NV_RESTRICT dst = (float *)nv_ffi_to_mut_ptr(dstVal, "ffi.loadFloat32Array");
    int i;
    if (!dst || !arrVal || nv_type_of(arrVal) != NV_ARR) { return nv_int(0); }
    for (i = 0; i < arrVal->a->len; i++) {
        dst[i] = (float)nv_as_double(arrVal->a->items[i]);
    }
    return nv_int((long long)arrVal->a->len);
}

static nv nv_ffi_load_f32_arr_n(nv dstVal, nv maxCountVal, nv arrVal) {
    float *NV_RESTRICT dst = (float *)nv_ffi_to_mut_ptr(dstVal, "FfiFloat32Array.fromArray");
    long long cap = nv_as_int(maxCountVal);
    int i;
    if (!arrVal || nv_type_of(arrVal) != NV_ARR) { return nv_int(0); }
    if (cap < 0 || (long long)arrVal->a->len > cap) {
        nv_error("FfiFloat32Array.fromArray: input length %d exceeds buffer capacity %lld", arrVal->a->len, cap);
    }
    if (!dst && arrVal->a->len > 0) { nv_error("FfiFloat32Array.fromArray: null buffer"); }
    for (i = 0; i < arrVal->a->len; i++) {
        dst[i] = (float)nv_as_double(arrVal->a->items[i]);
    }
    return nv_int((long long)arrVal->a->len);
}

static nv nv_ffi_dump_f32_arr(nv srcVal, nv countVal) {
    const float *NV_RESTRICT src = (const float *)nv_ffi_to_ptr(srcVal);
    long long n = nv_as_int(countVal);
    nv out;
    long long i;
    if (!src || n <= 0) { return nv_arr(); }
    if (n > (long long)INT_MAX) {
        nv_error("ffi.dumpFloat32Array: length exceeds maximum array size (%lld)", n);
    }
    out = nv_arr_val_cap((int)n);
    for (i = 0; i < n; i++) {
        out->a->items[i] = nv_float((double)src[i]);
        out->a->len = (int)i + 1;
    }
    return out;
}

static inline unsigned int nv_ffi_dim_component(nv val, const char *label) {
    long long d = nv_as_int(val);
    if (d <= 0 || d > 0x7fffffffLL) {
        nv_error("gpu.launch: invalid %s dimension %lld (must be > 0)", label, d);
    }
    return (unsigned int)d;
}

static inline size_t nv_ffi_nonneg_size(nv val, const char *label) {
    long long n = nv_as_int(val);
    if (n < 0) {
        nv_error("gpu.launch: invalid %s %lld (must be >= 0)", label, n);
    }
    return (size_t)n;
}

static inline void nv_ffi_dim3_xyz(nv spec, unsigned int *x, unsigned int *y, unsigned int *z) {
    *x = 1u; *y = 1u; *z = 1u;
    if (!spec || spec == nv_nil) {
        nv_error("gpu.launch: grid/block dimension cannot be null");
    }
    if (nv_type_of(spec) == NV_ARR && spec->a) {
        int len = spec->a->len;
        if (len <= 0 || len > 3) {
            nv_error("gpu.launch: dimension array must have 1..3 elements (got %d)", len);
        }
        *x = nv_ffi_dim_component(spec->a->items[0], "x");
        if (len >= 2) { *y = nv_ffi_dim_component(spec->a->items[1], "y"); }
        if (len >= 3) { *z = nv_ffi_dim_component(spec->a->items[2], "z"); }
        return;
    }
    *x = nv_ffi_dim_component(spec, "x");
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
    operator const char *() const {
        if (!v || v == nv_nil) { return nullptr; }
        return nv_type_of(v) == NV_STR ? nv_cstr(v) : (const char *)nv_ffi_to_ptr(v);
    }
    operator char *() const {
        if (!v || v == nv_nil) { return nullptr; }
        return (char *)(nv_type_of(v) == NV_STR ? nv_cstr(v) : nv_ffi_to_ptr(v));
    }
    operator std::string() const {
        int n = 0;
        const char *s = nv_bin(v, &n);
        return s ? std::string(s, (size_t)n) : std::string();
    }
    operator std::string_view() const {
        int n = 0;
        const char *s = nv_bin(v, &n);
        return s ? std::string_view(s, (size_t)n) : std::string_view();
    }
    template <typename T, typename = std::enable_if_t<!std::is_same_v<std::remove_cv_t<T>, char>>>
    operator T *() const { return (T *)nv_ffi_to_ptr(v); }
    template <typename E, typename = std::enable_if_t<std::is_enum_v<E>>>
    operator E() const { return static_cast<E>(nv_as_int(v)); }
};

template <size_t N>
static inline nv nv_ffi_ret(const char (&arr)[N]) {
    size_t len = 0;
    while (len < N && arr[len] != '\0') { len++; }
    return nv_strn(arr, (int)len);
}

template <typename T>
static inline nv nv_ffi_ret(const T &val) {
    using D = std::decay_t<T>;
    if constexpr (std::is_same_v<D, nv> || std::is_same_v<D, const NvVal *>) {
        return (nv)val;
    } else if constexpr (std::is_same_v<D, std::nullptr_t>) {
        return nv_int(0);
    } else if constexpr (std::is_same_v<D, bool>) {
        return nv_bool(val ? 1 : 0);
    } else if constexpr (std::is_same_v<D, const char *> || std::is_same_v<D, char *>) {
        return val ? nv_str(val) : nv_nil;
    } else if constexpr (std::is_same_v<D, std::string> || std::is_same_v<D, std::string_view>) {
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

template <size_t N>
static inline void nv_ffi_set_field(char (&dst)[N], nv val) {
    int n = 0;
    const char *src = nv_bin(val, &n);
    size_t copyLen = (size_t)n;
    if (N == 0) { return; }
    if (copyLen >= N) { copyLen = N - 1; }
    if (copyLen > 0 && src) { memcpy(dst, src, copyLen); }
    dst[copyLen] = '\0';
}

template <typename T>
static inline void nv_ffi_set_field(T &dst, nv val) {
    dst = NvFfiArg{val};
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
#define NV_FFI_PTR_ARG(val) NvFfiArg{(val)}
#define NV_FFI_STR_ARG(val) NvFfiArg{(val)}
#else
#define NV_FFI_PTR_ARG(val) nv_ffi_to_ptr((val))
#define NV_FFI_STR_ARG(val) nv_cstr((val))
#endif

#endif /* NV_FFI_H */
