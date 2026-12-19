/* nv_std.h - std natives: math, time, random, fmt, hash, io, arrays (radix/introsort, unique). Part of the Novus runtime; included by novus_rt.h. */
#ifndef NV_STD_H
#define NV_STD_H

/* ------------------------------------------------------------------ */
/* std natives: math, time, random, fmt, hash, io, arrays              */
/* ------------------------------------------------------------------ */

static nv nv_math_sqrt(nv x) { return nv_float(sqrt(nv_as_double(x))); }
static nv nv_math_pow(nv b, nv e) { return nv_float(pow(nv_as_double(b), nv_as_double(e))); }
static nv nv_math_floor(nv x) { return nv_int(nv_d2i(floor(nv_as_double(x)))); }
static nv nv_math_to_float32(nv x) { return nv_float((double)(float)nv_as_double(x)); }
static nv nv_math_ceil(nv x) { return nv_int(nv_d2i(ceil(nv_as_double(x)))); }
static nv nv_math_round(nv x) { return nv_int(nv_d2i(round(nv_as_double(x)))); }
static nv nv_math_sin(nv x) { return nv_float(sin(nv_as_double(x))); }
static nv nv_math_cos(nv x) { return nv_float(cos(nv_as_double(x))); }
static nv nv_math_tan(nv x) { return nv_float(tan(nv_as_double(x))); }
static nv nv_math_atan2(nv y, nv x) { return nv_float(atan2(nv_as_double(y), nv_as_double(x))); }
static nv nv_math_log(nv x) { return nv_float(log(nv_as_double(x))); }
static nv nv_math_exp(nv x) { return nv_float(exp(nv_as_double(x))); }
static nv nv_math_tanh(nv x) { return nv_float(tanh(nv_as_double(x))); }
static nv nv_math_sinh(nv x) { return nv_float(sinh(nv_as_double(x))); }
static nv nv_math_cosh(nv x) { return nv_float(cosh(nv_as_double(x))); }
static nv nv_math_asin(nv x) { return nv_float(asin(nv_as_double(x))); }
static nv nv_math_acos(nv x) { return nv_float(acos(nv_as_double(x))); }
static nv nv_math_atan(nv x) { return nv_float(atan(nv_as_double(x))); }
static nv nv_math_log2(nv x) { return nv_float(log2(nv_as_double(x))); }
static nv nv_math_log10(nv x) { return nv_float(log10(nv_as_double(x))); }
static nv nv_math_log1p(nv x) { return nv_float(log1p(nv_as_double(x))); }
static nv nv_math_expm1(nv x) { return nv_float(expm1(nv_as_double(x))); }
static nv nv_math_exp2(nv x) { return nv_float(exp2(nv_as_double(x))); }
static nv nv_math_cbrt(nv x) { return nv_float(cbrt(nv_as_double(x))); }
static nv nv_math_hypot(nv x, nv y) { return nv_float(hypot(nv_as_double(x), nv_as_double(y))); }
static nv nv_math_fma(nv a, nv b, nv c) { return nv_float(fma(nv_as_double(a), nv_as_double(b), nv_as_double(c))); }
static nv nv_math_fabs(nv x) { return nv_float(fabs(nv_as_double(x))); }
static nv nv_math_fmin(nv a, nv b) { return nv_float(fmin(nv_as_double(a), nv_as_double(b))); }
static nv nv_math_fmax(nv a, nv b) { return nv_float(fmax(nv_as_double(a), nv_as_double(b))); }
static nv nv_math_fclamp(nv x, nv lo, nv hi) { return nv_float(nv_fclamp(nv_as_double(x), nv_as_double(lo), nv_as_double(hi))); }
static nv nv_math_rsqrt(nv x) { return nv_float(nv_rsqrt(nv_as_double(x))); }
static nv nv_math_sigmoid(nv x) { return nv_float(nv_sigmoid(nv_as_double(x))); }
static nv nv_math_relu(nv x) { return nv_float(nv_relu(nv_as_double(x))); }
static nv nv_math_leaky_relu(nv x, nv a) { return nv_float(nv_leaky_relu(nv_as_double(x), nv_as_double(a))); }
static nv nv_math_silu(nv x) { return nv_float(nv_silu(nv_as_double(x))); }
static nv nv_math_gelu(nv x) { return nv_float(nv_gelu(nv_as_double(x))); }
static nv nv_math_softplus(nv x) { return nv_float(nv_softplus(nv_as_double(x))); }
static nv nv_math_elu(nv x, nv a) { return nv_float(nv_elu(nv_as_double(x), nv_as_double(a))); }
static nv nv_math_mish(nv x) { return nv_float(nv_mish(nv_as_double(x))); }
static nv nv_math_hard_sigmoid(nv x) { return nv_float(nv_hard_sigmoid(nv_as_double(x))); }
static nv nv_math_hard_swish(nv x) { return nv_float(nv_hard_swish(nv_as_double(x))); }
static nv nv_math_sigmoid_grad(nv y) { return nv_float(nv_sigmoid_grad(nv_as_double(y))); }
static nv nv_math_relu_grad(nv x) { return nv_float(nv_relu_grad(nv_as_double(x))); }
static nv nv_math_silu_grad(nv x) { return nv_float(nv_silu_grad(nv_as_double(x))); }
static nv nv_math_gelu_grad(nv x) { return nv_float(nv_gelu_grad(nv_as_double(x))); }
static nv nv_math_tanh_grad(nv y) { return nv_float(nv_tanh_grad(nv_as_double(y))); }
static nv nv_math_is_nan(nv x) { double d = nv_as_double(x); return nv_bool(d != d); }
static nv nv_math_is_inf(nv x) { double d = nv_as_double(x); return nv_bool(isinf(d) != 0); }
static nv nv_math_is_finite(nv x) { double d = nv_as_double(x); return nv_bool(isfinite(d) != 0); }

static struct tm *nv_gmtime(nv unixSeconds, struct tm *out) {
    time_t t = (time_t)nv_as_int(unixSeconds);
#ifdef _WIN32
    if (gmtime_s(out, &t) != 0) {
        memset(out, 0, sizeof(*out));
    }
#else
    if (!gmtime_r(&t, out)) {
        memset(out, 0, sizeof(*out));
    }
#endif
    return out;
}

static nv nv_time_format(nv unixSeconds, nv layout) {
    char buf[256];
    struct tm tm;
    nv_gmtime(unixSeconds, &tm);
    if (strftime(buf, sizeof(buf), nv_display(layout), &tm) == 0) {
        buf[0] = 0;
    }
    return nv_str(buf);
}

static nv nv_time_iso(nv unixSeconds) { return nv_time_format(unixSeconds, nv_str("%Y-%m-%dT%H:%M:%SZ")); }

static struct tm *nv_localtime(nv unixSeconds, struct tm *out) {
    time_t t = (time_t)nv_as_int(unixSeconds);
#ifdef _WIN32
    if (localtime_s(out, &t) != 0) {
        memset(out, 0, sizeof(*out));
    }
#else
    if (!localtime_r(&t, out)) {
        memset(out, 0, sizeof(*out));
    }
#endif
    return out;
}

static nv nv_time_now_millis(void) {
#ifdef _WIN32
    FILETIME ft;
    unsigned long long t;
    GetSystemTimeAsFileTime(&ft);
    t = ((unsigned long long)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    return nv_int((long long)((t - (unsigned long long)NV_WINDOWS_EPOCH_TICKS) / 10000ULL));
#else
    struct timeval tv;
    gettimeofday(&tv, 0);
    return nv_int((long long)tv.tv_sec * 1000LL + (long long)(tv.tv_usec / 1000));
#endif
}

/* Howard Hinnant civil-to-days UTC conversion: portable, zero timegm dependency. */
static nv nv_time_from_parts(nv yearV, nv monthV, nv dayV, nv hourV, nv minV, nv secV) {
    long long y = nv_as_int(yearV);
    long long m = nv_as_int(monthV);
    long long d = nv_as_int(dayV);
    long long hh = nv_as_int(hourV);
    long long mm = nv_as_int(minV);
    long long ss = nv_as_int(secV);
    long long era, yoe, doy, doe, days;
    y -= (m <= 2) ? 1 : 0;
    era = (y >= 0 ? y : y - 399) / 400;
    yoe = y - era * 400;
    doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    days = era * 146097 + doe - 719468;
    return nv_int(days * 86400LL + hh * 3600LL + mm * 60LL + ss);
}

static nv nv_time_format_local(nv unixSeconds, nv layout) {
    char buf[256];
    struct tm tm;
    nv_localtime(unixSeconds, &tm);
    if (strftime(buf, sizeof(buf), nv_display(layout), &tm) == 0) {
        buf[0] = 0;
    }
    return nv_str(buf);
}

static nv nv_time_local_parts(nv unixSeconds) {
    struct tm tm;
    nv m = nv_map_val_cap(8);
    nv_localtime(unixSeconds, &tm);
    nv_map_set_static(m->m, "year", nv_int(tm.tm_year + 1900));
    nv_map_set_static(m->m, "month", nv_int(tm.tm_mon + 1));
    nv_map_set_static(m->m, "day", nv_int(tm.tm_mday));
    nv_map_set_static(m->m, "hour", nv_int(tm.tm_hour));
    nv_map_set_static(m->m, "minute", nv_int(tm.tm_min));
    nv_map_set_static(m->m, "second", nv_int(tm.tm_sec));
    nv_map_set_static(m->m, "weekday", nv_int(tm.tm_wday));
    nv_map_set_static(m->m, "yearday", nv_int(tm.tm_yday + 1));
    return m;
}

static nv nv_time_parts(nv unixSeconds) {
    struct tm tm;
    nv m = nv_map_val_cap(8);
    nv_gmtime(unixSeconds, &tm);
    nv_map_set_static(m->m, "year", nv_int(tm.tm_year + 1900));
    nv_map_set_static(m->m, "month", nv_int(tm.tm_mon + 1));
    nv_map_set_static(m->m, "day", nv_int(tm.tm_mday));
    nv_map_set_static(m->m, "hour", nv_int(tm.tm_hour));
    nv_map_set_static(m->m, "minute", nv_int(tm.tm_min));
    nv_map_set_static(m->m, "second", nv_int(tm.tm_sec));
    nv_map_set_static(m->m, "weekday", nv_int(tm.tm_wday));
    nv_map_set_static(m->m, "yearday", nv_int(tm.tm_yday + 1));
    return m;
}

static NV_TLS unsigned long long nv_rng_state = 0;

static nv nv_random_seed(nv value) {
    nv_rng_state = (unsigned long long)nv_as_int(value) * 2654435761ULL + 88172645463325252ULL;
    return nv_nil;
}

static nv nv_random_next(void) {
    unsigned long long x;
    if (nv_rng_state == 0) {
        nv_random_seed(nv_int((long long)time(0) ^ (long long)NV_GETPID()));
    }
    x = nv_rng_state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    nv_rng_state = x;
    return nv_int((long long)(x >> 2));
}

static nv nv_fmt_fixed(nv x, nv decimals) {
    char buf[512];
    int d = (int)nv_as_int(decimals);
    int n;
    if (d < 0) {
        d = 0;
    }
    if (d > 20) {
        d = 20;
    }
    n = snprintf(buf, sizeof(buf), "%.*f", d, nv_as_double(x));
    if (n < 0) {
        return &nv_empty_str_val;
    }
    if ((size_t)n >= sizeof(buf)) {
        char *out = (char *)nv_alloc_atomic((size_t)n + 1);
        snprintf(out, (size_t)n + 1, "%.*f", d, nv_as_double(x));
        return nv_str_own(out, n);
    }
    return nv_strn(buf, n);
}

static long long nv_hash_fnv1a_raw(nv text) {
    size_t len, i;
    const unsigned char *p = (const unsigned char *)nv_arg_text(text, &len);
    unsigned long long h = 14695981039346656037ULL;
    for (i = 0; i < len; i++) {
        h ^= p[i];
        h *= 1099511628211ULL;
    }
    return (long long)(h >> 2);
}

static nv nv_hash_fnv1a(nv text) { return nv_int(nv_hash_fnv1a_raw(text)); }

static uint32_t nv_crc32_tbl[8][256];
static int nv_crc32_ready = 0;
NV_STATIC_MUTEX(nv_crc32_lock);

static NV_NOINLINE void nv_crc32_init(void) {
    NV_STATIC_LOCK(nv_crc32_lock);
    if (!NV_ATOMIC_LOAD(&nv_crc32_ready)) {
        unsigned i, k;
        for (i = 0; i < 256; i++) {
            uint32_t c = i;
            for (k = 0; k < 8; k++) {
                c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
            }
            nv_crc32_tbl[0][i] = c;
        }
        for (i = 0; i < 256; i++) {
            uint32_t c = nv_crc32_tbl[0][i];
            for (k = 1; k < 8; k++) {
                c = nv_crc32_tbl[0][c & 0xffu] ^ (c >> 8);
                nv_crc32_tbl[k][i] = c;
            }
        }
        NV_ATOMIC_STORE(&nv_crc32_ready, 1);
    }
    NV_STATIC_UNLOCK(nv_crc32_lock);
}

static uint32_t nv_crc32_bytes(const unsigned char *p, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    if (NV_UNLIKELY(!NV_ATOMIC_LOAD(&nv_crc32_ready))) {
        nv_crc32_init();
    }
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    while (len >= 8) {
        uint32_t lo, hi;
        memcpy(&lo, p, 4);
        memcpy(&hi, p + 4, 4);
        crc ^= lo;
        crc = nv_crc32_tbl[7][crc & 0xffu] ^
              nv_crc32_tbl[6][(crc >> 8) & 0xffu] ^
              nv_crc32_tbl[5][(crc >> 16) & 0xffu] ^
              nv_crc32_tbl[4][crc >> 24] ^
              nv_crc32_tbl[3][hi & 0xffu] ^
              nv_crc32_tbl[2][(hi >> 8) & 0xffu] ^
              nv_crc32_tbl[1][(hi >> 16) & 0xffu] ^
              nv_crc32_tbl[0][hi >> 24];
        p += 8;
        len -= 8;
    }
#endif
    while (len--) {
        crc = nv_crc32_tbl[0][(crc ^ *p++) & 0xffu] ^ (crc >> 8);
    }
    return crc ^ 0xFFFFFFFFu;
}

static long long nv_hash_crc32_raw(nv text) {
    size_t len;
    const unsigned char *p = (const unsigned char *)nv_arg_text(text, &len);
    return (long long)nv_crc32_bytes(p, len);
}

static nv nv_hash_crc32(nv text) { return nv_int(nv_hash_crc32_raw(text)); }

static nv nv_read_all(void) {
    NvSb sb;
    char buf[4096];
    size_t n;
    nv_sb_init(&sb);
    while ((n = fread(buf, 1, sizeof(buf), stdin)) > 0) {
        nv_sb_addn(&sb, buf, (int)n);
    }
    return nv_sb_finish_val(&sb);
}

static nv nv_io_write(nv text) {
    int len;
    const char *s = nv_bin(text, &len);
    if (len > 0) {
        fwrite(s, 1, (size_t)len, stdout);
    }
    return nv_nil;
}

static nv nv_io_write_err(nv text) {
    int len;
    const char *s = nv_bin(text, &len);
    if (len > 0) {
        fwrite(s, 1, (size_t)len, stderr);
    }
    return nv_nil;
}

static nv nv_io_flush(void) {
    fflush(stdout);
    fflush(stderr);
    return nv_nil;
}

static nv nv_term_is_tty(void) {
#ifdef _WIN32
    return nv_bool(_isatty(_fileno(stdout)) != 0);
#else
    return nv_bool(isatty(STDOUT_FILENO) != 0);
#endif
}

static nv nv_term_is_stdin_tty(void) {
#ifdef _WIN32
    return nv_bool(_isatty(_fileno(stdin)) != 0);
#else
    return nv_bool(isatty(STDIN_FILENO) != 0);
#endif
}

static nv nv_term_read_password(nv promptVal) {
    const char *prompt = nv_display(promptVal);
    nv line;
    if (prompt && prompt[0]) {
        fputs(prompt, stdout);
        fflush(stdout);
    }
#ifdef _WIN32
    {
        HANDLE h = GetStdHandle(STD_INPUT_HANDLE);
        DWORD oldMode = 0;
        int changed = 0;
        if (h != INVALID_HANDLE_VALUE && GetConsoleMode(h, &oldMode)) {
            changed = SetConsoleMode(h, oldMode & ~(DWORD)ENABLE_ECHO_INPUT) != 0;
        }
        line = nv_read_line();
        if (changed) {
            SetConsoleMode(h, oldMode);
            fputc('\n', stdout);
            fflush(stdout);
        }
    }
#else
    {
        struct termios oldt, newt;
        int changed = 0;
        if (isatty(STDIN_FILENO) && tcgetattr(STDIN_FILENO, &oldt) == 0) {
            newt = oldt;
            newt.c_lflag &= (tcflag_t)(~ECHO);
            changed = (tcsetattr(STDIN_FILENO, TCSANOW, &newt) == 0);
        }
        line = nv_read_line();
        if (changed) {
            tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
            fputc('\n', stdout);
            fflush(stdout);
        }
    }
#endif
    return line;
}

/* ------------------------------------------------------------------ */
/* Sorting: in-place LSD Radix Sort + true Introsort for ints & text   */
/* ------------------------------------------------------------------ */

static int nv_sort_cmp(const void *a, const void *b) {
    nv l = *(const nv *)a;
    nv r = *(const nv *)b;
    if (nv_is_num(l) && nv_is_num(r)) {
        double x = nv_as_double(l), y = nv_as_double(r);
        int xnan = (x != x), ynan = (y != y);
        if (xnan || ynan) {
            return xnan == ynan ? 0 : (xnan ? 1 : -1);
        }
        return x < y ? -1 : (x > y ? 1 : 0);
    }
    return nv_data_compare(l, r);
}

#ifdef NV_NANBOX
/* Order-preserving uint64_t key comparison for Offset-NaN-boxed tagged ints. */
static inline int nv_tagged_lt(nv a, nv b) { return (uint64_t)(uintptr_t)a < (uint64_t)(uintptr_t)b; }
#else
static inline int nv_tagged_lt(nv a, nv b) { return nv_ival_tagged(a) < nv_ival_tagged(b); }
#endif

static void nv_sift_down_tagged(nv *a, int start, int count) {
    int root = start;
    while (root * 2 + 1 < count) {
        int child = root * 2 + 1;
        if (child + 1 < count && nv_tagged_lt(a[child], a[child + 1])) {
            child++;
        }
        if (nv_tagged_lt(a[root], a[child])) {
            nv tmp = a[root];
            a[root] = a[child];
            a[child] = tmp;
            root = child;
        } else {
            return;
        }
    }
}

static void nv_heapsort_tagged(nv *a, int n) {
    int i;
    for (i = (n - 2) / 2; i >= 0; i--) {
        nv_sift_down_tagged(a, i, n);
    }
    for (i = n - 1; i > 0; i--) {
        nv tmp = a[0];
        a[0] = a[i];
        a[i] = tmp;
        nv_sift_down_tagged(a, 0, i);
    }
}

static void nv_introsort_tagged(nv *values, int left, int right, int depthLimit) {
    while (right - left > 16) {
        nv pivot, tmp;
        int i = left, j = right, middle = left + ((right - left) >> 1);
        if (depthLimit == 0) {
            nv_heapsort_tagged(values + left, right - left + 1);
            return;
        }
        depthLimit--;
        if (nv_tagged_lt(values[middle], values[left])) {
            tmp = values[middle]; values[middle] = values[left]; values[left] = tmp;
        }
        if (nv_tagged_lt(values[right], values[left])) {
            tmp = values[right]; values[right] = values[left]; values[left] = tmp;
        }
        if (nv_tagged_lt(values[right], values[middle])) {
            tmp = values[right]; values[right] = values[middle]; values[middle] = tmp;
        }
        pivot = values[middle];
        while (i <= j) {
            while (nv_tagged_lt(values[i], pivot)) {
                i++;
            }
            while (nv_tagged_lt(pivot, values[j])) {
                j--;
            }
            if (i <= j) {
                tmp = values[i]; values[i] = values[j]; values[j] = tmp;
                i++; j--;
            }
        }
        if (j - left < right - i) {
            if (left < j) {
                nv_introsort_tagged(values, left, j, depthLimit);
            }
            left = i;
        } else {
            if (i < right) {
                nv_introsort_tagged(values, i, right, depthLimit);
            }
            right = j;
        }
    }
    {
        int i;
        for (i = left + 1; i <= right; i++) {
            nv value = values[i];
            int j = i - 1;
            while (j >= left && nv_tagged_lt(value, values[j])) {
                values[j + 1] = values[j];
                j--;
            }
            values[j + 1] = value;
        }
    }
}

#ifdef NV_NANBOX
/* 8-bit LSD Radix Sort directly on order-preserving Offset-NaN-boxed tagged
 * integers, skipping every byte position where all elements agree (e.g. only
 * 3 passes for integers in [0, 10^6]). O(n) worst case, zero unbox/rebox. */
static void nv_radix_sort_tagged(nv *items, int n) {
    uint64_t *src = (uint64_t *)items;
    uint64_t *tmp;
    uint64_t first = src[0], diff = 0;
    int i, pass, passes = 0;
    int sorted = 1;
    for (i = 1; i < n; i++) {
        diff |= src[i] ^ first;
        if (src[i] < src[i - 1]) {
            sorted = 0;
        }
    }
    if (sorted) {
        return;
    }
    tmp = (uint64_t *)malloc(sizeof(uint64_t) * (size_t)n);
    if (!tmp) {
        nv_introsort_tagged(items, 0, n - 1, 64);
        return;
    }
    {
        uint64_t *a = src, *b = tmp;
        for (pass = 0; pass < 8; pass++) {
            unsigned shift = (unsigned)(pass * 8);
            unsigned count[256];
            unsigned sum = 0;
            int k;
            if (((diff >> shift) & 0xffu) == 0) {
                continue;
            }
            memset(count, 0, sizeof(count));
            for (i = 0; i < n; i++) {
                count[(a[i] >> shift) & 0xffu]++;
            }
            for (k = 0; k < 256; k++) {
                unsigned c = count[k];
                count[k] = sum;
                sum += c;
            }
            for (i = 0; i < n; i++) {
                uint64_t v = a[i];
                b[count[(v >> shift) & 0xffu]++] = v;
            }
            {
                uint64_t *swap = a;
                a = b;
                b = swap;
            }
            passes++;
        }
        if (passes & 1) {
            memcpy(src, tmp, sizeof(uint64_t) * (size_t)n);
        }
    }
    free(tmp);
}
#endif

static inline int nv_str_lt(nv a, nv b) {
    int al = a->slen, bl = b->slen;
    if (al > 0 && bl > 0 && a->s[0] != b->s[0]) {
        return (unsigned char)a->s[0] < (unsigned char)b->s[0];
    }
    return nv_text_compare(a->s, (size_t)al, b->s, (size_t)bl) < 0;
}

static void nv_sift_down_str(nv *a, int start, int count) {
    int root = start;
    while (root * 2 + 1 < count) {
        int child = root * 2 + 1;
        if (child + 1 < count && nv_str_lt(a[child], a[child + 1])) {
            child++;
        }
        if (nv_str_lt(a[root], a[child])) {
            nv tmp = a[root];
            a[root] = a[child];
            a[child] = tmp;
            root = child;
        } else {
            return;
        }
    }
}

static void nv_heapsort_str(nv *a, int n) {
    int i;
    for (i = (n - 2) / 2; i >= 0; i--) {
        nv_sift_down_str(a, i, n);
    }
    for (i = n - 1; i > 0; i--) {
        nv tmp = a[0];
        a[0] = a[i];
        a[i] = tmp;
        nv_sift_down_str(a, 0, i);
    }
}

static void nv_introsort_str(nv *values, int left, int right, int depthLimit) {
    while (right - left > 12) {
        nv pivot, tmp;
        int i = left, j = right, middle = left + ((right - left) >> 1);
        if (depthLimit == 0) {
            nv_heapsort_str(values + left, right - left + 1);
            return;
        }
        depthLimit--;
        if (nv_str_lt(values[middle], values[left])) {
            tmp = values[middle]; values[middle] = values[left]; values[left] = tmp;
        }
        if (nv_str_lt(values[right], values[left])) {
            tmp = values[right]; values[right] = values[left]; values[left] = tmp;
        }
        if (nv_str_lt(values[right], values[middle])) {
            tmp = values[right]; values[right] = values[middle]; values[middle] = tmp;
        }
        pivot = values[middle];
        while (i <= j) {
            while (nv_str_lt(values[i], pivot)) {
                i++;
            }
            while (nv_str_lt(pivot, values[j])) {
                j--;
            }
            if (i <= j) {
                tmp = values[i]; values[i] = values[j]; values[j] = tmp;
                i++; j--;
            }
        }
        if (j - left < right - i) {
            if (left < j) {
                nv_introsort_str(values, left, j, depthLimit);
            }
            left = i;
        } else {
            if (i < right) {
                nv_introsort_str(values, i, right, depthLimit);
            }
            right = j;
        }
    }
    {
        int i;
        for (i = left + 1; i <= right; i++) {
            nv value = values[i];
            int j = i - 1;
            while (j >= left && nv_str_lt(value, values[j])) {
                values[j + 1] = values[j];
                j--;
            }
            values[j + 1] = value;
        }
    }
}

static nv nv_arr_sorted(nv a) {
    nv out;
    int i, len, tagged = 1, text = 1;
    if (nv_type_of(a) != NV_ARR) {
        nv_error("sort() needs an array");
    }
    len = a->a->len;
    out = nv_arr_val_cap(len);
    if (len > 0) {
        memcpy(out->a->items, a->a->items, sizeof(nv) * (size_t)len);
        out->a->len = len;
    }
    if (len <= 1) {
        return out;
    }
    for (i = 0; i < len; i++) {
        nv value = out->a->items[i];
        if (!nv_is_tagged(value)) {
            tagged = 0;
            if (!nv_is_ptr(value) || value->type != NV_STR) {
                text = 0;
            }
        } else {
            text = 0;
        }
        if (!tagged && !text) {
            break;
        }
    }
    if (tagged) {
#ifdef NV_NANBOX
        if (len >= 256) {
            nv_radix_sort_tagged(out->a->items, len);
            return out;
        }
#endif
        nv_introsort_tagged(out->a->items, 0, len - 1, 64);
        return out;
    }
    if (text) {
        nv_introsort_str(out->a->items, 0, len - 1, 64);
        return out;
    }
    qsort(out->a->items, (size_t)len, sizeof(nv), nv_sort_cmp);
    return out;
}

/* ---------------------------------------------------------------- */
/* unique                                                            */
/* ---------------------------------------------------------------- */

enum { NV_UNIQUE_STRINGS, NV_UNIQUE_NUMBERS, NV_UNIQUE_ANY };

#define NV_EXACT_DOUBLE_INT ((long long)1 << 53)

static int nv_unique_number(nv value) {
    if (nv_is_tagged(value)) {
        long long n = nv_ival_tagged(value);
        return n >= -NV_EXACT_DOUBLE_INT && n <= NV_EXACT_DOUBLE_INT;
    }
    return nv_type_of(value) == NV_FLOAT;
}

static int nv_unique_kind(NvArr *a) {
    int i, strings = 1, numbers = 1;
    for (i = 0; i < a->len && (strings || numbers); i++) {
        int isString = nv_is_ptr(a->items[i]) && a->items[i]->type == NV_STR;
        strings = strings && isString;
        numbers = numbers && nv_unique_number(a->items[i]);
    }
    if (strings) {
        return NV_UNIQUE_STRINGS;
    }
    return numbers ? NV_UNIQUE_NUMBERS : NV_UNIQUE_ANY;
}

static double nv_unique_double(nv value) {
    double d = nv_as_double(value);
    return d == 0.0 ? 0.0 : d;
}

static unsigned nv_unique_hash(nv value, int kind) {
    unsigned long long bits;
    if (kind == NV_UNIQUE_STRINGS) {
        return nv_key_hash_n(value->s, (size_t)value->slen);
    }
    {
        double d = nv_unique_double(value);
        memcpy(&bits, &d, sizeof bits);
    }
    bits ^= bits >> 33;
    bits *= 0xff51afd7ed558ccdULL;
    bits ^= bits >> 33;
    return (unsigned)bits;
}

static int nv_unique_same(nv a, nv b, int kind) {
    if (kind == NV_UNIQUE_STRINGS) {
        return nv_str_equal(a, b);
    }
    return nv_unique_double(a) == nv_unique_double(b);
}

static int nv_unique_never_equal(nv value, int kind) {
    return kind != NV_UNIQUE_STRINGS && nv_unique_double(value) != nv_unique_double(value);
}

static nv nv_arr_unique_hashed(NvArr *a, int kind) {
    nv out = nv_arr_val_cap(a->len);
    unsigned mask = 1;
    int *table;
    int i;
    while (mask < (unsigned)a->len * 2) {
        mask *= 2;
    }
    table = (int *)nv_alloc_atomic_zero(sizeof(int) * (size_t)mask);
    mask--;
    for (i = 0; i < a->len; i++) {
        nv value = a->items[i];
        unsigned slot;
        if (nv_unique_never_equal(value, kind)) {
            out->a->items[out->a->len++] = value;
            continue;
        }
        slot = nv_unique_hash(value, kind) & mask;
        while (table[slot] && !nv_unique_same(out->a->items[table[slot] - 1], value, kind)) {
            slot = (slot + 1) & mask;
        }
        if (!table[slot]) {
            out->a->items[out->a->len++] = value;
            table[slot] = out->a->len;
        }
    }
    nv_gc_free_large(table);
    return out;
}

static nv nv_arr_unique_pairwise(NvArr *a) {
    nv out = nv_arr_val_cap(a->len);
    int i;
    for (i = 0; i < a->len; i++) {
        if (nv_arr_index_of(out, a->items[i]) < 0) {
            out->a->items[out->a->len++] = a->items[i];
        }
    }
    return out;
}

static nv nv_arr_unique(nv items) {
    NvArr *a = nv_iter_live(items);
    int kind = nv_unique_kind(a);
    if (kind == NV_UNIQUE_ANY || a->len < 2) {
        return nv_arr_unique_pairwise(a);
    }
    return nv_arr_unique_hashed(a, kind);
}

#endif /* NV_STD_H */
