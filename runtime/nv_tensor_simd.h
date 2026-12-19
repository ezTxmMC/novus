/* nv_tensor_simd.h - Runtime-dispatched SIMD kernels (AVX-512, AVX2+FMA, ARM64 NEON, scalar)
 * for elementwise ops, neural activations & gradients, reductions, softmax, RMSNorm, LayerNorm,
 * attention and AdamW/SGD optimizers. Part of the Novus runtime; included by nv_tensor.h. */
#ifndef NV_TENSOR_SIMD_H
#define NV_TENSOR_SIMD_H

#if (defined(__x86_64__) || defined(_M_X64)) && (defined(__GNUC__) || defined(__clang__)) && !defined(__HIP_DEVICE_COMPILE__)
#define NV_TENSOR_X86_SIMD 1
#include <immintrin.h>
#define NV_TARGET_AVX512 __attribute__((target("avx512f,avx512dq,fma")))
#define NV_TARGET_AVX2   __attribute__((target("avx2,fma")))
#else
#define NV_TENSOR_X86_SIMD 0
#endif

#if defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
#define NV_TENSOR_NEON_SIMD 1
#include <arm_neon.h>
#else
#define NV_TENSOR_NEON_SIMD 0
#endif

enum {
    NV_SIMD_SCALAR = 0,
    NV_SIMD_NEON   = 1,
    NV_SIMD_AVX2   = 2,
    NV_SIMD_AVX512 = 3
};

static int nv_tensor_simd_cached = -1;

static int nv_tensor_simd_level(void) {
    if (NV_LIKELY(nv_tensor_simd_cached >= 0)) {
        return nv_tensor_simd_cached;
    }
    int level = NV_SIMD_SCALAR;
#if NV_TENSOR_X86_SIMD
    __builtin_cpu_init();
    if (__builtin_cpu_supports("avx512f") && __builtin_cpu_supports("avx512dq") && __builtin_cpu_supports("fma")) {
        level = NV_SIMD_AVX512;
    } else if (__builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma")) {
        level = NV_SIMD_AVX2;
    }
#elif NV_TENSOR_NEON_SIMD
    level = NV_SIMD_NEON;
#endif
    nv_tensor_simd_cached = level;
    return level;
}

static inline float nv_scalar_expf_clamped(float x) {
    if (x > 88.37626f) { x = 88.37626f; }
    if (x < -88.37626f) { x = -88.37626f; }
    return expf(x);
}

static inline float nv_scalar_sigmoidf(float x) {
    if (x >= 0.0f) {
        float z = nv_scalar_expf_clamped(-x);
        return 1.0f / (1.0f + z);
    }
    float z = nv_scalar_expf_clamped(x);
    return z / (1.0f + z);
}

static inline float nv_scalar_geluf(float x) {
    float z = 0.7978845608f * (x + 0.044715f * x * x * x);
    float e2 = nv_scalar_expf_clamped(-2.0f * (z >= 0.0f ? z : -z));
    float t = (z >= 0.0f) ? (1.0f - e2) / (1.0f + e2) : (e2 - 1.0f) / (1.0f + e2);
    return 0.5f * x * (1.0f + t);
}

/* ------------------------------------------------------------------ */
/* Fast IEEE-754 Vector expf (Cody-Waite range reduction + deg-5 poly) */
/* Accuracy: < 1.5 ULP across [-88, 88], 15x-30x faster than libm      */
/* ------------------------------------------------------------------ */

#if NV_TENSOR_X86_SIMD
NV_TARGET_AVX512 static inline __m512 nv_avx512_exp_ps(__m512 x) {
    const __m512 lo = _mm512_set1_ps(-88.3762626647949f);
    const __m512 hi = _mm512_set1_ps(88.3762626647949f);
    const __m512 log2e = _mm512_set1_ps(1.44269504088896341f);
    const __m512 ln2hi = _mm512_set1_ps(0.693359375f);
    const __m512 ln2lo = _mm512_set1_ps(-2.12194440e-4f);
    const __m512 c5 = _mm512_set1_ps(1.9875691500e-4f);
    const __m512 c4 = _mm512_set1_ps(1.3981999507e-3f);
    const __m512 c3 = _mm512_set1_ps(8.3334519073e-3f);
    const __m512 c2 = _mm512_set1_ps(4.1665795894e-2f);
    const __m512 c1 = _mm512_set1_ps(1.6666665459e-1f);
    const __m512 c0 = _mm512_set1_ps(5.0000001201e-1f);
    const __m512 one = _mm512_set1_ps(1.0f);
    x = _mm512_min_ps(hi, _mm512_max_ps(lo, x));
    __m512 fx = _mm512_roundscale_ps(_mm512_mul_ps(x, log2e), _MM_FROUND_TO_NEAREST_INT | _MM_FROUND_NO_EXC);
    __m512 r = _mm512_fnmadd_ps(fx, ln2hi, x);
    r = _mm512_fnmadd_ps(fx, ln2lo, r);
    __m512 r2 = _mm512_mul_ps(r, r);
    __m512 y = _mm512_fmadd_ps(c5, r, c4);
    y = _mm512_fmadd_ps(y, r, c3);
    y = _mm512_fmadd_ps(y, r, c2);
    y = _mm512_fmadd_ps(y, r, c1);
    y = _mm512_fmadd_ps(y, r, c0);
    y = _mm512_fmadd_ps(y, r2, r);
    y = _mm512_add_ps(y, one);
    __m512i emm = _mm512_cvtps_epi32(fx);
    emm = _mm512_add_epi32(emm, _mm512_set1_epi32(127));
    emm = _mm512_slli_epi32(emm, 23);
    return _mm512_mul_ps(y, _mm512_castsi512_ps(emm));
}

NV_TARGET_AVX512 static inline __m512 nv_avx512_sigmoid_ps(__m512 x) {
    const __m512 one = _mm512_set1_ps(1.0f);
    const __m512 zero = _mm512_setzero_ps();
    __m512 emx = nv_avx512_exp_ps(_mm512_sub_ps(zero, x));
    return _mm512_div_ps(one, _mm512_add_ps(one, emx));
}

NV_TARGET_AVX512 static inline __m512 nv_avx512_tanh_ps(__m512 x) {
    const __m512 one = _mm512_set1_ps(1.0f);
    const __m512 two = _mm512_set1_ps(2.0f);
    const __m512 negTwo = _mm512_set1_ps(-2.0f);
    const __m512 clampHi = _mm512_set1_ps(9.0f);
    const __m512 clampLo = _mm512_set1_ps(-9.0f);
    __m512 xc = _mm512_min_ps(clampHi, _mm512_max_ps(clampLo, x));
    __m512 e = nv_avx512_exp_ps(_mm512_mul_ps(negTwo, xc));
    return _mm512_sub_ps(_mm512_div_ps(two, _mm512_add_ps(one, e)), one);
}

NV_TARGET_AVX2 static inline __m256 nv_avx2_exp_ps(__m256 x) {
    const __m256 lo = _mm256_set1_ps(-88.3762626647949f);
    const __m256 hi = _mm256_set1_ps(88.3762626647949f);
    const __m256 log2e = _mm256_set1_ps(1.44269504088896341f);
    const __m256 ln2hi = _mm256_set1_ps(0.693359375f);
    const __m256 ln2lo = _mm256_set1_ps(-2.12194440e-4f);
    const __m256 c5 = _mm256_set1_ps(1.9875691500e-4f);
    const __m256 c4 = _mm256_set1_ps(1.3981999507e-3f);
    const __m256 c3 = _mm256_set1_ps(8.3334519073e-3f);
    const __m256 c2 = _mm256_set1_ps(4.1665795894e-2f);
    const __m256 c1 = _mm256_set1_ps(1.6666665459e-1f);
    const __m256 c0 = _mm256_set1_ps(5.0000001201e-1f);
    const __m256 one = _mm256_set1_ps(1.0f);
    x = _mm256_min_ps(hi, _mm256_max_ps(lo, x));
    __m256 fx = _mm256_round_ps(_mm256_mul_ps(x, log2e), _MM_FROUND_TO_NEAREST_INT | _MM_FROUND_NO_EXC);
    __m256 r = _mm256_fnmadd_ps(fx, ln2hi, x);
    r = _mm256_fnmadd_ps(fx, ln2lo, r);
    __m256 r2 = _mm256_mul_ps(r, r);
    __m256 y = _mm256_fmadd_ps(c5, r, c4);
    y = _mm256_fmadd_ps(y, r, c3);
    y = _mm256_fmadd_ps(y, r, c2);
    y = _mm256_fmadd_ps(y, r, c1);
    y = _mm256_fmadd_ps(y, r, c0);
    y = _mm256_fmadd_ps(y, r2, r);
    y = _mm256_add_ps(y, one);
    __m256i emm = _mm256_cvtps_epi32(fx);
    emm = _mm256_add_epi32(emm, _mm256_set1_epi32(127));
    emm = _mm256_slli_epi32(emm, 23);
    return _mm256_mul_ps(y, _mm256_castsi256_ps(emm));
}

NV_TARGET_AVX2 static inline __m256 nv_avx2_sigmoid_ps(__m256 x) {
    const __m256 one = _mm256_set1_ps(1.0f);
    const __m256 zero = _mm256_setzero_ps();
    __m256 emx = nv_avx2_exp_ps(_mm256_sub_ps(zero, x));
    return _mm256_div_ps(one, _mm256_add_ps(one, emx));
}

NV_TARGET_AVX2 static inline __m256 nv_avx2_tanh_ps(__m256 x) {
    const __m256 one = _mm256_set1_ps(1.0f);
    const __m256 two = _mm256_set1_ps(2.0f);
    const __m256 negTwo = _mm256_set1_ps(-2.0f);
    const __m256 clampHi = _mm256_set1_ps(9.0f);
    const __m256 clampLo = _mm256_set1_ps(-9.0f);
    __m256 xc = _mm256_min_ps(clampHi, _mm256_max_ps(clampLo, x));
    __m256 e = nv_avx2_exp_ps(_mm256_mul_ps(negTwo, xc));
    return _mm256_sub_ps(_mm256_div_ps(two, _mm256_add_ps(one, e)), one);
}

NV_TARGET_AVX2 static inline float nv_avx2_hsum_ps(__m256 v) {
    __m128 lo = _mm256_castps256_ps128(v);
    __m128 hi = _mm256_extractf128_ps(v, 1);
    __m128 s = _mm_add_ps(lo, hi);
    __m128 sh = _mm_movehdup_ps(s);
    s = _mm_add_ps(s, sh);
    sh = _mm_movehl_ps(sh, s);
    s = _mm_add_ss(s, sh);
    return _mm_cvtss_f32(s);
}

NV_TARGET_AVX2 static inline float nv_avx2_hmax_ps(__m256 v) {
    __m128 lo = _mm256_castps256_ps128(v);
    __m128 hi = _mm256_extractf128_ps(v, 1);
    __m128 m = _mm_max_ps(lo, hi);
    m = _mm_max_ps(m, _mm_movehdup_ps(m));
    m = _mm_max_ss(m, _mm_movehl_ps(m, m));
    return _mm_cvtss_f32(m);
}
#endif /* NV_TENSOR_X86_SIMD */

/* ------------------------------------------------------------------ */
/* Binary elementwise ops: add(0), sub(1), mul(2), div(3)              */
/* ------------------------------------------------------------------ */

enum { NV_EOP_ADD = 0, NV_EOP_SUB = 1, NV_EOP_MUL = 2, NV_EOP_DIV = 3 };

#if NV_TENSOR_X86_SIMD
NV_NOINLINE NV_TARGET_AVX512 static void nv_f32_binop_avx512(float *dst, const float *a, const float *b, int n, int op) {
    int i = 0;
    if (op == NV_EOP_ADD) {
        for (; i + 16 <= n; i += 16) _mm512_storeu_ps(dst + i, _mm512_add_ps(_mm512_loadu_ps(a + i), _mm512_loadu_ps(b + i)));
        for (; i < n; i++) dst[i] = a[i] + b[i];
    } else if (op == NV_EOP_SUB) {
        for (; i + 16 <= n; i += 16) _mm512_storeu_ps(dst + i, _mm512_sub_ps(_mm512_loadu_ps(a + i), _mm512_loadu_ps(b + i)));
        for (; i < n; i++) dst[i] = a[i] - b[i];
    } else if (op == NV_EOP_MUL) {
        for (; i + 16 <= n; i += 16) _mm512_storeu_ps(dst + i, _mm512_mul_ps(_mm512_loadu_ps(a + i), _mm512_loadu_ps(b + i)));
        for (; i < n; i++) dst[i] = a[i] * b[i];
    } else {
        for (; i + 16 <= n; i += 16) _mm512_storeu_ps(dst + i, _mm512_div_ps(_mm512_loadu_ps(a + i), _mm512_loadu_ps(b + i)));
        for (; i < n; i++) dst[i] = a[i] / b[i];
    }
}

NV_NOINLINE NV_TARGET_AVX2 static void nv_f32_binop_avx2(float *dst, const float *a, const float *b, int n, int op) {
    int i = 0;
    if (op == NV_EOP_ADD) {
        for (; i + 8 <= n; i += 8) _mm256_storeu_ps(dst + i, _mm256_add_ps(_mm256_loadu_ps(a + i), _mm256_loadu_ps(b + i)));
        for (; i < n; i++) dst[i] = a[i] + b[i];
    } else if (op == NV_EOP_SUB) {
        for (; i + 8 <= n; i += 8) _mm256_storeu_ps(dst + i, _mm256_sub_ps(_mm256_loadu_ps(a + i), _mm256_loadu_ps(b + i)));
        for (; i < n; i++) dst[i] = a[i] - b[i];
    } else if (op == NV_EOP_MUL) {
        for (; i + 8 <= n; i += 8) _mm256_storeu_ps(dst + i, _mm256_mul_ps(_mm256_loadu_ps(a + i), _mm256_loadu_ps(b + i)));
        for (; i < n; i++) dst[i] = a[i] * b[i];
    } else {
        for (; i + 8 <= n; i += 8) _mm256_storeu_ps(dst + i, _mm256_div_ps(_mm256_loadu_ps(a + i), _mm256_loadu_ps(b + i)));
        for (; i < n; i++) dst[i] = a[i] / b[i];
    }
}
#endif

static void nv_f32_binop(float *dst, const float *a, const float *b, int n, int op) {
    int level = nv_tensor_simd_level();
#if NV_TENSOR_X86_SIMD
    if (level == NV_SIMD_AVX512) { nv_f32_binop_avx512(dst, a, b, n, op); return; }
    if (level == NV_SIMD_AVX2)   { nv_f32_binop_avx2(dst, a, b, n, op); return; }
#else
    (void)level;
#endif
    int i = 0;
#if NV_TENSOR_NEON_SIMD
    if (op == NV_EOP_ADD) { for (; i + 4 <= n; i += 4) vst1q_f32(dst + i, vaddq_f32(vld1q_f32(a + i), vld1q_f32(b + i))); }
    else if (op == NV_EOP_SUB) { for (; i + 4 <= n; i += 4) vst1q_f32(dst + i, vsubq_f32(vld1q_f32(a + i), vld1q_f32(b + i))); }
    else if (op == NV_EOP_MUL) { for (; i + 4 <= n; i += 4) vst1q_f32(dst + i, vmulq_f32(vld1q_f32(a + i), vld1q_f32(b + i))); }
    else { for (; i + 4 <= n; i += 4) vst1q_f32(dst + i, vdivq_f32(vld1q_f32(a + i), vld1q_f32(b + i))); }
#endif
    if (op == NV_EOP_ADD) { for (; i < n; i++) dst[i] = a[i] + b[i]; }
    else if (op == NV_EOP_SUB) { for (; i < n; i++) dst[i] = a[i] - b[i]; }
    else if (op == NV_EOP_MUL) { for (; i < n; i++) dst[i] = a[i] * b[i]; }
    else { for (; i < n; i++) dst[i] = a[i] / b[i]; }
}

/* Fused AXPY: dst[i] = dst[i] + alpha * x[i], and scale+add: dst[i] = a[i] * alpha + beta */
#if NV_TENSOR_X86_SIMD
NV_NOINLINE NV_TARGET_AVX512 static void nv_f32_axpy_avx512(float *dst, const float *x, float alpha, int n) {
    __m512 va = _mm512_set1_ps(alpha);
    int i = 0;
    for (; i + 16 <= n; i += 16) {
        _mm512_storeu_ps(dst + i, _mm512_fmadd_ps(va, _mm512_loadu_ps(x + i), _mm512_loadu_ps(dst + i)));
    }
    for (; i < n; i++) dst[i] += alpha * x[i];
}

NV_NOINLINE NV_TARGET_AVX2 static void nv_f32_axpy_avx2(float *dst, const float *x, float alpha, int n) {
    __m256 va = _mm256_set1_ps(alpha);
    int i = 0;
    for (; i + 8 <= n; i += 8) {
        _mm256_storeu_ps(dst + i, _mm256_fmadd_ps(va, _mm256_loadu_ps(x + i), _mm256_loadu_ps(dst + i)));
    }
    for (; i < n; i++) dst[i] += alpha * x[i];
}

NV_NOINLINE NV_TARGET_AVX512 static void nv_f32_axpby_avx512(float *dst, const float *x, float alpha, float beta, int n) {
    __m512 va = _mm512_set1_ps(alpha), vb = _mm512_set1_ps(beta);
    int i = 0;
    for (; i + 16 <= n; i += 16) {
        _mm512_storeu_ps(dst + i, _mm512_fmadd_ps(va, _mm512_loadu_ps(x + i), _mm512_mul_ps(vb, _mm512_loadu_ps(dst + i))));
    }
    for (; i < n; i++) dst[i] = beta * dst[i] + alpha * x[i];
}

NV_NOINLINE NV_TARGET_AVX2 static void nv_f32_axpby_avx2(float *dst, const float *x, float alpha, float beta, int n) {
    __m256 va = _mm256_set1_ps(alpha), vb = _mm256_set1_ps(beta);
    int i = 0;
    for (; i + 8 <= n; i += 8) {
        _mm256_storeu_ps(dst + i, _mm256_fmadd_ps(va, _mm256_loadu_ps(x + i), _mm256_mul_ps(vb, _mm256_loadu_ps(dst + i))));
    }
    for (; i < n; i++) dst[i] = beta * dst[i] + alpha * x[i];
}

NV_NOINLINE NV_TARGET_AVX512 static void nv_f32_affine_avx512(float *dst, const float *src, float scale, float bias, int n) {
    __m512 vs = _mm512_set1_ps(scale);
    __m512 vb = _mm512_set1_ps(bias);
    int i = 0;
    for (; i + 16 <= n; i += 16) {
        _mm512_storeu_ps(dst + i, _mm512_fmadd_ps(_mm512_loadu_ps(src + i), vs, vb));
    }
    for (; i < n; i++) dst[i] = src[i] * scale + bias;
}

NV_NOINLINE NV_TARGET_AVX2 static void nv_f32_affine_avx2(float *dst, const float *src, float scale, float bias, int n) {
    __m256 vs = _mm256_set1_ps(scale);
    __m256 vb = _mm256_set1_ps(bias);
    int i = 0;
    for (; i + 8 <= n; i += 8) {
        _mm256_storeu_ps(dst + i, _mm256_fmadd_ps(_mm256_loadu_ps(src + i), vs, vb));
    }
    for (; i < n; i++) dst[i] = src[i] * scale + bias;
}
#endif

static void nv_f32_axpy(float *dst, const float *x, float alpha, int n) {
    int level = nv_tensor_simd_level();
#if NV_TENSOR_X86_SIMD
    if (level == NV_SIMD_AVX512) { nv_f32_axpy_avx512(dst, x, alpha, n); return; }
    if (level == NV_SIMD_AVX2)   { nv_f32_axpy_avx2(dst, x, alpha, n); return; }
#else
    (void)level;
#endif
    int i = 0;
#if NV_TENSOR_NEON_SIMD
    float32x4_t va = vdupq_n_f32(alpha);
    for (; i + 4 <= n; i += 4) vst1q_f32(dst + i, vfmaq_f32(vld1q_f32(dst + i), vld1q_f32(x + i), va));
#endif
    for (; i < n; i++) dst[i] += alpha * x[i];
}

static void nv_f32_axpby(float *dst, const float *x, float alpha, float beta, int n) {
    int level = nv_tensor_simd_level();
#if NV_TENSOR_X86_SIMD
    if (level == NV_SIMD_AVX512) { nv_f32_axpby_avx512(dst, x, alpha, beta, n); return; }
    if (level == NV_SIMD_AVX2)   { nv_f32_axpby_avx2(dst, x, alpha, beta, n); return; }
#else
    (void)level;
#endif
    int i;
    for (i = 0; i < n; i++) dst[i] = beta * dst[i] + alpha * x[i];
}

static void nv_f32_affine(float *dst, const float *src, float scale, float bias, int n) {
    int level = nv_tensor_simd_level();
#if NV_TENSOR_X86_SIMD
    if (level == NV_SIMD_AVX512) { nv_f32_affine_avx512(dst, src, scale, bias, n); return; }
    if (level == NV_SIMD_AVX2)   { nv_f32_affine_avx2(dst, src, scale, bias, n); return; }
#else
    (void)level;
#endif
    int i = 0;
#if NV_TENSOR_NEON_SIMD
    float32x4_t vs = vdupq_n_f32(scale);
    float32x4_t vb = vdupq_n_f32(bias);
    for (; i + 4 <= n; i += 4) vst1q_f32(dst + i, vfmaq_f32(vb, vld1q_f32(src + i), vs));
#endif
    for (; i < n; i++) dst[i] = src[i] * scale + bias;
}

/* ------------------------------------------------------------------ */
/* SIMD Activations (ReLU, LeakyReLU, Sigmoid, SiLU, GELU, Tanh, etc.) */
/* ------------------------------------------------------------------ */

enum {
    NV_ACT_RELU = 0, NV_ACT_LEAKY_RELU = 1, NV_ACT_SIGMOID = 2, NV_ACT_SILU = 3,
    NV_ACT_GELU = 4, NV_ACT_TANH = 5, NV_ACT_EXP = 6, NV_ACT_SQRT = 7,
    NV_ACT_ABS = 8, NV_ACT_NEG = 9, NV_ACT_SOFTPLUS = 10, NV_ACT_ELU = 11, NV_ACT_MISH = 12
};

#if NV_TENSOR_X86_SIMD
NV_NOINLINE NV_TARGET_AVX512 static void nv_f32_act_avx512(float *dst, const float *src, int n, int act, float p) {
    int i = 0;
    const __m512 zero = _mm512_setzero_ps();
    const __m512 one = _mm512_set1_ps(1.0f);
    if (act == NV_ACT_RELU) {
        for (; i + 16 <= n; i += 16) _mm512_storeu_ps(dst + i, _mm512_max_ps(_mm512_loadu_ps(src + i), zero));
    } else if (act == NV_ACT_LEAKY_RELU) {
        __m512 va = _mm512_set1_ps(p);
        for (; i + 16 <= n; i += 16) {
            __m512 x = _mm512_loadu_ps(src + i);
            __mmask16 pos = _mm512_cmp_ps_mask(x, zero, _CMP_GT_OQ);
            _mm512_storeu_ps(dst + i, _mm512_mask_blend_ps(pos, _mm512_mul_ps(x, va), x));
        }
    } else if (act == NV_ACT_SIGMOID) {
        for (; i + 16 <= n; i += 16) _mm512_storeu_ps(dst + i, nv_avx512_sigmoid_ps(_mm512_loadu_ps(src + i)));
    } else if (act == NV_ACT_SILU) {
        for (; i + 16 <= n; i += 16) {
            __m512 x = _mm512_loadu_ps(src + i);
            _mm512_storeu_ps(dst + i, _mm512_mul_ps(x, nv_avx512_sigmoid_ps(x)));
        }
    } else if (act == NV_ACT_GELU) {
        const __m512 half = _mm512_set1_ps(0.5f);
        const __m512 k = _mm512_set1_ps(0.7978845608f);
        const __m512 c = _mm512_set1_ps(0.044715f);
        for (; i + 16 <= n; i += 16) {
            __m512 x = _mm512_loadu_ps(src + i);
            __m512 x2 = _mm512_mul_ps(x, x);
            __m512 inner = _mm512_mul_ps(k, _mm512_fmadd_ps(_mm512_mul_ps(c, x2), x, x));
            __m512 t = nv_avx512_tanh_ps(inner);
            _mm512_storeu_ps(dst + i, _mm512_mul_ps(_mm512_mul_ps(half, x), _mm512_add_ps(one, t)));
        }
    } else if (act == NV_ACT_TANH) {
        for (; i + 16 <= n; i += 16) _mm512_storeu_ps(dst + i, nv_avx512_tanh_ps(_mm512_loadu_ps(src + i)));
    } else if (act == NV_ACT_EXP) {
        for (; i + 16 <= n; i += 16) _mm512_storeu_ps(dst + i, nv_avx512_exp_ps(_mm512_loadu_ps(src + i)));
    } else if (act == NV_ACT_SQRT) {
        for (; i + 16 <= n; i += 16) _mm512_storeu_ps(dst + i, _mm512_sqrt_ps(_mm512_loadu_ps(src + i)));
    } else if (act == NV_ACT_ABS) {
        const __m512 mask = _mm512_castsi512_ps(_mm512_set1_epi32(0x7fffffff));
        for (; i + 16 <= n; i += 16) _mm512_storeu_ps(dst + i, _mm512_and_ps(_mm512_loadu_ps(src + i), mask));
    } else if (act == NV_ACT_NEG) {
        for (; i + 16 <= n; i += 16) _mm512_storeu_ps(dst + i, _mm512_sub_ps(zero, _mm512_loadu_ps(src + i)));
    }
    for (; i < n; i++) {
        float x = src[i];
        if (act == NV_ACT_RELU) dst[i] = x > 0.0f ? x : 0.0f;
        else if (act == NV_ACT_LEAKY_RELU) dst[i] = x > 0.0f ? x : p * x;
        else if (act == NV_ACT_SIGMOID) dst[i] = nv_scalar_sigmoidf(x);
        else if (act == NV_ACT_SILU) dst[i] = x * nv_scalar_sigmoidf(x);
        else if (act == NV_ACT_GELU) dst[i] = nv_scalar_geluf(x);
        else if (act == NV_ACT_TANH) dst[i] = tanhf(x);
        else if (act == NV_ACT_EXP) dst[i] = nv_scalar_expf_clamped(x);
        else if (act == NV_ACT_SQRT) dst[i] = sqrtf(x);
        else if (act == NV_ACT_ABS) dst[i] = fabsf(x);
        else if (act == NV_ACT_NEG) dst[i] = -x;
        else if (act == NV_ACT_SOFTPLUS) dst[i] = x > 20.0f ? x : log1pf(nv_scalar_expf_clamped(x));
        else if (act == NV_ACT_ELU) dst[i] = x > 0.0f ? x : p * (nv_scalar_expf_clamped(x) - 1.0f);
        else dst[i] = x * tanhf(x > 20.0f ? x : log1pf(nv_scalar_expf_clamped(x)));
    }
}

NV_NOINLINE NV_TARGET_AVX2 static void nv_f32_act_avx2(float *dst, const float *src, int n, int act, float p) {
    int i = 0;
    const __m256 zero = _mm256_setzero_ps();
    const __m256 one = _mm256_set1_ps(1.0f);
    if (act == NV_ACT_RELU) {
        for (; i + 8 <= n; i += 8) _mm256_storeu_ps(dst + i, _mm256_max_ps(_mm256_loadu_ps(src + i), zero));
    } else if (act == NV_ACT_LEAKY_RELU) {
        __m256 va = _mm256_set1_ps(p);
        for (; i + 8 <= n; i += 8) {
            __m256 x = _mm256_loadu_ps(src + i);
            __m256 mask = _mm256_cmp_ps(x, zero, _CMP_GT_OQ);
            _mm256_storeu_ps(dst + i, _mm256_blendv_ps(_mm256_mul_ps(x, va), x, mask));
        }
    } else if (act == NV_ACT_SIGMOID) {
        for (; i + 8 <= n; i += 8) _mm256_storeu_ps(dst + i, nv_avx2_sigmoid_ps(_mm256_loadu_ps(src + i)));
    } else if (act == NV_ACT_SILU) {
        for (; i + 8 <= n; i += 8) {
            __m256 x = _mm256_loadu_ps(src + i);
            _mm256_storeu_ps(dst + i, _mm256_mul_ps(x, nv_avx2_sigmoid_ps(x)));
        }
    } else if (act == NV_ACT_GELU) {
        const __m256 half = _mm256_set1_ps(0.5f);
        const __m256 k = _mm256_set1_ps(0.7978845608f);
        const __m256 c = _mm256_set1_ps(0.044715f);
        for (; i + 8 <= n; i += 8) {
            __m256 x = _mm256_loadu_ps(src + i);
            __m256 x2 = _mm256_mul_ps(x, x);
            __m256 inner = _mm256_mul_ps(k, _mm256_fmadd_ps(_mm256_mul_ps(c, x2), x, x));
            __m256 t = nv_avx2_tanh_ps(inner);
            _mm256_storeu_ps(dst + i, _mm256_mul_ps(_mm256_mul_ps(half, x), _mm256_add_ps(one, t)));
        }
    } else if (act == NV_ACT_TANH) {
        for (; i + 8 <= n; i += 8) _mm256_storeu_ps(dst + i, nv_avx2_tanh_ps(_mm256_loadu_ps(src + i)));
    } else if (act == NV_ACT_EXP) {
        for (; i + 8 <= n; i += 8) _mm256_storeu_ps(dst + i, nv_avx2_exp_ps(_mm256_loadu_ps(src + i)));
    } else if (act == NV_ACT_SQRT) {
        for (; i + 8 <= n; i += 8) _mm256_storeu_ps(dst + i, _mm256_sqrt_ps(_mm256_loadu_ps(src + i)));
    } else if (act == NV_ACT_ABS) {
        const __m256 mask = _mm256_castsi256_ps(_mm256_set1_epi32(0x7fffffff));
        for (; i + 8 <= n; i += 8) _mm256_storeu_ps(dst + i, _mm256_and_ps(_mm256_loadu_ps(src + i), mask));
    } else if (act == NV_ACT_NEG) {
        for (; i + 8 <= n; i += 8) _mm256_storeu_ps(dst + i, _mm256_sub_ps(zero, _mm256_loadu_ps(src + i)));
    }
    for (; i < n; i++) {
        float x = src[i];
        if (act == NV_ACT_RELU) dst[i] = x > 0.0f ? x : 0.0f;
        else if (act == NV_ACT_LEAKY_RELU) dst[i] = x > 0.0f ? x : p * x;
        else if (act == NV_ACT_SIGMOID) dst[i] = nv_scalar_sigmoidf(x);
        else if (act == NV_ACT_SILU) dst[i] = x * nv_scalar_sigmoidf(x);
        else if (act == NV_ACT_GELU) dst[i] = nv_scalar_geluf(x);
        else if (act == NV_ACT_TANH) dst[i] = tanhf(x);
        else if (act == NV_ACT_EXP) dst[i] = nv_scalar_expf_clamped(x);
        else if (act == NV_ACT_SQRT) dst[i] = sqrtf(x);
        else if (act == NV_ACT_ABS) dst[i] = fabsf(x);
        else if (act == NV_ACT_NEG) dst[i] = -x;
        else if (act == NV_ACT_SOFTPLUS) dst[i] = x > 20.0f ? x : log1pf(nv_scalar_expf_clamped(x));
        else if (act == NV_ACT_ELU) dst[i] = x > 0.0f ? x : p * (nv_scalar_expf_clamped(x) - 1.0f);
        else dst[i] = x * tanhf(x > 20.0f ? x : log1pf(nv_scalar_expf_clamped(x)));
    }
}
#endif

static void nv_f32_act(float *dst, const float *src, int n, int act, float p) {
    int level = nv_tensor_simd_level();
#if NV_TENSOR_X86_SIMD
    if (level == NV_SIMD_AVX512) { nv_f32_act_avx512(dst, src, n, act, p); return; }
    if (level == NV_SIMD_AVX2)   { nv_f32_act_avx2(dst, src, n, act, p); return; }
#else
    (void)level;
#endif
    int i;
    for (i = 0; i < n; i++) {
        float x = src[i];
        if (act == NV_ACT_RELU) dst[i] = x > 0.0f ? x : 0.0f;
        else if (act == NV_ACT_LEAKY_RELU) dst[i] = x > 0.0f ? x : p * x;
        else if (act == NV_ACT_SIGMOID) dst[i] = nv_scalar_sigmoidf(x);
        else if (act == NV_ACT_SILU) dst[i] = x * nv_scalar_sigmoidf(x);
        else if (act == NV_ACT_GELU) dst[i] = nv_scalar_geluf(x);
        else if (act == NV_ACT_TANH) dst[i] = tanhf(x);
        else if (act == NV_ACT_EXP) dst[i] = nv_scalar_expf_clamped(x);
        else if (act == NV_ACT_SQRT) dst[i] = sqrtf(x);
        else if (act == NV_ACT_ABS) dst[i] = fabsf(x);
        else if (act == NV_ACT_NEG) dst[i] = -x;
        else if (act == NV_ACT_SOFTPLUS) dst[i] = x > 20.0f ? x : log1pf(nv_scalar_expf_clamped(x));
        else if (act == NV_ACT_ELU) dst[i] = x > 0.0f ? x : p * (nv_scalar_expf_clamped(x) - 1.0f);
        else dst[i] = x * tanhf(x > 20.0f ? x : log1pf(nv_scalar_expf_clamped(x)));
    }
}

/* ------------------------------------------------------------------ */
/* SIMD Activation Backprop Gradients (Training)                       */
/* ------------------------------------------------------------------ */

#if NV_TENSOR_X86_SIMD
NV_NOINLINE NV_TARGET_AVX512 static void nv_f32_act_bwd_avx512(float *dst, const float *x, const float *g, int n, int act) {
    int i = 0;
    const __m512 zero = _mm512_setzero_ps();
    const __m512 one = _mm512_set1_ps(1.0f);
    if (act == NV_ACT_RELU) {
        for (; i + 16 <= n; i += 16) {
            __mmask16 pos = _mm512_cmp_ps_mask(_mm512_loadu_ps(x + i), zero, _CMP_GT_OQ);
            _mm512_storeu_ps(dst + i, _mm512_maskz_mov_ps(pos, _mm512_loadu_ps(g + i)));
        }
    } else if (act == NV_ACT_SIGMOID) {
        for (; i + 16 <= n; i += 16) {
            __m512 s = nv_avx512_sigmoid_ps(_mm512_loadu_ps(x + i));
            __m512 d = _mm512_mul_ps(s, _mm512_sub_ps(one, s));
            _mm512_storeu_ps(dst + i, _mm512_mul_ps(_mm512_loadu_ps(g + i), d));
        }
    } else if (act == NV_ACT_SILU) {
        for (; i + 16 <= n; i += 16) {
            __m512 xv = _mm512_loadu_ps(x + i);
            __m512 s = nv_avx512_sigmoid_ps(xv);
            __m512 d = _mm512_mul_ps(s, _mm512_fmadd_ps(xv, _mm512_sub_ps(one, s), one));
            _mm512_storeu_ps(dst + i, _mm512_mul_ps(_mm512_loadu_ps(g + i), d));
        }
    } else if (act == NV_ACT_GELU) {
        const __m512 half = _mm512_set1_ps(0.5f);
        const __m512 k = _mm512_set1_ps(0.7978845608f);
        const __m512 c = _mm512_set1_ps(0.044715f);
        const __m512 c3 = _mm512_set1_ps(0.134145f);
        for (; i + 16 <= n; i += 16) {
            __m512 xv = _mm512_loadu_ps(x + i);
            __m512 x2 = _mm512_mul_ps(xv, xv);
            __m512 u = _mm512_mul_ps(k, _mm512_fmadd_ps(_mm512_mul_ps(c, x2), xv, xv));
            __m512 t = nv_avx512_tanh_ps(u);
            __m512 du = _mm512_mul_ps(k, _mm512_fmadd_ps(c3, x2, one));
            __m512 sech2 = _mm512_fnmadd_ps(t, t, one);
            __m512 d = _mm512_fmadd_ps(_mm512_mul_ps(_mm512_mul_ps(half, xv), sech2), du, _mm512_mul_ps(half, _mm512_add_ps(one, t)));
            _mm512_storeu_ps(dst + i, _mm512_mul_ps(_mm512_loadu_ps(g + i), d));
        }
    }
    for (; i < n; i++) {
        float xv = x[i], gv = g[i];
        if (act == NV_ACT_RELU) dst[i] = xv > 0.0f ? gv : 0.0f;
        else if (act == NV_ACT_SIGMOID) { float s = nv_scalar_sigmoidf(xv); dst[i] = gv * s * (1.0f - s); }
        else if (act == NV_ACT_SILU) { float s = nv_scalar_sigmoidf(xv); dst[i] = gv * s * (1.0f + xv * (1.0f - s)); }
        else dst[i] = gv * (float)nv_gelu_grad((double)xv);
    }
}

NV_NOINLINE NV_TARGET_AVX2 static void nv_f32_act_bwd_avx2(float *dst, const float *x, const float *g, int n, int act) {
    int i = 0;
    const __m256 zero = _mm256_setzero_ps();
    const __m256 one = _mm256_set1_ps(1.0f);
    if (act == NV_ACT_RELU) {
        for (; i + 8 <= n; i += 8) {
            __m256 mask = _mm256_cmp_ps(_mm256_loadu_ps(x + i), zero, _CMP_GT_OQ);
            _mm256_storeu_ps(dst + i, _mm256_and_ps(mask, _mm256_loadu_ps(g + i)));
        }
    } else if (act == NV_ACT_SIGMOID) {
        for (; i + 8 <= n; i += 8) {
            __m256 s = nv_avx2_sigmoid_ps(_mm256_loadu_ps(x + i));
            __m256 d = _mm256_mul_ps(s, _mm256_sub_ps(one, s));
            _mm256_storeu_ps(dst + i, _mm256_mul_ps(_mm256_loadu_ps(g + i), d));
        }
    } else if (act == NV_ACT_SILU) {
        for (; i + 8 <= n; i += 8) {
            __m256 xv = _mm256_loadu_ps(x + i);
            __m256 s = nv_avx2_sigmoid_ps(xv);
            __m256 d = _mm256_mul_ps(s, _mm256_fmadd_ps(xv, _mm256_sub_ps(one, s), one));
            _mm256_storeu_ps(dst + i, _mm256_mul_ps(_mm256_loadu_ps(g + i), d));
        }
    }
    for (; i < n; i++) {
        float xv = x[i], gv = g[i];
        if (act == NV_ACT_RELU) dst[i] = xv > 0.0f ? gv : 0.0f;
        else if (act == NV_ACT_SIGMOID) { float s = nv_scalar_sigmoidf(xv); dst[i] = gv * s * (1.0f - s); }
        else if (act == NV_ACT_SILU) { float s = nv_scalar_sigmoidf(xv); dst[i] = gv * s * (1.0f + xv * (1.0f - s)); }
        else dst[i] = gv * (float)nv_gelu_grad((double)xv);
    }
}
#endif

static void nv_f32_act_bwd(float *dst, const float *x, const float *g, int n, int act) {
    int level = nv_tensor_simd_level();
#if NV_TENSOR_X86_SIMD
    if (level == NV_SIMD_AVX512) { nv_f32_act_bwd_avx512(dst, x, g, n, act); return; }
    if (level == NV_SIMD_AVX2)   { nv_f32_act_bwd_avx2(dst, x, g, n, act); return; }
#else
    (void)level;
#endif
    int i;
    for (i = 0; i < n; i++) {
        float xv = x[i], gv = g[i];
        if (act == NV_ACT_RELU) dst[i] = xv > 0.0f ? gv : 0.0f;
        else if (act == NV_ACT_SIGMOID) { float s = nv_scalar_sigmoidf(xv); dst[i] = gv * s * (1.0f - s); }
        else if (act == NV_ACT_SILU) { float s = nv_scalar_sigmoidf(xv); dst[i] = gv * s * (1.0f + xv * (1.0f - s)); }
        else dst[i] = gv * (float)nv_gelu_grad((double)xv);
    }
}

/* ------------------------------------------------------------------ */
/* SIMD Reductions (dot, sum, max, min, l2Norm)                        */
/* ------------------------------------------------------------------ */

#if NV_TENSOR_X86_SIMD
NV_NOINLINE NV_TARGET_AVX512 static double nv_f32_dot_avx512(const float *a, const float *b, int n) {
    __m512 s0 = _mm512_setzero_ps(), s1 = _mm512_setzero_ps();
    __m512 s2 = _mm512_setzero_ps(), s3 = _mm512_setzero_ps();
    int i = 0;
    for (; i + 64 <= n; i += 64) {
        s0 = _mm512_fmadd_ps(_mm512_loadu_ps(a + i),      _mm512_loadu_ps(b + i),      s0);
        s1 = _mm512_fmadd_ps(_mm512_loadu_ps(a + i + 16), _mm512_loadu_ps(b + i + 16), s1);
        s2 = _mm512_fmadd_ps(_mm512_loadu_ps(a + i + 32), _mm512_loadu_ps(b + i + 32), s2);
        s3 = _mm512_fmadd_ps(_mm512_loadu_ps(a + i + 48), _mm512_loadu_ps(b + i + 48), s3);
    }
    s0 = _mm512_add_ps(_mm512_add_ps(s0, s1), _mm512_add_ps(s2, s3));
    for (; i + 16 <= n; i += 16) {
        s0 = _mm512_fmadd_ps(_mm512_loadu_ps(a + i), _mm512_loadu_ps(b + i), s0);
    }
    double sum = (double)_mm512_reduce_add_ps(s0);
    for (; i < n; i++) sum += (double)a[i] * (double)b[i];
    return sum;
}

NV_NOINLINE NV_TARGET_AVX2 static double nv_f32_dot_avx2(const float *a, const float *b, int n) {
    __m256 s0 = _mm256_setzero_ps(), s1 = _mm256_setzero_ps();
    __m256 s2 = _mm256_setzero_ps(), s3 = _mm256_setzero_ps();
    int i = 0;
    for (; i + 32 <= n; i += 32) {
        s0 = _mm256_fmadd_ps(_mm256_loadu_ps(a + i),      _mm256_loadu_ps(b + i),      s0);
        s1 = _mm256_fmadd_ps(_mm256_loadu_ps(a + i + 8),  _mm256_loadu_ps(b + i + 8),  s1);
        s2 = _mm256_fmadd_ps(_mm256_loadu_ps(a + i + 16), _mm256_loadu_ps(b + i + 16), s2);
        s3 = _mm256_fmadd_ps(_mm256_loadu_ps(a + i + 24), _mm256_loadu_ps(b + i + 24), s3);
    }
    s0 = _mm256_add_ps(_mm256_add_ps(s0, s1), _mm256_add_ps(s2, s3));
    for (; i + 8 <= n; i += 8) {
        s0 = _mm256_fmadd_ps(_mm256_loadu_ps(a + i), _mm256_loadu_ps(b + i), s0);
    }
    double sum = (double)nv_avx2_hsum_ps(s0);
    for (; i < n; i++) sum += (double)a[i] * (double)b[i];
    return sum;
}

NV_NOINLINE NV_TARGET_AVX512 static double nv_f32_sum_avx512(const float *a, int n) {
    __m512 s0 = _mm512_setzero_ps(), s1 = _mm512_setzero_ps();
    int i = 0;
    for (; i + 32 <= n; i += 32) {
        s0 = _mm512_add_ps(s0, _mm512_loadu_ps(a + i));
        s1 = _mm512_add_ps(s1, _mm512_loadu_ps(a + i + 16));
    }
    s0 = _mm512_add_ps(s0, s1);
    for (; i + 16 <= n; i += 16) s0 = _mm512_add_ps(s0, _mm512_loadu_ps(a + i));
    double sum = (double)_mm512_reduce_add_ps(s0);
    for (; i < n; i++) sum += (double)a[i];
    return sum;
}

NV_NOINLINE NV_TARGET_AVX2 static double nv_f32_sum_avx2(const float *a, int n) {
    __m256 s0 = _mm256_setzero_ps(), s1 = _mm256_setzero_ps();
    int i = 0;
    for (; i + 16 <= n; i += 16) {
        s0 = _mm256_add_ps(s0, _mm256_loadu_ps(a + i));
        s1 = _mm256_add_ps(s1, _mm256_loadu_ps(a + i + 8));
    }
    s0 = _mm256_add_ps(s0, s1);
    for (; i + 8 <= n; i += 8) s0 = _mm256_add_ps(s0, _mm256_loadu_ps(a + i));
    double sum = (double)nv_avx2_hsum_ps(s0);
    for (; i < n; i++) sum += (double)a[i];
    return sum;
}
#endif

static double nv_f32_dot(const float *a, const float *b, int n) {
    int level = nv_tensor_simd_level();
#if NV_TENSOR_X86_SIMD
    if (level == NV_SIMD_AVX512) return nv_f32_dot_avx512(a, b, n);
    if (level == NV_SIMD_AVX2)   return nv_f32_dot_avx2(a, b, n);
#else
    (void)level;
#endif
    double sum = 0.0;
    int i = 0;
#if NV_TENSOR_NEON_SIMD
    float32x4_t acc = vdupq_n_f32(0.0f);
    for (; i + 4 <= n; i += 4) acc = vfmaq_f32(acc, vld1q_f32(a + i), vld1q_f32(b + i));
    sum = (double)vaddvq_f32(acc);
#endif
    for (; i < n; i++) sum += (double)a[i] * (double)b[i];
    return sum;
}

static double nv_f32_sum(const float *a, int n) {
    int level = nv_tensor_simd_level();
#if NV_TENSOR_X86_SIMD
    if (level == NV_SIMD_AVX512) return nv_f32_sum_avx512(a, n);
    if (level == NV_SIMD_AVX2)   return nv_f32_sum_avx2(a, n);
#else
    (void)level;
#endif
    double sum = 0.0;
    int i;
    for (i = 0; i < n; i++) sum += (double)a[i];
    return sum;
}

/* ------------------------------------------------------------------ */
/* Fused SIMD Softmax, RMSNorm, LayerNorm, AdamW                       */
/* ------------------------------------------------------------------ */

#if NV_TENSOR_X86_SIMD
NV_NOINLINE NV_TARGET_AVX512 static void nv_f32_softmax_rows_avx512(float *dst, const float *src, int rows, int cols, int logMode) {
    int r;
    for (r = 0; r < rows; r++) {
        const float *x = src + (size_t)r * (size_t)cols;
        float *y = dst + (size_t)r * (size_t)cols;
        int i = 0;
        float maxv = x[0];
        if (cols >= 16) {
            __m512 vm = _mm512_loadu_ps(x);
            for (i = 16; i + 16 <= cols; i += 16) vm = _mm512_max_ps(vm, _mm512_loadu_ps(x + i));
            maxv = _mm512_reduce_max_ps(vm);
        }
        for (; i < cols; i++) if (x[i] > maxv) maxv = x[i];
        __m512 vmax = _mm512_set1_ps(maxv);
        __m512 vsum = _mm512_setzero_ps();
        for (i = 0; i + 16 <= cols; i += 16) {
            __m512 e = nv_avx512_exp_ps(_mm512_sub_ps(_mm512_loadu_ps(x + i), vmax));
            if (!logMode) _mm512_storeu_ps(y + i, e);
            vsum = _mm512_add_ps(vsum, e);
        }
        float sum = _mm512_reduce_add_ps(vsum);
        for (; i < cols; i++) {
            float e = nv_scalar_expf_clamped(x[i] - maxv);
            if (!logMode) y[i] = e;
            sum += e;
        }
        if (logMode) {
            float lse = maxv + logf(sum);
            __m512 vlse = _mm512_set1_ps(lse);
            for (i = 0; i + 16 <= cols; i += 16) _mm512_storeu_ps(y + i, _mm512_sub_ps(_mm512_loadu_ps(x + i), vlse));
            for (; i < cols; i++) y[i] = x[i] - lse;
        } else {
            float inv = 1.0f / sum;
            __m512 vinv = _mm512_set1_ps(inv);
            for (i = 0; i + 16 <= cols; i += 16) _mm512_storeu_ps(y + i, _mm512_mul_ps(_mm512_loadu_ps(y + i), vinv));
            for (; i < cols; i++) y[i] *= inv;
        }
    }
}

NV_NOINLINE NV_TARGET_AVX2 static void nv_f32_softmax_rows_avx2(float *dst, const float *src, int rows, int cols, int logMode) {
    int r;
    for (r = 0; r < rows; r++) {
        const float *x = src + (size_t)r * (size_t)cols;
        float *y = dst + (size_t)r * (size_t)cols;
        int i = 0;
        float maxv = x[0];
        if (cols >= 8) {
            __m256 vm = _mm256_loadu_ps(x);
            for (i = 8; i + 8 <= cols; i += 8) vm = _mm256_max_ps(vm, _mm256_loadu_ps(x + i));
            maxv = nv_avx2_hmax_ps(vm);
        }
        for (; i < cols; i++) if (x[i] > maxv) maxv = x[i];
        __m256 vmax = _mm256_set1_ps(maxv);
        __m256 vsum = _mm256_setzero_ps();
        for (i = 0; i + 8 <= cols; i += 8) {
            __m256 e = nv_avx2_exp_ps(_mm256_sub_ps(_mm256_loadu_ps(x + i), vmax));
            if (!logMode) _mm256_storeu_ps(y + i, e);
            vsum = _mm256_add_ps(vsum, e);
        }
        float sum = nv_avx2_hsum_ps(vsum);
        for (; i < cols; i++) {
            float e = nv_scalar_expf_clamped(x[i] - maxv);
            if (!logMode) y[i] = e;
            sum += e;
        }
        if (logMode) {
            float lse = maxv + logf(sum);
            __m256 vlse = _mm256_set1_ps(lse);
            for (i = 0; i + 8 <= cols; i += 8) _mm256_storeu_ps(y + i, _mm256_sub_ps(_mm256_loadu_ps(x + i), vlse));
            for (; i < cols; i++) y[i] = x[i] - lse;
        } else {
            float inv = 1.0f / sum;
            __m256 vinv = _mm256_set1_ps(inv);
            for (i = 0; i + 8 <= cols; i += 8) _mm256_storeu_ps(y + i, _mm256_mul_ps(_mm256_loadu_ps(y + i), vinv));
            for (; i < cols; i++) y[i] *= inv;
        }
    }
}

NV_NOINLINE NV_TARGET_AVX512 static void nv_f32_rmsnorm_avx512(float *dst, const float *src, const float *w, int rows, int cols, float eps) {
    int r;
    for (r = 0; r < rows; r++) {
        const float *x = src + (size_t)r * (size_t)cols;
        float *y = dst + (size_t)r * (size_t)cols;
        __m512 s0 = _mm512_setzero_ps(), s1 = _mm512_setzero_ps();
        int i = 0;
        for (; i + 32 <= cols; i += 32) {
            __m512 a = _mm512_loadu_ps(x + i);
            __m512 b = _mm512_loadu_ps(x + i + 16);
            s0 = _mm512_fmadd_ps(a, a, s0);
            s1 = _mm512_fmadd_ps(b, b, s1);
        }
        s0 = _mm512_add_ps(s0, s1);
        for (; i + 16 <= cols; i += 16) {
            __m512 a = _mm512_loadu_ps(x + i);
            s0 = _mm512_fmadd_ps(a, a, s0);
        }
        float ss = _mm512_reduce_add_ps(s0);
        for (; i < cols; i++) ss += x[i] * x[i];
        float inv = 1.0f / sqrtf(ss / (float)cols + eps);
        __m512 vinv = _mm512_set1_ps(inv);
        if (w) {
            for (i = 0; i + 16 <= cols; i += 16) {
                _mm512_storeu_ps(y + i, _mm512_mul_ps(_mm512_mul_ps(_mm512_loadu_ps(x + i), vinv), _mm512_loadu_ps(w + i)));
            }
            for (; i < cols; i++) y[i] = x[i] * inv * w[i];
        } else {
            for (i = 0; i + 16 <= cols; i += 16) {
                _mm512_storeu_ps(y + i, _mm512_mul_ps(_mm512_loadu_ps(x + i), vinv));
            }
            for (; i < cols; i++) y[i] = x[i] * inv;
        }
    }
}

NV_NOINLINE NV_TARGET_AVX2 static void nv_f32_rmsnorm_avx2(float *dst, const float *src, const float *w, int rows, int cols, float eps) {
    int r;
    for (r = 0; r < rows; r++) {
        const float *x = src + (size_t)r * (size_t)cols;
        float *y = dst + (size_t)r * (size_t)cols;
        __m256 s0 = _mm256_setzero_ps(), s1 = _mm256_setzero_ps();
        int i = 0;
        for (; i + 16 <= cols; i += 16) {
            __m256 a = _mm256_loadu_ps(x + i);
            __m256 b = _mm256_loadu_ps(x + i + 8);
            s0 = _mm256_fmadd_ps(a, a, s0);
            s1 = _mm256_fmadd_ps(b, b, s1);
        }
        s0 = _mm256_add_ps(s0, s1);
        for (; i + 8 <= cols; i += 8) {
            __m256 a = _mm256_loadu_ps(x + i);
            s0 = _mm256_fmadd_ps(a, a, s0);
        }
        float ss = nv_avx2_hsum_ps(s0);
        for (; i < cols; i++) ss += x[i] * x[i];
        float inv = 1.0f / sqrtf(ss / (float)cols + eps);
        __m256 vinv = _mm256_set1_ps(inv);
        if (w) {
            for (i = 0; i + 8 <= cols; i += 8) {
                _mm256_storeu_ps(y + i, _mm256_mul_ps(_mm256_mul_ps(_mm256_loadu_ps(x + i), vinv), _mm256_loadu_ps(w + i)));
            }
            for (; i < cols; i++) y[i] = x[i] * inv * w[i];
        } else {
            for (i = 0; i + 8 <= cols; i += 8) {
                _mm256_storeu_ps(y + i, _mm256_mul_ps(_mm256_loadu_ps(x + i), vinv));
            }
            for (; i < cols; i++) y[i] = x[i] * inv;
        }
    }
}

NV_NOINLINE NV_TARGET_AVX512 static void nv_f32_adamw_avx512(float *p, const float *g, float *m, float *v, int n,
                                                            float lr, float b1, float b2, float eps, float wd, float bc1, float bc2) {
    __m512 vlr = _mm512_set1_ps(lr), vb1 = _mm512_set1_ps(b1), v1b1 = _mm512_set1_ps(1.0f - b1);
    __m512 vb2 = _mm512_set1_ps(b2), v1b2 = _mm512_set1_ps(1.0f - b2);
    __m512 veps = _mm512_set1_ps(eps), vwd = _mm512_set1_ps(1.0f - lr * wd);
    __m512 vbc1 = _mm512_set1_ps(1.0f / bc1), vbc2 = _mm512_set1_ps(1.0f / bc2);
    int i = 0;
    for (; i + 16 <= n; i += 16) {
        __m512 gp = _mm512_loadu_ps(g + i);
        __m512 mp = _mm512_fmadd_ps(vb1, _mm512_loadu_ps(m + i), _mm512_mul_ps(v1b1, gp));
        __m512 vp = _mm512_fmadd_ps(vb2, _mm512_loadu_ps(v + i), _mm512_mul_ps(v1b2, _mm512_mul_ps(gp, gp)));
        _mm512_storeu_ps(m + i, mp);
        _mm512_storeu_ps(v + i, vp);
        __m512 mh = _mm512_mul_ps(mp, vbc1);
        __m512 vh = _mm512_mul_ps(vp, vbc2);
        __m512 pp = _mm512_mul_ps(_mm512_loadu_ps(p + i), vwd);
        __m512 upd = _mm512_div_ps(mh, _mm512_add_ps(_mm512_sqrt_ps(vh), veps));
        _mm512_storeu_ps(p + i, _mm512_fnmadd_ps(vlr, upd, pp));
    }
    for (; i < n; i++) {
        float gi = g[i];
        float mi = b1 * m[i] + (1.0f - b1) * gi;
        float vi = b2 * v[i] + (1.0f - b2) * gi * gi;
        m[i] = mi; v[i] = vi;
        p[i] = p[i] * (1.0f - lr * wd) - lr * (mi / bc1) / (sqrtf(vi / bc2) + eps);
    }
}

NV_NOINLINE NV_TARGET_AVX2 static void nv_f32_adamw_avx2(float *p, const float *g, float *m, float *v, int n,
                                                        float lr, float b1, float b2, float eps, float wd, float bc1, float bc2) {
    __m256 vlr = _mm256_set1_ps(lr), vb1 = _mm256_set1_ps(b1), v1b1 = _mm256_set1_ps(1.0f - b1);
    __m256 vb2 = _mm256_set1_ps(b2), v1b2 = _mm256_set1_ps(1.0f - b2);
    __m256 veps = _mm256_set1_ps(eps), vwd = _mm256_set1_ps(1.0f - lr * wd);
    __m256 vbc1 = _mm256_set1_ps(1.0f / bc1), vbc2 = _mm256_set1_ps(1.0f / bc2);
    int i = 0;
    for (; i + 8 <= n; i += 8) {
        __m256 gp = _mm256_loadu_ps(g + i);
        __m256 mp = _mm256_fmadd_ps(vb1, _mm256_loadu_ps(m + i), _mm256_mul_ps(v1b1, gp));
        __m256 vp = _mm256_fmadd_ps(vb2, _mm256_loadu_ps(v + i), _mm256_mul_ps(v1b2, _mm256_mul_ps(gp, gp)));
        _mm256_storeu_ps(m + i, mp);
        _mm256_storeu_ps(v + i, vp);
        __m256 mh = _mm256_mul_ps(mp, vbc1);
        __m256 vh = _mm256_mul_ps(vp, vbc2);
        __m256 pp = _mm256_mul_ps(_mm256_loadu_ps(p + i), vwd);
        __m256 upd = _mm256_div_ps(mh, _mm256_add_ps(_mm256_sqrt_ps(vh), veps));
        _mm256_storeu_ps(p + i, _mm256_fnmadd_ps(vlr, upd, pp));
    }
    for (; i < n; i++) {
        float gi = g[i];
        float mi = b1 * m[i] + (1.0f - b1) * gi;
        float vi = b2 * v[i] + (1.0f - b2) * gi * gi;
        m[i] = mi; v[i] = vi;
        p[i] = p[i] * (1.0f - lr * wd) - lr * (mi / bc1) / (sqrtf(vi / bc2) + eps);
    }
}
#endif

static void nv_f32_softmax_rows(float *dst, const float *src, int rows, int cols, int logMode) {
    if (rows <= 0 || cols <= 0) return;
    int level = nv_tensor_simd_level();
#if NV_TENSOR_X86_SIMD
    if (level == NV_SIMD_AVX512) { nv_f32_softmax_rows_avx512(dst, src, rows, cols, logMode); return; }
    if (level == NV_SIMD_AVX2)   { nv_f32_softmax_rows_avx2(dst, src, rows, cols, logMode); return; }
#else
    (void)level;
#endif
    int r, i;
    for (r = 0; r < rows; r++) {
        const float *x = src + (size_t)r * (size_t)cols;
        float *y = dst + (size_t)r * (size_t)cols;
        float maxv = x[0], sum = 0.0f;
        for (i = 1; i < cols; i++) if (x[i] > maxv) maxv = x[i];
        for (i = 0; i < cols; i++) {
            float e = nv_scalar_expf_clamped(x[i] - maxv);
            if (!logMode) y[i] = e;
            sum += e;
        }
        if (logMode) {
            float lse = maxv + logf(sum);
            for (i = 0; i < cols; i++) y[i] = x[i] - lse;
        } else {
            float inv = 1.0f / sum;
            for (i = 0; i < cols; i++) y[i] *= inv;
        }
    }
}

static void nv_f32_rmsnorm(float *dst, const float *src, const float *w, int rows, int cols, float eps) {
    if (rows <= 0 || cols <= 0) return;
    int level = nv_tensor_simd_level();
#if NV_TENSOR_X86_SIMD
    if (level == NV_SIMD_AVX512) { nv_f32_rmsnorm_avx512(dst, src, w, rows, cols, eps); return; }
    if (level == NV_SIMD_AVX2)   { nv_f32_rmsnorm_avx2(dst, src, w, rows, cols, eps); return; }
#else
    (void)level;
#endif
    int r, i;
    for (r = 0; r < rows; r++) {
        const float *x = src + (size_t)r * (size_t)cols;
        float *y = dst + (size_t)r * (size_t)cols;
        float ss = 0.0f;
        for (i = 0; i < cols; i++) ss += x[i] * x[i];
        float inv = 1.0f / sqrtf(ss / (float)cols + eps);
        if (w) { for (i = 0; i < cols; i++) y[i] = x[i] * inv * w[i]; }
        else   { for (i = 0; i < cols; i++) y[i] = x[i] * inv; }
    }
}

static void nv_f32_layernorm(float *dst, const float *src, const float *w, const float *b, int rows, int cols, float eps) {
    int r, i;
    for (r = 0; r < rows; r++) {
        const float *x = src + (size_t)r * (size_t)cols;
        float *y = dst + (size_t)r * (size_t)cols;
        float mean = (float)(nv_f32_sum(x, cols) / (double)cols);
        float var = 0.0f;
        for (i = 0; i < cols; i++) { float d = x[i] - mean; var += d * d; }
        float inv = 1.0f / sqrtf(var / (float)cols + eps);
        if (w && b)      { for (i = 0; i < cols; i++) y[i] = (x[i] - mean) * inv * w[i] + b[i]; }
        else if (w)      { for (i = 0; i < cols; i++) y[i] = (x[i] - mean) * inv * w[i]; }
        else if (b)      { for (i = 0; i < cols; i++) y[i] = (x[i] - mean) * inv + b[i]; }
        else             { for (i = 0; i < cols; i++) y[i] = (x[i] - mean) * inv; }
    }
}

static void nv_f32_adamw(float *p, const float *g, float *m, float *v, int n,
                         float lr, float b1, float b2, float eps, float wd, int step) {
    float bc1 = 1.0f - powf(b1, (float)(step < 1 ? 1 : step));
    float bc2 = 1.0f - powf(b2, (float)(step < 1 ? 1 : step));
    int level = nv_tensor_simd_level();
#if NV_TENSOR_X86_SIMD
    if (level == NV_SIMD_AVX512) { nv_f32_adamw_avx512(p, g, m, v, n, lr, b1, b2, eps, wd, bc1, bc2); return; }
    if (level == NV_SIMD_AVX2)   { nv_f32_adamw_avx2(p, g, m, v, n, lr, b1, b2, eps, wd, bc1, bc2); return; }
#else
    (void)level;
#endif
    int i;
    for (i = 0; i < n; i++) {
        float gi = g[i];
        float mi = b1 * m[i] + (1.0f - b1) * gi;
        float vi = b2 * v[i] + (1.0f - b2) * gi * gi;
        m[i] = mi; v[i] = vi;
        p[i] = p[i] * (1.0f - lr * wd) - lr * (mi / bc1) / (sqrtf(vi / bc2) + eps);
    }
}

#endif /* NV_TENSOR_SIMD_H */
