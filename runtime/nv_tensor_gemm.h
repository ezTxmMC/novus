/* nv_tensor_gemm.h - GotoBLAS/BLIS-style cache-blocked packed SIMD GEMM & GEMV
 * (AVX-512 8x32 f32 / 8x16 f64, AVX2 6x16 f32 / 6x8 f64, NEON 4x8, scalar 4x4)
 * with zero-copy transB packing and optional multi-threading.
 * Part of the Novus runtime; included by nv_tensor.h. */
#ifndef NV_TENSOR_GEMM_H
#define NV_TENSOR_GEMM_H

static int nv_tensor_num_threads = 1;

static NV_TLS void *nv_gemm_scratch_raw = 0;
static NV_TLS size_t nv_gemm_scratch_cap = 0;

static void *nv_gemm_scratch(size_t bytes) {
    size_t need = bytes + 64u;
    if (NV_UNLIKELY(need > nv_gemm_scratch_cap)) {
        void *next = realloc(nv_gemm_scratch_raw, need);
        if (!next) { nv_error("out of memory in tensor gemm"); }
        nv_gemm_scratch_raw = next;
        nv_gemm_scratch_cap = need;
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

/* Single-threaded blocked BLIS GEMM on row range [m0, m1) of A */
static void nv_gemm_f32_rows(const float *A, const float *B, float *C,
                             int m0, int m1, int N, int K, int transB) {
    int level = nv_tensor_simd_level();
    int MR = 4, NR = 4, MC = 64, KC = 256, NC = 256;
#if NV_TENSOR_X86_SIMD
    if (level == NV_SIMD_AVX512) { MR = 8; NR = 32; MC = 96; KC = 256; NC = 512; }
    else if (level == NV_SIMD_AVX2) { MR = 6; NR = 16; MC = 96; KC = 256; NC = 256; }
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
    for (jc = 0; jc < N; jc += NC) {
        int nc = (jc + NC <= N) ? NC : (N - jc);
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
#else
                        nv_gemm_uk_scalar_4x4(kc, Ap, Bp, Cp, ldc, mr, nr, firstK);
#endif
                    }
                }
            }
        }
    }
}

typedef struct NvGemmJob {
    const float *A;
    const float *B;
    float *C;
    int m0, m1, N, K, transB;
} NvGemmJob;

#ifdef _WIN32
static DWORD WINAPI nv_gemm_worker_win(LPVOID arg) {
    NvGemmJob *j = (NvGemmJob *)arg;
    nv_gemm_f32_rows(j->A, j->B, j->C, j->m0, j->m1, j->N, j->K, j->transB);
    return 0;
}
#else
static void *nv_gemm_worker_posix(void *arg) {
    NvGemmJob *j = (NvGemmJob *)arg;
    nv_gemm_f32_rows(j->A, j->B, j->C, j->m0, j->m1, j->N, j->K, j->transB);
    return 0;
}
#endif

static void nv_gemm_f32(const float *A, const float *B, float *C, int M, int N, int K, int transB) {
    if (M <= 0 || N <= 0 || K <= 0) {
        if (M > 0 && N > 0) memset(C, 0, (size_t)M * (size_t)N * sizeof(float));
        return;
    }
    int nt = nv_tensor_num_threads;
    long long ops = (long long)M * (long long)N * (long long)K;
    if (nt <= 1 || M < 32 || ops < 4000000LL) {
        nv_gemm_f32_rows(A, B, C, 0, M, N, K, transB);
        return;
    }
    if (nt > 64) nt = 64;
    if (nt > M / 8) nt = M / 8;
    if (nt <= 1) {
        nv_gemm_f32_rows(A, B, C, 0, M, N, K, transB);
        return;
    }
    NvGemmJob jobs[64];
    int t, step = (M + nt - 1) / nt;
    step = (step + 7) & ~7;
    int launched = 0;
#ifdef _WIN32
    HANDLE handles[64];
#else
    pthread_t tids[64];
#endif
    for (t = 0; t < nt; t++) {
        int m0 = t * step;
        int m1 = m0 + step;
        if (m0 >= M) break;
        if (m1 > M) m1 = M;
        jobs[launched].A = A; jobs[launched].B = B; jobs[launched].C = C;
        jobs[launched].m0 = m0; jobs[launched].m1 = m1;
        jobs[launched].N = N; jobs[launched].K = K; jobs[launched].transB = transB;
        if (launched > 0) {
#ifdef _WIN32
            handles[launched] = CreateThread(0, 0, nv_gemm_worker_win, &jobs[launched], 0, 0);
#else
            pthread_create(&tids[launched], 0, nv_gemm_worker_posix, &jobs[launched]);
#endif
        }
        launched++;
    }
    if (launched > 0) {
        nv_gemm_f32_rows(A, B, C, jobs[0].m0, jobs[0].m1, N, K, transB);
    }
    for (t = 1; t < launched; t++) {
#ifdef _WIN32
        WaitForSingleObject(handles[t], INFINITE);
        CloseHandle(handles[t]);
#else
        pthread_join(tids[t], 0);
#endif
    }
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

static void nv_gemm_f64(const double *A, const double *B, double *C, int M, int N, int K, int transB) {
    if (M <= 0 || N <= 0 || K <= 0) return;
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
    for (jc = 0; jc < N; jc += NC) {
        int nc = (jc + NC <= N) ? NC : (N - jc);
        for (pc = 0; pc < K; pc += KC) {
            int kc = (pc + KC <= K) ? KC : (K - pc);
            int firstK = (pc == 0);
            const double *Bptr = transB ? (B + (size_t)jc * (size_t)ldb + (size_t)pc)
                                        : (B + (size_t)pc * (size_t)ldb + (size_t)jc);
            nv_pack_b_f64(packB, Bptr, ldb, kc, nc, NR, transB);
            for (ic = 0; ic < M; ic += MC) {
                int mc = (ic + MC <= M) ? MC : (M - ic);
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

/* SIMD 4-row unrolled GEMV: y[M] = A[M, K] @ x[K] */
static void nv_gemv_f32(const float *A, const float *x, float *y, int M, int K) {
    int r;
    for (r = 0; r < M; r++) {
        y[r] = (float)nv_f32_dot(A + (size_t)r * (size_t)K, x, K);
    }
}

#endif /* NV_TENSOR_GEMM_H */
