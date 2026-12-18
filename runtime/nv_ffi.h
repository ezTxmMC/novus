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
