/* nv_tensor_gemm.h - GotoBLAS/BLIS-style cache-blocked packed SIMD GEMM & GEMV
 * (AVX-512 8x32 f32 / 8x16 f64, AVX2 6x16 f32 / 6x8 f64, NEON 4x8, scalar 4x4)
 * with zero-copy transB packing and optional multi-threading.
 * Part of the Novus runtime; included by nv_tensor.h. */
#ifndef NV_TENSOR_GEMM_H
#define NV_TENSOR_GEMM_H

static int nv_tensor_num_threads = 1;

static NV_TLS void *nv_gemm_scratch_raw = 0;
static NV_TLS size_t nv_gemm_scratch_cap = 0;

static void nv_gemm_tls_cleanup(void) {
    free(nv_gemm_scratch_raw);
    nv_gemm_scratch_raw = 0;
    nv_gemm_scratch_cap = 0;
}

static void *nv_gemm_scratch(size_t bytes) {
    size_t need = bytes + 64u;
    static int nv_gemm_cleanup_reg = 0;
    if (NV_UNLIKELY(need > nv_gemm_scratch_cap)) {
        void *next = realloc(nv_gemm_scratch_raw, need);
        if (!next) { nv_error("out of memory in tensor gemm"); }
        nv_gemm_scratch_raw = next;
        nv_gemm_scratch_cap = need;
        if (!NV_ATOMIC_LOAD(&nv_gemm_cleanup_reg)) {
            nv_gc_register_tls_cleanup(nv_gemm_tls_cleanup);
            NV_ATOMIC_STORE(&nv_gemm_cleanup_reg, 1);
        }
    }
    return (void *)(((uintptr_t)nv_gemm_scratch_raw + 63u) & ~(uintptr_t)63u);
}

/* ------------------------------------------------------------------ */
/* Panel packers: pack A (MR strips) and B (NR panels, normal/transB)  */
/* ------------------------------------------------------------------ */

static void nv_pack_a_f32(float *dst, const float *A, int lda, int mc, int kc, int mr) {
    int i, k, r;
    for (i = 0; i < mc; i += mr) {
        int rows = (i + mr <= mc) ? mr : (mc - i);
        if (rows == mr) {
            for (k = 0; k < kc; k++) {
                for (r = 0; r < mr; r++) {
                    *dst++ = A[(size_t)(i + r) * (size_t)lda + (size_t)k];
                }
            }
        } else {
            for (k = 0; k < kc; k++) {
                for (r = 0; r < rows; r++) *dst++ = A[(size_t)(i + r) * (size_t)lda + (size_t)k];
                for (; r < mr; r++) *dst++ = 0.0f;
            }
        }
    }
}

static void nv_pack_b_f32(float *dst, const float *B, int ldb, int kc, int nc, int nr, int transB) {
    int j, k, c;
    for (j = 0; j < nc; j += nr) {
        int cols = (j + nr <= nc) ? nr : (nc - j);
        if (!transB) {
            if (cols == nr) {
                for (k = 0; k < kc; k++) {
                    memcpy(dst, B + (size_t)k * (size_t)ldb + (size_t)j, (size_t)nr * sizeof(float));
                    dst += nr;
                }
            } else {
                for (k = 0; k < kc; k++) {
                    memcpy(dst, B + (size_t)k * (size_t)ldb + (size_t)j, (size_t)cols * sizeof(float));
                    memset(dst + cols, 0, (size_t)(nr - cols) * sizeof(float));
                    dst += nr;
                }
            }
        } else {
            for (k = 0; k < kc; k++) {
                for (c = 0; c < cols; c++) *dst++ = B[(size_t)(j + c) * (size_t)ldb + (size_t)k];
                for (; c < nr; c++) *dst++ = 0.0f;
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/* f32 Micro-Kernels: AVX-512 (8x32), AVX2 (6x16), Scalar (4x4)        */
/* ------------------------------------------------------------------ */

#if NV_TENSOR_X86_SIMD
NV_NOINLINE NV_TARGET_AVX512 static void nv_gemm_uk_avx512_8x32(
    int kc, const float *A, const float *B, float *C, int ldc, int mr, int nr, int firstK) {
    __m512 c00, c01, c10, c11, c20, c21, c30, c31;
    __m512 c40, c41, c50, c51, c60, c61, c70, c71;
    float tmp[8 * 32];
    int useTmp = (mr < 8 || nr < 32);
    float *out = useTmp ? tmp : C;
    int ld = useTmp ? 32 : ldc;
    if (firstK) {
        c00 = _mm512_setzero_ps(); c01 = _mm512_setzero_ps();
        c10 = _mm512_setzero_ps(); c11 = _mm512_setzero_ps();
        c20 = _mm512_setzero_ps(); c21 = _mm512_setzero_ps();
        c30 = _mm512_setzero_ps(); c31 = _mm512_setzero_ps();
        c40 = _mm512_setzero_ps(); c41 = _mm512_setzero_ps();
        c50 = _mm512_setzero_ps(); c51 = _mm512_setzero_ps();
        c60 = _mm512_setzero_ps(); c61 = _mm512_setzero_ps();
        c70 = _mm512_setzero_ps(); c71 = _mm512_setzero_ps();
    } else if (!useTmp) {
        c00 = _mm512_loadu_ps(C + 0 * ldc);      c01 = _mm512_loadu_ps(C + 0 * ldc + 16);
        c10 = _mm512_loadu_ps(C + 1 * ldc);      c11 = _mm512_loadu_ps(C + 1 * ldc + 16);
        c20 = _mm512_loadu_ps(C + 2 * ldc);      c21 = _mm512_loadu_ps(C + 2 * ldc + 16);
        c30 = _mm512_loadu_ps(C + 3 * ldc);      c31 = _mm512_loadu_ps(C + 3 * ldc + 16);
        c40 = _mm512_loadu_ps(C + 4 * ldc);      c41 = _mm512_loadu_ps(C + 4 * ldc + 16);
        c50 = _mm512_loadu_ps(C + 5 * ldc);      c51 = _mm512_loadu_ps(C + 5 * ldc + 16);
        c60 = _mm512_loadu_ps(C + 6 * ldc);      c61 = _mm512_loadu_ps(C + 6 * ldc + 16);
        c70 = _mm512_loadu_ps(C + 7 * ldc);      c71 = _mm512_loadu_ps(C + 7 * ldc + 16);
    } else {
        int r;
        memset(tmp, 0, sizeof(tmp));
        for (r = 0; r < mr; r++) memcpy(tmp + r * 32, C + (size_t)r * (size_t)ldc, (size_t)nr * sizeof(float));
        c00 = _mm512_loadu_ps(tmp + 0 * 32); c01 = _mm512_loadu_ps(tmp + 0 * 32 + 16);
        c10 = _mm512_loadu_ps(tmp + 1 * 32); c11 = _mm512_loadu_ps(tmp + 1 * 32 + 16);
        c20 = _mm512_loadu_ps(tmp + 2 * 32); c21 = _mm512_loadu_ps(tmp + 2 * 32 + 16);
        c30 = _mm512_loadu_ps(tmp + 3 * 32); c31 = _mm512_loadu_ps(tmp + 3 * 32 + 16);
        c40 = _mm512_loadu_ps(tmp + 4 * 32); c41 = _mm512_loadu_ps(tmp + 4 * 32 + 16);
        c50 = _mm512_loadu_ps(tmp + 5 * 32); c51 = _mm512_loadu_ps(tmp + 5 * 32 + 16);
        c60 = _mm512_loadu_ps(tmp + 6 * 32); c61 = _mm512_loadu_ps(tmp + 6 * 32 + 16);
        c70 = _mm512_loadu_ps(tmp + 7 * 32); c71 = _mm512_loadu_ps(tmp + 7 * 32 + 16);
    }
    int k;
    for (k = 0; k < kc; k++, A += 8, B += 32) {
        __m512 b0 = _mm512_load_ps(B);
        __m512 b1 = _mm512_load_ps(B + 16);
        __m512 a;
        a = _mm512_set1_ps(A[0]); c00 = _mm512_fmadd_ps(a, b0, c00); c01 = _mm512_fmadd_ps(a, b1, c01);
        a = _mm512_set1_ps(A[1]); c10 = _mm512_fmadd_ps(a, b0, c10); c11 = _mm512_fmadd_ps(a, b1, c11);
        a = _mm512_set1_ps(A[2]); c20 = _mm512_fmadd_ps(a, b0, c20); c21 = _mm512_fmadd_ps(a, b1, c21);
        a = _mm512_set1_ps(A[3]); c30 = _mm512_fmadd_ps(a, b0, c30); c31 = _mm512_fmadd_ps(a, b1, c31);
        a = _mm512_set1_ps(A[4]); c40 = _mm512_fmadd_ps(a, b0, c40); c41 = _mm512_fmadd_ps(a, b1, c41);
        a = _mm512_set1_ps(A[5]); c50 = _mm512_fmadd_ps(a, b0, c50); c51 = _mm512_fmadd_ps(a, b1, c51);
        a = _mm512_set1_ps(A[6]); c60 = _mm512_fmadd_ps(a, b0, c60); c61 = _mm512_fmadd_ps(a, b1, c61);
        a = _mm512_set1_ps(A[7]); c70 = _mm512_fmadd_ps(a, b0, c70); c71 = _mm512_fmadd_ps(a, b1, c71);
    }
    _mm512_storeu_ps(out + 0 * ld, c00); _mm512_storeu_ps(out + 0 * ld + 16, c01);
    _mm512_storeu_ps(out + 1 * ld, c10); _mm512_storeu_ps(out + 1 * ld + 16, c11);
    _mm512_storeu_ps(out + 2 * ld, c20); _mm512_storeu_ps(out + 2 * ld + 16, c21);
    _mm512_storeu_ps(out + 3 * ld, c30); _mm512_storeu_ps(out + 3 * ld + 16, c31);
    _mm512_storeu_ps(out + 4 * ld, c40); _mm512_storeu_ps(out + 4 * ld + 16, c41);
    _mm512_storeu_ps(out + 5 * ld, c50); _mm512_storeu_ps(out + 5 * ld + 16, c51);
    _mm512_storeu_ps(out + 6 * ld, c60); _mm512_storeu_ps(out + 6 * ld + 16, c61);
    _mm512_storeu_ps(out + 7 * ld, c70); _mm512_storeu_ps(out + 7 * ld + 16, c71);
    if (useTmp) {
        int r;
        for (r = 0; r < mr; r++) memcpy(C + (size_t)r * (size_t)ldc, tmp + r * 32, (size_t)nr * sizeof(float));
    }
}

NV_NOINLINE NV_TARGET_AVX2 static void nv_gemm_uk_avx2_6x16(
    int kc, const float *A, const float *B, float *C, int ldc, int mr, int nr, int firstK) {
    __m256 c00, c01, c10, c11, c20, c21, c30, c31, c40, c41, c50, c51;
    float tmp[6 * 16];
    int useTmp = (mr < 6 || nr < 16);
    float *out = useTmp ? tmp : C;
    int ld = useTmp ? 16 : ldc;
    if (firstK) {
        c00 = _mm256_setzero_ps(); c01 = _mm256_setzero_ps();
        c10 = _mm256_setzero_ps(); c11 = _mm256_setzero_ps();
        c20 = _mm256_setzero_ps(); c21 = _mm256_setzero_ps();
        c30 = _mm256_setzero_ps(); c31 = _mm256_setzero_ps();
        c40 = _mm256_setzero_ps(); c41 = _mm256_setzero_ps();
        c50 = _mm256_setzero_ps(); c51 = _mm256_setzero_ps();
    } else if (!useTmp) {
        c00 = _mm256_loadu_ps(C + 0 * ldc); c01 = _mm256_loadu_ps(C + 0 * ldc + 8);
        c10 = _mm256_loadu_ps(C + 1 * ldc); c11 = _mm256_loadu_ps(C + 1 * ldc + 8);
        c20 = _mm256_loadu_ps(C + 2 * ldc); c21 = _mm256_loadu_ps(C + 2 * ldc + 8);
        c30 = _mm256_loadu_ps(C + 3 * ldc); c31 = _mm256_loadu_ps(C + 3 * ldc + 8);
        c40 = _mm256_loadu_ps(C + 4 * ldc); c41 = _mm256_loadu_ps(C + 4 * ldc + 8);
        c50 = _mm256_loadu_ps(C + 5 * ldc); c51 = _mm256_loadu_ps(C + 5 * ldc + 8);
    } else {
        int r;
        memset(tmp, 0, sizeof(tmp));
        for (r = 0; r < mr; r++) memcpy(tmp + r * 16, C + (size_t)r * (size_t)ldc, (size_t)nr * sizeof(float));
        c00 = _mm256_loadu_ps(tmp + 0 * 16); c01 = _mm256_loadu_ps(tmp + 0 * 16 + 8);
        c10 = _mm256_loadu_ps(tmp + 1 * 16); c11 = _mm256_loadu_ps(tmp + 1 * 16 + 8);
        c20 = _mm256_loadu_ps(tmp + 2 * 16); c21 = _mm256_loadu_ps(tmp + 2 * 16 + 8);
        c30 = _mm256_loadu_ps(tmp + 3 * 16); c31 = _mm256_loadu_ps(tmp + 3 * 16 + 8);
        c40 = _mm256_loadu_ps(tmp + 4 * 16); c41 = _mm256_loadu_ps(tmp + 4 * 16 + 8);
        c50 = _mm256_loadu_ps(tmp + 5 * 16); c51 = _mm256_loadu_ps(tmp + 5 * 16 + 8);
    }
    int k;
    for (k = 0; k < kc; k++, A += 6, B += 16) {
        __m256 b0 = _mm256_load_ps(B);
        __m256 b1 = _mm256_load_ps(B + 8);
        __m256 a;
        a = _mm256_broadcast_ss(A + 0); c00 = _mm256_fmadd_ps(a, b0, c00); c01 = _mm256_fmadd_ps(a, b1, c01);
        a = _mm256_broadcast_ss(A + 1); c10 = _mm256_fmadd_ps(a, b0, c10); c11 = _mm256_fmadd_ps(a, b1, c11);
        a = _mm256_broadcast_ss(A + 2); c20 = _mm256_fmadd_ps(a, b0, c20); c21 = _mm256_fmadd_ps(a, b1, c21);
        a = _mm256_broadcast_ss(A + 3); c30 = _mm256_fmadd_ps(a, b0, c30); c31 = _mm256_fmadd_ps(a, b1, c31);
        a = _mm256_broadcast_ss(A + 4); c40 = _mm256_fmadd_ps(a, b0, c40); c41 = _mm256_fmadd_ps(a, b1, c41);
        a = _mm256_broadcast_ss(A + 5); c50 = _mm256_fmadd_ps(a, b0, c50); c51 = _mm256_fmadd_ps(a, b1, c51);
    }
    _mm256_storeu_ps(out + 0 * ld, c00); _mm256_storeu_ps(out + 0 * ld + 8, c01);
    _mm256_storeu_ps(out + 1 * ld, c10); _mm256_storeu_ps(out + 1 * ld + 8, c11);
    _mm256_storeu_ps(out + 2 * ld, c20); _mm256_storeu_ps(out + 2 * ld + 8, c21);
    _mm256_storeu_ps(out + 3 * ld, c30); _mm256_storeu_ps(out + 3 * ld + 8, c31);
    _mm256_storeu_ps(out + 4 * ld, c40); _mm256_storeu_ps(out + 4 * ld + 8, c41);
    _mm256_storeu_ps(out + 5 * ld, c50); _mm256_storeu_ps(out + 5 * ld + 8, c51);
    if (useTmp) {
        int r;
        for (r = 0; r < mr; r++) memcpy(C + (size_t)r * (size_t)ldc, tmp + r * 16, (size_t)nr * sizeof(float));
    }
}
#endif

#if NV_TENSOR_NEON_SIMD
static void nv_gemm_uk_neon_8x8(
    int kc, const float *A, const float *B, float *C, int ldc, int mr, int nr, int firstK) {
    float32x4_t c00, c01, c10, c11, c20, c21, c30, c31;
    float32x4_t c40, c41, c50, c51, c60, c61, c70, c71;
    float tmp[8 * 8];
    int useTmp = (mr < 8 || nr < 8);
    float *out = useTmp ? tmp : C;
    int ld = useTmp ? 8 : ldc;
    if (firstK) {
        float32x4_t z = vdupq_n_f32(0.0f);
        c00 = z; c01 = z; c10 = z; c11 = z; c20 = z; c21 = z; c30 = z; c31 = z;
        c40 = z; c41 = z; c50 = z; c51 = z; c60 = z; c61 = z; c70 = z; c71 = z;
    } else if (!useTmp) {
        c00 = vld1q_f32(C + 0 * ldc); c01 = vld1q_f32(C + 0 * ldc + 4);
        c10 = vld1q_f32(C + 1 * ldc); c11 = vld1q_f32(C + 1 * ldc + 4);
        c20 = vld1q_f32(C + 2 * ldc); c21 = vld1q_f32(C + 2 * ldc + 4);
        c30 = vld1q_f32(C + 3 * ldc); c31 = vld1q_f32(C + 3 * ldc + 4);
        c40 = vld1q_f32(C + 4 * ldc); c41 = vld1q_f32(C + 4 * ldc + 4);
        c50 = vld1q_f32(C + 5 * ldc); c51 = vld1q_f32(C + 5 * ldc + 4);
        c60 = vld1q_f32(C + 6 * ldc); c61 = vld1q_f32(C + 6 * ldc + 4);
        c70 = vld1q_f32(C + 7 * ldc); c71 = vld1q_f32(C + 7 * ldc + 4);
    } else {
        int r;
        memset(tmp, 0, sizeof(tmp));
        for (r = 0; r < mr; r++) memcpy(tmp + r * 8, C + (size_t)r * (size_t)ldc, (size_t)nr * sizeof(float));
        c00 = vld1q_f32(tmp + 0 * 8); c01 = vld1q_f32(tmp + 0 * 8 + 4);
        c10 = vld1q_f32(tmp + 1 * 8); c11 = vld1q_f32(tmp + 1 * 8 + 4);
        c20 = vld1q_f32(tmp + 2 * 8); c21 = vld1q_f32(tmp + 2 * 8 + 4);
        c30 = vld1q_f32(tmp + 3 * 8); c31 = vld1q_f32(tmp + 3 * 8 + 4);
        c40 = vld1q_f32(tmp + 4 * 8); c41 = vld1q_f32(tmp + 4 * 8 + 4);
        c50 = vld1q_f32(tmp + 5 * 8); c51 = vld1q_f32(tmp + 5 * 8 + 4);
        c60 = vld1q_f32(tmp + 6 * 8); c61 = vld1q_f32(tmp + 6 * 8 + 4);
        c70 = vld1q_f32(tmp + 7 * 8); c71 = vld1q_f32(tmp + 7 * 8 + 4);
    }
    int k;
    for (k = 0; k < kc; k++, A += 8, B += 8) {
        float32x4_t b0 = vld1q_f32(B), b1 = vld1q_f32(B + 4);
        float32x4_t a0 = vld1q_f32(A), a1 = vld1q_f32(A + 4);
        c00 = vfmaq_laneq_f32(c00, b0, a0, 0); c01 = vfmaq_laneq_f32(c01, b1, a0, 0);
        c10 = vfmaq_laneq_f32(c10, b0, a0, 1); c11 = vfmaq_laneq_f32(c11, b1, a0, 1);
        c20 = vfmaq_laneq_f32(c20, b0, a0, 2); c21 = vfmaq_laneq_f32(c21, b1, a0, 2);
        c30 = vfmaq_laneq_f32(c30, b0, a0, 3); c31 = vfmaq_laneq_f32(c31, b1, a0, 3);
        c40 = vfmaq_laneq_f32(c40, b0, a1, 0); c41 = vfmaq_laneq_f32(c41, b1, a1, 0);
        c50 = vfmaq_laneq_f32(c50, b0, a1, 1); c51 = vfmaq_laneq_f32(c51, b1, a1, 1);
        c60 = vfmaq_laneq_f32(c60, b0, a1, 2); c61 = vfmaq_laneq_f32(c61, b1, a1, 2);
        c70 = vfmaq_laneq_f32(c70, b0, a1, 3); c71 = vfmaq_laneq_f32(c71, b1, a1, 3);
    }
    vst1q_f32(out + 0 * ld, c00); vst1q_f32(out + 0 * ld + 4, c01);
    vst1q_f32(out + 1 * ld, c10); vst1q_f32(out + 1 * ld + 4, c11);
    vst1q_f32(out + 2 * ld, c20); vst1q_f32(out + 2 * ld + 4, c21);
    vst1q_f32(out + 3 * ld, c30); vst1q_f32(out + 3 * ld + 4, c31);
    vst1q_f32(out + 4 * ld, c40); vst1q_f32(out + 4 * ld + 4, c41);
    vst1q_f32(out + 5 * ld, c50); vst1q_f32(out + 5 * ld + 4, c51);
    vst1q_f32(out + 6 * ld, c60); vst1q_f32(out + 6 * ld + 4, c61);
    vst1q_f32(out + 7 * ld, c70); vst1q_f32(out + 7 * ld + 4, c71);
    if (useTmp) {
        int r;
        for (r = 0; r < mr; r++) memcpy(C + (size_t)r * (size_t)ldc, tmp + r * 8, (size_t)nr * sizeof(float));
    }
}
#endif

static void nv_gemm_uk_scalar_4x4(
    int kc, const float *A, const float *B, float *C, int ldc, int mr, int nr, int firstK) {
    float acc[4][4];
    int r, c, k;
    for (r = 0; r < mr; r++) {
        for (c = 0; c < nr; c++) acc[r][c] = firstK ? 0.0f : C[(size_t)r * (size_t)ldc + (size_t)c];
    }
    for (k = 0; k < kc; k++, A += 4, B += 4) {
        for (r = 0; r < mr; r++) {
            float av = A[r];
            for (c = 0; c < nr; c++) acc[r][c] += av * B[c];
        }
    }
    for (r = 0; r < mr; r++) {
        for (c = 0; c < nr; c++) C[(size_t)r * (size_t)ldc + (size_t)c] = acc[r][c];
    }
}

/* Single-threaded blocked BLIS GEMM on row range [m0, m1) and col range [n0, n1) */
static void nv_gemm_f32_tile(const float *A, const float *B, float *C,
                             int m0, int m1, int n0, int n1, int N, int K, int transB) {
    int level = nv_tensor_simd_level();
    int MR = 4, NR = 4, MC = 64, KC = 256, NC = 256;
#if NV_TENSOR_X86_SIMD
    if (level == NV_SIMD_AVX512) { MR = 8; NR = 32; MC = 96; KC = 256; NC = 512; }
    else if (level == NV_SIMD_AVX2) { MR = 6; NR = 16; MC = 96; KC = 256; NC = 256; }
#elif NV_TENSOR_NEON_SIMD
    MR = 8; NR = 8; MC = 64; KC = 256; NC = 256;
#endif
    int lda = K;
    int ldb = transB ? K : N;
    int ldc = N;
    size_t packABytes = (size_t)(MC + MR) * (size_t)KC * sizeof(float);
    size_t packBBytes = (size_t)KC * (size_t)(NC + NR) * sizeof(float);
    char *buf = (char *)nv_gemm_scratch(packABytes + 64u + packBBytes);
    float *packA = (float *)buf;
    float *packB = (float *)(((uintptr_t)(buf + packABytes) + 63u) & ~(uintptr_t)63u);

    int jc, pc, ic, jr, ir;
    for (jc = n0; jc < n1; jc += NC) {
        int nc = (jc + NC <= n1) ? NC : (n1 - jc);
        for (pc = 0; pc < K; pc += KC) {
            int kc = (pc + KC <= K) ? KC : (K - pc);
            int firstK = (pc == 0);
            const float *Bptr = transB ? (B + (size_t)jc * (size_t)ldb + (size_t)pc)
                                       : (B + (size_t)pc * (size_t)ldb + (size_t)jc);
            nv_pack_b_f32(packB, Bptr, ldb, kc, nc, NR, transB);
            for (ic = m0; ic < m1; ic += MC) {
                int mc = (ic + MC <= m1) ? MC : (m1 - ic);
                nv_pack_a_f32(packA, A + (size_t)ic * (size_t)lda + (size_t)pc, lda, mc, kc, MR);
                for (jr = 0; jr < nc; jr += NR) {
                    int nr = (jr + NR <= nc) ? NR : (nc - jr);
                    const float *Bp = packB + (size_t)(jr / NR) * (size_t)kc * (size_t)NR;
                    for (ir = 0; ir < mc; ir += MR) {
                        int mr = (ir + MR <= mc) ? MR : (mc - ir);
                        const float *Ap = packA + (size_t)(ir / MR) * (size_t)kc * (size_t)MR;
                        float *Cp = C + (size_t)(ic + ir) * (size_t)ldc + (size_t)(jc + jr);
#if NV_TENSOR_X86_SIMD
                        if (level == NV_SIMD_AVX512) {
                            nv_gemm_uk_avx512_8x32(kc, Ap, Bp, Cp, ldc, mr, nr, firstK);
                        } else if (level == NV_SIMD_AVX2) {
                            nv_gemm_uk_avx2_6x16(kc, Ap, Bp, Cp, ldc, mr, nr, firstK);
                        } else {
                            nv_gemm_uk_scalar_4x4(kc, Ap, Bp, Cp, ldc, mr, nr, firstK);
                        }
#elif NV_TENSOR_NEON_SIMD
                        nv_gemm_uk_neon_8x8(kc, Ap, Bp, Cp, ldc, mr, nr, firstK);
#else
                        nv_gemm_uk_scalar_4x4(kc, Ap, Bp, Cp, ldc, mr, nr, firstK);
#endif
                    }
                }
            }
        }
    }
}

/* Persistent lazy worker pool for tensor GEMM/GEMV — zero per-call thread
 * spawn cost and zero TLS scratch leak across repeated matrix multiplies. */
#define NV_GEMM_MAX_THREADS 64

typedef struct NvGemmJob {
    const void *A;
    const void *B;
    void *C;
    int m0, m1, n0, n1, N, K, transB;
} NvGemmJob;

typedef void (*NvGemmTaskFn)(const NvGemmJob *job);

NV_STATIC_MUTEX(nv_gemm_dispatch_lock);
static NvMutexRaw nv_gemm_pool_mu;
static NvCondRaw nv_gemm_pool_cv_work;
static NvCondRaw nv_gemm_pool_cv_done;
static int nv_gemm_pool_inited = 0;
static int nv_gemm_pool_workers = 0;
static unsigned long long nv_gemm_pool_gen = 0;
static int nv_gemm_pool_active = 0;
static int nv_gemm_pool_remaining = 0;
static NvGemmTaskFn nv_gemm_pool_fn = 0;
static NvGemmJob nv_gemm_pool_jobs[NV_GEMM_MAX_THREADS];

static void nv_gemm_pool_worker_loop(int wid) {
    unsigned long long seenGen = 0;
    NV_MUTEX_LOCK(&nv_gemm_pool_mu);
    for (;;) {
        while (seenGen == nv_gemm_pool_gen) {
            NV_COND_WAIT(&nv_gemm_pool_cv_work, &nv_gemm_pool_mu);
        }
        seenGen = nv_gemm_pool_gen;
        if (wid < nv_gemm_pool_active) {
            NvGemmTaskFn fn = nv_gemm_pool_fn;
            NvGemmJob job = nv_gemm_pool_jobs[wid + 1];
            NV_MUTEX_UNLOCK(&nv_gemm_pool_mu);
            fn(&job);
            NV_MUTEX_LOCK(&nv_gemm_pool_mu);
            if (--nv_gemm_pool_remaining == 0) {
                NV_COND_SIGNAL(&nv_gemm_pool_cv_done);
            }
        }
    }
}

#ifdef _WIN32
static DWORD WINAPI nv_gemm_pool_entry_win(LPVOID arg) {
    nv_gemm_pool_worker_loop((int)(intptr_t)arg);
    return 0;
}
#else
static void *nv_gemm_pool_entry_posix(void *arg) {
    nv_gemm_pool_worker_loop((int)(intptr_t)arg);
    return 0;
}
#endif

/* Must be called with nv_gemm_dispatch_lock held. */
static void nv_gemm_pool_ensure(int wantWorkers) {
    int i;
    if (!nv_gemm_pool_inited) {
        NV_MUTEX_INIT(&nv_gemm_pool_mu);
        NV_COND_INIT(&nv_gemm_pool_cv_work);
        NV_COND_INIT(&nv_gemm_pool_cv_done);
        nv_gemm_pool_inited = 1;
    }
    if (wantWorkers > NV_GEMM_MAX_THREADS - 1) {
        wantWorkers = NV_GEMM_MAX_THREADS - 1;
    }
    for (i = nv_gemm_pool_workers; i < wantWorkers; i++) {
#ifdef _WIN32
        HANDLE h = CreateThread(0, 0, nv_gemm_pool_entry_win, (LPVOID)(intptr_t)i, 0, 0);
        if (!h) { break; }
        CloseHandle(h);
#else
        pthread_t tid;
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
        if (pthread_create(&tid, &attr, nv_gemm_pool_entry_posix, (void *)(intptr_t)i) != 0) {
            pthread_attr_destroy(&attr);
            break;
        }
        pthread_attr_destroy(&attr);
#endif
        nv_gemm_pool_workers++;
    }
}

static void nv_gemm_pool_run(NvGemmTaskFn fn, const NvGemmJob *jobs, int launched) {
    int i, active;
    if (launched <= 0) { return; }
    if (launched == 1) {
        fn(&jobs[0]);
        return;
    }
    NV_STATIC_LOCK(nv_gemm_dispatch_lock);
    nv_gemm_pool_ensure(launched - 1);
    active = launched - 1;
    if (active > nv_gemm_pool_workers) {
        active = nv_gemm_pool_workers;
    }
    if (active > 0) {
        NV_MUTEX_LOCK(&nv_gemm_pool_mu);
        nv_gemm_pool_fn = fn;
        for (i = 1; i <= active; i++) {
            nv_gemm_pool_jobs[i] = jobs[i];
        }
        nv_gemm_pool_active = active;
        nv_gemm_pool_remaining = active;
        nv_gemm_pool_gen++;
        NV_COND_BROADCAST(&nv_gemm_pool_cv_work);
        NV_MUTEX_UNLOCK(&nv_gemm_pool_mu);
    }
    fn(&jobs[0]);
    for (i = active + 1; i < launched; i++) {
        fn(&jobs[i]);
    }
    if (active > 0) {
        NV_MUTEX_LOCK(&nv_gemm_pool_mu);
        while (nv_gemm_pool_remaining > 0) {
            NV_COND_WAIT(&nv_gemm_pool_cv_done, &nv_gemm_pool_mu);
        }
        NV_MUTEX_UNLOCK(&nv_gemm_pool_mu);
    }
    NV_STATIC_UNLOCK(nv_gemm_dispatch_lock);
}

static void nv_gemm_f32_job_run(const NvGemmJob *j) {
    nv_gemm_f32_tile((const float *)j->A, (const float *)j->B, (float *)j->C,
                     j->m0, j->m1, j->n0, j->n1, j->N, j->K, j->transB);
}

static void nv_gemm_f32(const float *A, const float *B, float *C, int M, int N, int K, int transB) {
    if (M <= 0 || N <= 0 || K <= 0) {
        if (M > 0 && N > 0) memset(C, 0, (size_t)M * (size_t)N * sizeof(float));
        return;
    }
    int nt = nv_tensor_num_threads;
    long long ops = (long long)M * (long long)N * (long long)K;
    if (nt <= 1 || ops < 1000000LL) {
        nv_gemm_f32_tile(A, B, C, 0, M, 0, N, N, K, transB);
        return;
    }
    if (nt > NV_GEMM_MAX_THREADS) nt = NV_GEMM_MAX_THREADS;
    NvGemmJob jobs[NV_GEMM_MAX_THREADS];
    int launched = 0;
    int t;
    if (M >= nt * 8 || M >= N) {
        int eff = nt > M / 8 ? M / 8 : nt;
        if (eff <= 1) {
            nv_gemm_f32_tile(A, B, C, 0, M, 0, N, N, K, transB);
            return;
        }
        int step = (M + eff - 1) / eff;
        step = (step + 7) & ~7;
        for (t = 0; t < eff; t++) {
            int m0 = t * step;
            int m1 = m0 + step;
            if (m0 >= M) break;
            if (m1 > M) m1 = M;
            jobs[launched].A = A; jobs[launched].B = B; jobs[launched].C = C;
            jobs[launched].m0 = m0; jobs[launched].m1 = m1;
            jobs[launched].n0 = 0; jobs[launched].n1 = N;
            jobs[launched].N = N; jobs[launched].K = K; jobs[launched].transB = transB;
            launched++;
        }
    } else {
        /* Small-M (e.g. LLM decode batch=1..16): parallelize across N columns */
        int eff = nt > N / 32 ? N / 32 : nt;
        if (eff <= 1) {
            nv_gemm_f32_tile(A, B, C, 0, M, 0, N, N, K, transB);
            return;
        }
        int step = (N + eff - 1) / eff;
        step = (step + 31) & ~31;
        for (t = 0; t < eff; t++) {
            int n0 = t * step;
            int n1 = n0 + step;
            if (n0 >= N) break;
            if (n1 > N) n1 = N;
            jobs[launched].A = A; jobs[launched].B = B; jobs[launched].C = C;
            jobs[launched].m0 = 0; jobs[launched].m1 = M;
            jobs[launched].n0 = n0; jobs[launched].n1 = n1;
            jobs[launched].N = N; jobs[launched].K = K; jobs[launched].transB = transB;
            launched++;
        }
    }
    nv_gemm_pool_run(nv_gemm_f32_job_run, jobs, launched);
}

/* ------------------------------------------------------------------ */
/* f64 Packed Blocked GEMM: AVX-512 (8x16), AVX2 (6x8), Scalar (4x4)   */
/* ------------------------------------------------------------------ */

static void nv_pack_a_f64(double *dst, const double *A, int lda, int mc, int kc, int mr) {
    int i, k, r;
    for (i = 0; i < mc; i += mr) {
        int rows = (i + mr <= mc) ? mr : (mc - i);
        for (k = 0; k < kc; k++) {
            for (r = 0; r < rows; r++) *dst++ = A[(size_t)(i + r) * (size_t)lda + (size_t)k];
            for (; r < mr; r++) *dst++ = 0.0;
        }
    }
}

static void nv_pack_b_f64(double *dst, const double *B, int ldb, int kc, int nc, int nr, int transB) {
    int j, k, c;
    for (j = 0; j < nc; j += nr) {
        int cols = (j + nr <= nc) ? nr : (nc - j);
        for (k = 0; k < kc; k++) {
            if (!transB) {
                memcpy(dst, B + (size_t)k * (size_t)ldb + (size_t)j, (size_t)cols * sizeof(double));
                if (cols < nr) memset(dst + cols, 0, (size_t)(nr - cols) * sizeof(double));
                dst += nr;
            } else {
                for (c = 0; c < cols; c++) *dst++ = B[(size_t)(j + c) * (size_t)ldb + (size_t)k];
                for (; c < nr; c++) *dst++ = 0.0;
            }
        }
    }
}

#if NV_TENSOR_X86_SIMD
NV_NOINLINE NV_TARGET_AVX512 static void nv_gemm_uk_f64_avx512(
    int kc, const double *A, const double *B, double *C, int ldc, int mr, int nr, int firstK) {
    __m512d c00, c01, c10, c11, c20, c21, c30, c31;
    __m512d c40, c41, c50, c51, c60, c61, c70, c71;
    double tmp[8 * 16];
    int useTmp = (mr < 8 || nr < 16);
    double *out = useTmp ? tmp : C;
    int ld = useTmp ? 16 : ldc;
    if (firstK) {
        c00 = _mm512_setzero_pd(); c01 = _mm512_setzero_pd(); c10 = _mm512_setzero_pd(); c11 = _mm512_setzero_pd();
        c20 = _mm512_setzero_pd(); c21 = _mm512_setzero_pd(); c30 = _mm512_setzero_pd(); c31 = _mm512_setzero_pd();
        c40 = _mm512_setzero_pd(); c41 = _mm512_setzero_pd(); c50 = _mm512_setzero_pd(); c51 = _mm512_setzero_pd();
        c60 = _mm512_setzero_pd(); c61 = _mm512_setzero_pd(); c70 = _mm512_setzero_pd(); c71 = _mm512_setzero_pd();
    } else if (!useTmp) {
        c00 = _mm512_loadu_pd(C + 0 * ldc); c01 = _mm512_loadu_pd(C + 0 * ldc + 8);
        c10 = _mm512_loadu_pd(C + 1 * ldc); c11 = _mm512_loadu_pd(C + 1 * ldc + 8);
        c20 = _mm512_loadu_pd(C + 2 * ldc); c21 = _mm512_loadu_pd(C + 2 * ldc + 8);
        c30 = _mm512_loadu_pd(C + 3 * ldc); c31 = _mm512_loadu_pd(C + 3 * ldc + 8);
        c40 = _mm512_loadu_pd(C + 4 * ldc); c41 = _mm512_loadu_pd(C + 4 * ldc + 8);
        c50 = _mm512_loadu_pd(C + 5 * ldc); c51 = _mm512_loadu_pd(C + 5 * ldc + 8);
        c60 = _mm512_loadu_pd(C + 6 * ldc); c61 = _mm512_loadu_pd(C + 6 * ldc + 8);
        c70 = _mm512_loadu_pd(C + 7 * ldc); c71 = _mm512_loadu_pd(C + 7 * ldc + 8);
    } else {
        int r;
        memset(tmp, 0, sizeof(tmp));
        for (r = 0; r < mr; r++) memcpy(tmp + r * 16, C + (size_t)r * (size_t)ldc, (size_t)nr * sizeof(double));
        c00 = _mm512_loadu_pd(tmp + 0 * 16); c01 = _mm512_loadu_pd(tmp + 0 * 16 + 8);
        c10 = _mm512_loadu_pd(tmp + 1 * 16); c11 = _mm512_loadu_pd(tmp + 1 * 16 + 8);
        c20 = _mm512_loadu_pd(tmp + 2 * 16); c21 = _mm512_loadu_pd(tmp + 2 * 16 + 8);
        c30 = _mm512_loadu_pd(tmp + 3 * 16); c31 = _mm512_loadu_pd(tmp + 3 * 16 + 8);
        c40 = _mm512_loadu_pd(tmp + 4 * 16); c41 = _mm512_loadu_pd(tmp + 4 * 16 + 8);
        c50 = _mm512_loadu_pd(tmp + 5 * 16); c51 = _mm512_loadu_pd(tmp + 5 * 16 + 8);
        c60 = _mm512_loadu_pd(tmp + 6 * 16); c61 = _mm512_loadu_pd(tmp + 6 * 16 + 8);
        c70 = _mm512_loadu_pd(tmp + 7 * 16); c71 = _mm512_loadu_pd(tmp + 7 * 16 + 8);
    }
    int k;
    for (k = 0; k < kc; k++, A += 8, B += 16) {
        __m512d b0 = _mm512_load_pd(B), b1 = _mm512_load_pd(B + 8), a;
        a = _mm512_set1_pd(A[0]); c00 = _mm512_fmadd_pd(a, b0, c00); c01 = _mm512_fmadd_pd(a, b1, c01);
        a = _mm512_set1_pd(A[1]); c10 = _mm512_fmadd_pd(a, b0, c10); c11 = _mm512_fmadd_pd(a, b1, c11);
        a = _mm512_set1_pd(A[2]); c20 = _mm512_fmadd_pd(a, b0, c20); c21 = _mm512_fmadd_pd(a, b1, c21);
        a = _mm512_set1_pd(A[3]); c30 = _mm512_fmadd_pd(a, b0, c30); c31 = _mm512_fmadd_pd(a, b1, c31);
        a = _mm512_set1_pd(A[4]); c40 = _mm512_fmadd_pd(a, b0, c40); c41 = _mm512_fmadd_pd(a, b1, c41);
        a = _mm512_set1_pd(A[5]); c50 = _mm512_fmadd_pd(a, b0, c50); c51 = _mm512_fmadd_pd(a, b1, c51);
        a = _mm512_set1_pd(A[6]); c60 = _mm512_fmadd_pd(a, b0, c60); c61 = _mm512_fmadd_pd(a, b1, c61);
        a = _mm512_set1_pd(A[7]); c70 = _mm512_fmadd_pd(a, b0, c70); c71 = _mm512_fmadd_pd(a, b1, c71);
    }
    _mm512_storeu_pd(out + 0 * ld, c00); _mm512_storeu_pd(out + 0 * ld + 8, c01);
    _mm512_storeu_pd(out + 1 * ld, c10); _mm512_storeu_pd(out + 1 * ld + 8, c11);
    _mm512_storeu_pd(out + 2 * ld, c20); _mm512_storeu_pd(out + 2 * ld + 8, c21);
    _mm512_storeu_pd(out + 3 * ld, c30); _mm512_storeu_pd(out + 3 * ld + 8, c31);
    _mm512_storeu_pd(out + 4 * ld, c40); _mm512_storeu_pd(out + 4 * ld + 8, c41);
    _mm512_storeu_pd(out + 5 * ld, c50); _mm512_storeu_pd(out + 5 * ld + 8, c51);
    _mm512_storeu_pd(out + 6 * ld, c60); _mm512_storeu_pd(out + 6 * ld + 8, c61);
    _mm512_storeu_pd(out + 7 * ld, c70); _mm512_storeu_pd(out + 7 * ld + 8, c71);
    if (useTmp) {
        int r;
        for (r = 0; r < mr; r++) memcpy(C + (size_t)r * (size_t)ldc, tmp + r * 16, (size_t)nr * sizeof(double));
    }
}

NV_NOINLINE NV_TARGET_AVX2 static void nv_gemm_uk_f64_avx2(
    int kc, const double *A, const double *B, double *C, int ldc, int mr, int nr, int firstK) {
    __m256d c00, c01, c10, c11, c20, c21, c30, c31, c40, c41, c50, c51;
    double tmp[6 * 8];
    int useTmp = (mr < 6 || nr < 8);
    double *out = useTmp ? tmp : C;
    int ld = useTmp ? 8 : ldc;
    if (firstK) {
        c00 = _mm256_setzero_pd(); c01 = _mm256_setzero_pd(); c10 = _mm256_setzero_pd(); c11 = _mm256_setzero_pd();
        c20 = _mm256_setzero_pd(); c21 = _mm256_setzero_pd(); c30 = _mm256_setzero_pd(); c31 = _mm256_setzero_pd();
        c40 = _mm256_setzero_pd(); c41 = _mm256_setzero_pd(); c50 = _mm256_setzero_pd(); c51 = _mm256_setzero_pd();
    } else if (!useTmp) {
        c00 = _mm256_loadu_pd(C + 0 * ldc); c01 = _mm256_loadu_pd(C + 0 * ldc + 4);
        c10 = _mm256_loadu_pd(C + 1 * ldc); c11 = _mm256_loadu_pd(C + 1 * ldc + 4);
        c20 = _mm256_loadu_pd(C + 2 * ldc); c21 = _mm256_loadu_pd(C + 2 * ldc + 4);
        c30 = _mm256_loadu_pd(C + 3 * ldc); c31 = _mm256_loadu_pd(C + 3 * ldc + 4);
        c40 = _mm256_loadu_pd(C + 4 * ldc); c41 = _mm256_loadu_pd(C + 4 * ldc + 4);
        c50 = _mm256_loadu_pd(C + 5 * ldc); c51 = _mm256_loadu_pd(C + 5 * ldc + 4);
    } else {
        int r;
        memset(tmp, 0, sizeof(tmp));
        for (r = 0; r < mr; r++) memcpy(tmp + r * 8, C + (size_t)r * (size_t)ldc, (size_t)nr * sizeof(double));
        c00 = _mm256_loadu_pd(tmp + 0 * 8); c01 = _mm256_loadu_pd(tmp + 0 * 8 + 4);
        c10 = _mm256_loadu_pd(tmp + 1 * 8); c11 = _mm256_loadu_pd(tmp + 1 * 8 + 4);
        c20 = _mm256_loadu_pd(tmp + 2 * 8); c21 = _mm256_loadu_pd(tmp + 2 * 8 + 4);
        c30 = _mm256_loadu_pd(tmp + 3 * 8); c31 = _mm256_loadu_pd(tmp + 3 * 8 + 4);
        c40 = _mm256_loadu_pd(tmp + 4 * 8); c41 = _mm256_loadu_pd(tmp + 4 * 8 + 4);
        c50 = _mm256_loadu_pd(tmp + 5 * 8); c51 = _mm256_loadu_pd(tmp + 5 * 8 + 4);
    }
    int k;
    for (k = 0; k < kc; k++, A += 6, B += 8) {
        __m256d b0 = _mm256_load_pd(B), b1 = _mm256_load_pd(B + 4), a;
        a = _mm256_broadcast_sd(A + 0); c00 = _mm256_fmadd_pd(a, b0, c00); c01 = _mm256_fmadd_pd(a, b1, c01);
        a = _mm256_broadcast_sd(A + 1); c10 = _mm256_fmadd_pd(a, b0, c10); c11 = _mm256_fmadd_pd(a, b1, c11);
        a = _mm256_broadcast_sd(A + 2); c20 = _mm256_fmadd_pd(a, b0, c20); c21 = _mm256_fmadd_pd(a, b1, c21);
        a = _mm256_broadcast_sd(A + 3); c30 = _mm256_fmadd_pd(a, b0, c30); c31 = _mm256_fmadd_pd(a, b1, c31);
        a = _mm256_broadcast_sd(A + 4); c40 = _mm256_fmadd_pd(a, b0, c40); c41 = _mm256_fmadd_pd(a, b1, c41);
        a = _mm256_broadcast_sd(A + 5); c50 = _mm256_fmadd_pd(a, b0, c50); c51 = _mm256_fmadd_pd(a, b1, c51);
    }
    _mm256_storeu_pd(out + 0 * ld, c00); _mm256_storeu_pd(out + 0 * ld + 4, c01);
    _mm256_storeu_pd(out + 1 * ld, c10); _mm256_storeu_pd(out + 1 * ld + 4, c11);
    _mm256_storeu_pd(out + 2 * ld, c20); _mm256_storeu_pd(out + 2 * ld + 4, c21);
    _mm256_storeu_pd(out + 3 * ld, c30); _mm256_storeu_pd(out + 3 * ld + 4, c31);
    _mm256_storeu_pd(out + 4 * ld, c40); _mm256_storeu_pd(out + 4 * ld + 4, c41);
    _mm256_storeu_pd(out + 5 * ld, c50); _mm256_storeu_pd(out + 5 * ld + 4, c51);
    if (useTmp) {
        int r;
        for (r = 0; r < mr; r++) memcpy(C + (size_t)r * (size_t)ldc, tmp + r * 8, (size_t)nr * sizeof(double));
    }
}
#endif

#if NV_TENSOR_NEON_SIMD
static void nv_gemm_uk_f64_neon_4x4(
    int kc, const double *A, const double *B, double *C, int ldc, int mr, int nr, int firstK) {
    float64x2_t c00, c01, c10, c11, c20, c21, c30, c31;
    double tmp[4 * 4];
    int useTmp = (mr < 4 || nr < 4);
    double *out = useTmp ? tmp : C;
    int ld = useTmp ? 4 : ldc;
    if (firstK) {
        float64x2_t z = vdupq_n_f64(0.0);
        c00 = z; c01 = z; c10 = z; c11 = z; c20 = z; c21 = z; c30 = z; c31 = z;
    } else if (!useTmp) {
        c00 = vld1q_f64(C + 0 * ldc); c01 = vld1q_f64(C + 0 * ldc + 2);
        c10 = vld1q_f64(C + 1 * ldc); c11 = vld1q_f64(C + 1 * ldc + 2);
        c20 = vld1q_f64(C + 2 * ldc); c21 = vld1q_f64(C + 2 * ldc + 2);
        c30 = vld1q_f64(C + 3 * ldc); c31 = vld1q_f64(C + 3 * ldc + 2);
    } else {
        int r;
        memset(tmp, 0, sizeof(tmp));
        for (r = 0; r < mr; r++) memcpy(tmp + r * 4, C + (size_t)r * (size_t)ldc, (size_t)nr * sizeof(double));
        c00 = vld1q_f64(tmp + 0 * 4); c01 = vld1q_f64(tmp + 0 * 4 + 2);
        c10 = vld1q_f64(tmp + 1 * 4); c11 = vld1q_f64(tmp + 1 * 4 + 2);
        c20 = vld1q_f64(tmp + 2 * 4); c21 = vld1q_f64(tmp + 2 * 4 + 2);
        c30 = vld1q_f64(tmp + 3 * 4); c31 = vld1q_f64(tmp + 3 * 4 + 2);
    }
    int k;
    for (k = 0; k < kc; k++, A += 4, B += 4) {
        float64x2_t b0 = vld1q_f64(B), b1 = vld1q_f64(B + 2);
        float64x2_t a0 = vld1q_f64(A), a1 = vld1q_f64(A + 2);
        c00 = vfmaq_laneq_f64(c00, b0, a0, 0); c01 = vfmaq_laneq_f64(c01, b1, a0, 0);
        c10 = vfmaq_laneq_f64(c10, b0, a0, 1); c11 = vfmaq_laneq_f64(c11, b1, a0, 1);
        c20 = vfmaq_laneq_f64(c20, b0, a1, 0); c21 = vfmaq_laneq_f64(c21, b1, a1, 0);
        c30 = vfmaq_laneq_f64(c30, b0, a1, 1); c31 = vfmaq_laneq_f64(c31, b1, a1, 1);
    }
    vst1q_f64(out + 0 * ld, c00); vst1q_f64(out + 0 * ld + 2, c01);
    vst1q_f64(out + 1 * ld, c10); vst1q_f64(out + 1 * ld + 2, c11);
    vst1q_f64(out + 2 * ld, c20); vst1q_f64(out + 2 * ld + 2, c21);
    vst1q_f64(out + 3 * ld, c30); vst1q_f64(out + 3 * ld + 2, c31);
    if (useTmp) {
        int r;
        for (r = 0; r < mr; r++) memcpy(C + (size_t)r * (size_t)ldc, tmp + r * 4, (size_t)nr * sizeof(double));
    }
}
#endif

static void nv_gemm_f64_tile(const double *A, const double *B, double *C,
                             int m0, int m1, int n0, int n1, int N, int K, int transB) {
    int level = nv_tensor_simd_level();
    int MR = 4, NR = 4, MC = 64, KC = 192, NC = 256;
#if NV_TENSOR_X86_SIMD
    if (level == NV_SIMD_AVX512) { MR = 8; NR = 16; MC = 96; KC = 192; NC = 256; }
    else if (level == NV_SIMD_AVX2) { MR = 6; NR = 8; MC = 96; KC = 192; NC = 192; }
#endif
    int lda = K, ldb = transB ? K : N, ldc = N;
    size_t packABytes = (size_t)(MC + MR) * (size_t)KC * sizeof(double);
    size_t packBBytes = (size_t)KC * (size_t)(NC + NR) * sizeof(double);
    char *buf = (char *)nv_gemm_scratch(packABytes + 64u + packBBytes);
    double *packA = (double *)buf;
    double *packB = (double *)(((uintptr_t)(buf + packABytes) + 63u) & ~(uintptr_t)63u);

    int jc, pc, ic, jr, ir;
    for (jc = n0; jc < n1; jc += NC) {
        int nc = (jc + NC <= n1) ? NC : (n1 - jc);
        for (pc = 0; pc < K; pc += KC) {
            int kc = (pc + KC <= K) ? KC : (K - pc);
            int firstK = (pc == 0);
            const double *Bptr = transB ? (B + (size_t)jc * (size_t)ldb + (size_t)pc)
                                        : (B + (size_t)pc * (size_t)ldb + (size_t)jc);
            nv_pack_b_f64(packB, Bptr, ldb, kc, nc, NR, transB);
            for (ic = m0; ic < m1; ic += MC) {
                int mc = (ic + MC <= m1) ? MC : (m1 - ic);
                nv_pack_a_f64(packA, A + (size_t)ic * (size_t)lda + (size_t)pc, lda, mc, kc, MR);
                for (jr = 0; jr < nc; jr += NR) {
                    int nr = (jr + NR <= nc) ? NR : (nc - jr);
                    const double *Bp = packB + (size_t)(jr / NR) * (size_t)kc * (size_t)NR;
                    for (ir = 0; ir < mc; ir += MR) {
                        int mr = (ir + MR <= mc) ? MR : (mc - ir);
                        const double *Ap = packA + (size_t)(ir / MR) * (size_t)kc * (size_t)MR;
                        double *Cp = C + (size_t)(ic + ir) * (size_t)ldc + (size_t)(jc + jr);
#if NV_TENSOR_X86_SIMD
                        if (level == NV_SIMD_AVX512) { nv_gemm_uk_f64_avx512(kc, Ap, Bp, Cp, ldc, mr, nr, firstK); continue; }
                        if (level == NV_SIMD_AVX2)   { nv_gemm_uk_f64_avx2(kc, Ap, Bp, Cp, ldc, mr, nr, firstK); continue; }
#elif NV_TENSOR_NEON_SIMD
                        nv_gemm_uk_f64_neon_4x4(kc, Ap, Bp, Cp, ldc, mr, nr, firstK);
                        continue;
#endif
                        {
                            double acc[4][4];
                            int r, c, k;
                            for (r = 0; r < mr; r++) for (c = 0; c < nr; c++) acc[r][c] = firstK ? 0.0 : Cp[(size_t)r * (size_t)ldc + (size_t)c];
                            for (k = 0; k < kc; k++, Ap += 4, Bp += 4) for (r = 0; r < mr; r++) for (c = 0; c < nr; c++) acc[r][c] += Ap[r] * Bp[c];
                            for (r = 0; r < mr; r++) for (c = 0; c < nr; c++) Cp[(size_t)r * (size_t)ldc + (size_t)c] = acc[r][c];
                        }
                    }
                }
            }
        }
    }
}

static void nv_gemm_f64_job_run(const NvGemmJob *j) {
    nv_gemm_f64_tile((const double *)j->A, (const double *)j->B, (double *)j->C,
                     j->m0, j->m1, j->n0, j->n1, j->N, j->K, j->transB);
}

static void nv_gemm_f64(const double *A, const double *B, double *C, int M, int N, int K, int transB) {
    if (M <= 0 || N <= 0 || K <= 0) {
        if (M > 0 && N > 0) memset(C, 0, (size_t)M * (size_t)N * sizeof(double));
        return;
    }
    int nt = nv_tensor_num_threads;
    long long ops = (long long)M * (long long)N * (long long)K;
    if (nt <= 1 || ops < 500000LL) {
        nv_gemm_f64_tile(A, B, C, 0, M, 0, N, N, K, transB);
        return;
    }
    if (nt > NV_GEMM_MAX_THREADS) nt = NV_GEMM_MAX_THREADS;
    NvGemmJob jobs[NV_GEMM_MAX_THREADS];
    int launched = 0, t;
    if (M >= nt * 8 || M >= N) {
        int eff = nt > M / 8 ? M / 8 : nt;
        if (eff <= 1) { nv_gemm_f64_tile(A, B, C, 0, M, 0, N, N, K, transB); return; }
        int step = ((M + eff - 1) / eff + 7) & ~7;
        for (t = 0; t < eff; t++) {
            int m0 = t * step, m1 = m0 + step;
            if (m0 >= M) break;
            if (m1 > M) m1 = M;
            jobs[launched].A = A; jobs[launched].B = B; jobs[launched].C = C;
            jobs[launched].m0 = m0; jobs[launched].m1 = m1;
            jobs[launched].n0 = 0; jobs[launched].n1 = N;
            jobs[launched].N = N; jobs[launched].K = K; jobs[launched].transB = transB;
            launched++;
        }
    } else {
        int eff = nt > N / 16 ? N / 16 : nt;
        if (eff <= 1) { nv_gemm_f64_tile(A, B, C, 0, M, 0, N, N, K, transB); return; }
        int step = ((N + eff - 1) / eff + 15) & ~15;
        for (t = 0; t < eff; t++) {
            int n0 = t * step, n1 = n0 + step;
            if (n0 >= N) break;
            if (n1 > N) n1 = N;
            jobs[launched].A = A; jobs[launched].B = B; jobs[launched].C = C;
            jobs[launched].m0 = 0; jobs[launched].m1 = M;
            jobs[launched].n0 = n0; jobs[launched].n1 = n1;
            jobs[launched].N = N; jobs[launched].K = K; jobs[launched].transB = transB;
            launched++;
        }
    }
    nv_gemm_pool_run(nv_gemm_f64_job_run, jobs, launched);
}

/* SIMD 4-row unrolled & multi-threaded GEMV: y[M] = A[M, K] @ x[K] */
#if NV_TENSOR_X86_SIMD
NV_NOINLINE NV_TARGET_AVX512 static void nv_gemv_f32_rows_avx512(
    const float *A, const float *x, float *y, int m0, int m1, int K) {
    int r = m0;
    for (; r + 4 <= m1; r += 4) {
        const float *a0 = A + (size_t)(r + 0) * (size_t)K;
        const float *a1 = A + (size_t)(r + 1) * (size_t)K;
        const float *a2 = A + (size_t)(r + 2) * (size_t)K;
        const float *a3 = A + (size_t)(r + 3) * (size_t)K;
        __m512 s0 = _mm512_setzero_ps(), s1 = _mm512_setzero_ps();
        __m512 s2 = _mm512_setzero_ps(), s3 = _mm512_setzero_ps();
        int k = 0;
        for (; k + 16 <= K; k += 16) {
            __m512 xv = _mm512_loadu_ps(x + k);
            s0 = _mm512_fmadd_ps(_mm512_loadu_ps(a0 + k), xv, s0);
            s1 = _mm512_fmadd_ps(_mm512_loadu_ps(a1 + k), xv, s1);
            s2 = _mm512_fmadd_ps(_mm512_loadu_ps(a2 + k), xv, s2);
            s3 = _mm512_fmadd_ps(_mm512_loadu_ps(a3 + k), xv, s3);
        }
        float r0 = _mm512_reduce_add_ps(s0), r1 = _mm512_reduce_add_ps(s1);
        float r2 = _mm512_reduce_add_ps(s2), r3 = _mm512_reduce_add_ps(s3);
        for (; k < K; k++) {
            float xv = x[k];
            r0 += a0[k] * xv; r1 += a1[k] * xv; r2 += a2[k] * xv; r3 += a3[k] * xv;
        }
        y[r + 0] = r0; y[r + 1] = r1; y[r + 2] = r2; y[r + 3] = r3;
    }
    for (; r < m1; r++) y[r] = (float)nv_f32_dot_avx512(A + (size_t)r * (size_t)K, x, K);
}

NV_NOINLINE NV_TARGET_AVX2 static void nv_gemv_f32_rows_avx2(
    const float *A, const float *x, float *y, int m0, int m1, int K) {
    int r = m0;
    for (; r + 4 <= m1; r += 4) {
        const float *a0 = A + (size_t)(r + 0) * (size_t)K;
        const float *a1 = A + (size_t)(r + 1) * (size_t)K;
        const float *a2 = A + (size_t)(r + 2) * (size_t)K;
        const float *a3 = A + (size_t)(r + 3) * (size_t)K;
        __m256 s0 = _mm256_setzero_ps(), s1 = _mm256_setzero_ps();
        __m256 s2 = _mm256_setzero_ps(), s3 = _mm256_setzero_ps();
        int k = 0;
        for (; k + 8 <= K; k += 8) {
            __m256 xv = _mm256_loadu_ps(x + k);
            s0 = _mm256_fmadd_ps(_mm256_loadu_ps(a0 + k), xv, s0);
            s1 = _mm256_fmadd_ps(_mm256_loadu_ps(a1 + k), xv, s1);
            s2 = _mm256_fmadd_ps(_mm256_loadu_ps(a2 + k), xv, s2);
            s3 = _mm256_fmadd_ps(_mm256_loadu_ps(a3 + k), xv, s3);
        }
        float r0 = nv_avx2_hsum_ps(s0), r1 = nv_avx2_hsum_ps(s1);
        float r2 = nv_avx2_hsum_ps(s2), r3 = nv_avx2_hsum_ps(s3);
        for (; k < K; k++) {
            float xv = x[k];
            r0 += a0[k] * xv; r1 += a1[k] * xv; r2 += a2[k] * xv; r3 += a3[k] * xv;
        }
        y[r + 0] = r0; y[r + 1] = r1; y[r + 2] = r2; y[r + 3] = r3;
    }
    for (; r < m1; r++) y[r] = (float)nv_f32_dot_avx2(A + (size_t)r * (size_t)K, x, K);
}
#endif

static void nv_gemv_f32_rows(const float *A, const float *x, float *y, int m0, int m1, int K) {
    int level = nv_tensor_simd_level();
#if NV_TENSOR_X86_SIMD
    if (level == NV_SIMD_AVX512) { nv_gemv_f32_rows_avx512(A, x, y, m0, m1, K); return; }
    if (level == NV_SIMD_AVX2)   { nv_gemv_f32_rows_avx2(A, x, y, m0, m1, K); return; }
#else
    (void)level;
#endif
    int r = m0;
#if NV_TENSOR_NEON_SIMD
    for (; r + 4 <= m1; r += 4) {
        const float *a0 = A + (size_t)(r + 0) * (size_t)K;
        const float *a1 = A + (size_t)(r + 1) * (size_t)K;
        const float *a2 = A + (size_t)(r + 2) * (size_t)K;
        const float *a3 = A + (size_t)(r + 3) * (size_t)K;
        float32x4_t s0 = vdupq_n_f32(0.0f), s1 = vdupq_n_f32(0.0f);
        float32x4_t s2 = vdupq_n_f32(0.0f), s3 = vdupq_n_f32(0.0f);
        int k = 0;
        for (; k + 4 <= K; k += 4) {
            float32x4_t xv = vld1q_f32(x + k);
            s0 = vfmaq_f32(s0, vld1q_f32(a0 + k), xv);
            s1 = vfmaq_f32(s1, vld1q_f32(a1 + k), xv);
            s2 = vfmaq_f32(s2, vld1q_f32(a2 + k), xv);
            s3 = vfmaq_f32(s3, vld1q_f32(a3 + k), xv);
        }
        float r0 = vaddvq_f32(s0), r1 = vaddvq_f32(s1), r2 = vaddvq_f32(s2), r3 = vaddvq_f32(s3);
        for (; k < K; k++) {
            float xv = x[k];
            r0 += a0[k] * xv; r1 += a1[k] * xv; r2 += a2[k] * xv; r3 += a3[k] * xv;
        }
        y[r + 0] = r0; y[r + 1] = r1; y[r + 2] = r2; y[r + 3] = r3;
    }
#endif
    for (; r < m1; r++) {
        y[r] = (float)nv_f32_dot(A + (size_t)r * (size_t)K, x, K);
    }
}

static void nv_gemv_f32_job_run(const NvGemmJob *j) {
    nv_gemv_f32_rows((const float *)j->A, (const float *)j->B, (float *)j->C, j->m0, j->m1, j->K);
}

static void nv_gemv_f32(const float *A, const float *x, float *y, int M, int K) {
    if (M <= 0 || K <= 0) {
        if (M > 0) memset(y, 0, (size_t)M * sizeof(float));
        return;
    }
    int nt = nv_tensor_num_threads;
    long long ops = (long long)M * (long long)K;
    if (nt <= 1 || M < 32 || ops < 131072LL) {
        nv_gemv_f32_rows(A, x, y, 0, M, K);
        return;
    }
    if (nt > NV_GEMM_MAX_THREADS) nt = NV_GEMM_MAX_THREADS;
    int eff = nt > M / 16 ? M / 16 : nt;
    if (eff <= 1) {
        nv_gemv_f32_rows(A, x, y, 0, M, K);
        return;
    }
    NvGemmJob jobs[NV_GEMM_MAX_THREADS];
    int step = ((M + eff - 1) / eff + 3) & ~3;
    int launched = 0, t;
    for (t = 0; t < eff; t++) {
        int m0 = t * step, m1 = m0 + step;
        if (m0 >= M) break;
        if (m1 > M) m1 = M;
        jobs[launched].A = A; jobs[launched].B = x; jobs[launched].C = y;
        jobs[launched].m0 = m0; jobs[launched].m1 = m1;
        jobs[launched].n0 = 0; jobs[launched].n1 = 0;
        jobs[launched].N = 1; jobs[launched].K = K; jobs[launched].transB = 0;
        launched++;
    }
    nv_gemm_pool_run(nv_gemv_f32_job_run, jobs, launched);
}

#endif /* NV_TENSOR_GEMM_H */
