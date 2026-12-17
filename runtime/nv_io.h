/* nv_io.h - console I/O, files and the builtin functions. Part of the Novus runtime; included by novus_rt.h. */
#ifndef NV_IO_H
#define NV_IO_H

/* ------------------------------------------------------------------ */
/* I/O and builtins                                                    */
/* ------------------------------------------------------------------ */

static void nv_print(nv v) { fputs(nv_display(v), stdout); }

static void nv_println(nv v) {
    fputs(nv_display(v), stdout);
    fputc('\n', stdout);
}

static void nv_eprintln(nv v) {
    fflush(stdout);
    fputs(nv_display(v), stderr);
    fputc('\n', stderr);
}

static nv nv_args_global = 0;
static int nv_saved_argc = 0;
static char **nv_saved_argv = 0;

/* The first thing a program does: the collector is set up before the first
 * allocation. Concurrency and argv boxing are deferred until first use so
 * program startup stays minimal. */
static NV_NOINLINE void nv_init_args(int argc, char **argv) {
    volatile char marker = 0;
#ifdef _WIN32
    /* LF line endings on every platform (no CRLF translation) */
    _setmode(_fileno(stdout), _O_BINARY);
    _setmode(_fileno(stderr), _O_BINARY);
    /* and no CRLF translation or 0x1A end mark in what is read: a framed
     * protocol such as LSP counts bytes */
    _setmode(_fileno(stdin), _O_BINARY);
#endif
    /* the frame of main() lies above this one; 4 KB covers it if the system
     * cannot report the stack's real top */
    nv_gc_init((char *)&marker + 4096);
    nv_saved_argc = argc;
    nv_saved_argv = argv;
    nv_args_global = 0;
}

static nv nv_args(void) {
    if (!nv_args_global) {
        int i;
        nv_gc_add_root(&nv_args_global, sizeof(nv_args_global));
        nv_args_global = nv_arr();
        for (i = 1; i < nv_saved_argc; i++) {
            nv_arr_push(nv_args_global->a, nv_str(nv_saved_argv[i]));
        }
    }
    return nv_args_global;
}

static nv nv_read_file(nv path) {
    FILE *f = fopen(nv_display(path), "rb");
    long n = -1;
    if (!f) {
        return nv_str("");
    }
    if (fseek(f, 0, SEEK_END) == 0) {
        n = ftell(f);
        if (n > 0 && fseek(f, 0, SEEK_SET) == 0) {
            char *buf;
            size_t rd;
            if ((size_t)n > NV_SB_MAX_BYTES - 1) {
                fclose(f);
                nv_check_text_length((size_t)n);
            }
            buf = (char *)nv_alloc_atomic((size_t)n + 1);
            rd = fread(buf, 1, (size_t)n, f);
            buf[rd] = 0;
            fclose(f);
            return nv_str_own(buf, (int)rd);
        }
        fseek(f, 0, SEEK_SET);
    }
    {
        NvSb sb;
        char chunk[4096];
        size_t got;
        int len;
        nv_sb_init(&sb);
        while ((got = fread(chunk, 1, sizeof(chunk), f)) > 0) {
            nv_sb_addn(&sb, chunk, (int)got);
        }
        fclose(f);
        len = sb.len;
        return nv_str_own(nv_sb_finish(&sb), len);
    }
}

static nv nv_write_file(nv path, nv content) {
    const char *p = nv_display(path);
    int len;
    const char *s = nv_bin(content, &len);
    FILE *f = fopen(p, "wb");
    int ok;
    if (!f) {
        nv_error("cannot write file '%s'", p);
    }
    /* by byte length, not to the first NUL: readFile() already returns
     * binary content faithfully, and writing it back has to match */
    ok = (len == 0 || fwrite(s, 1, (size_t)len, f) == (size_t)len);
    if (fclose(f) != 0) {
        ok = 0;
    }
    if (!ok) {
        nv_error("cannot write file '%s'", p);
    }
    return nv_nil;
}

static nv nv_remove_file(nv path) {
    return nv_bool(remove(nv_display(path)) == 0);
}

static int nv_path_exists_c(const char *p) {
    struct stat st;
    return stat(p, &st) == 0;
}

static nv nv_file_exists(nv path) { return nv_bool(nv_path_exists_c(nv_display(path))); }

static nv nv_read_line(void) {
    NvSb sb;
    int c;
    int len;
    nv_sb_init(&sb);
    while ((c = fgetc(stdin)) != EOF && c != '\n') {
        if (c != '\r') {
            nv_sb_addc(&sb, (char)c);
        }
    }
    len = sb.len;
    return nv_str_own(nv_sb_finish(&sb), len);
}

static NV_NOINLINE long long nv_parse_int_str_slow(const char *s, int len, int start, int neg) {
    char buf[64];
    size_t rest = (size_t)(len - start);
    if (rest < sizeof(buf) - 2) {
        size_t at = 0;
        if (neg) {
            buf[at++] = '-';
        }
        memcpy(buf + at, s + start, rest);
        buf[at + rest] = 0;
        return strtoll(buf, 0, 10);
    }
    return strtoll(nv_strndup(s, (size_t)len), 0, 10);
}

static inline long long nv_parse_int_str(const char *s, int len) {
    int i = 0;
    int neg = 0;
    int start;
    int digits = 0;
    unsigned long long acc = 0;
    while (i < len && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r' || s[i] == '\f' || s[i] == '\v')) {
        i++;
    }
    if (i < len && (s[i] == '-' || s[i] == '+')) {
        neg = (s[i] == '-');
        i++;
    }
    if (i >= len || s[i] < '0' || s[i] > '9') {
        return 0;
    }
    while (i < len && s[i] == '0') {
        i++;
    }
    start = i;
    while (i < len && s[i] >= '0' && s[i] <= '9') {
        if (NV_UNLIKELY(++digits > 18)) {
            return nv_parse_int_str_slow(s, len, start, neg);
        }
        acc = acc * 10ULL + (unsigned long long)(s[i] - '0');
        i++;
    }
    return neg ? (long long)(0ULL - acc) : (long long)acc;
}

static inline long long nv_parse_int_raw(nv v) {
    if (nv_is_tagged(v)) {
        return nv_ival_tagged(v);
    }
    if (NV_LIKELY(nv_is_ptr(v) && v->type == NV_STR)) {
        return nv_parse_int_str(v->s, v->slen);
    }
    if (nv_type_of(v) == NV_INT) {
        return nv_ival(v);
    }
    if (nv_type_of(v) == NV_FLOAT) {
        return nv_d2i(nv_fval(v));
    }
    return atoll(nv_display(v));
}

static nv nv_parse_int(nv v) {
    if (nv_type_of(v) == NV_INT) {
        return v;
    }
    return nv_int(nv_parse_int_raw(v));
}

static inline double nv_parse_float_raw(nv v) { return nv_as_double(v); }

static nv nv_parse_float(nv v) {
    if (nv_type_of(v) == NV_FLOAT) {
        return v;
    }
    return nv_float(nv_as_double(v));
}

static nv nv_chr(nv code) {
    char c = (char)nv_as_int(code);
    return nv_strn(&c, 1);
}

static inline long long nv_ord_raw(nv s) {
    if (NV_LIKELY(nv_is_ptr(s) && s->type == NV_STR)) {
        return s->slen > 0 ? (unsigned char)s->s[0] : 0;
    }
    {
        const char *p = nv_display(s);
        return p[0] ? (unsigned char)p[0] : 0;
    }
}

static nv nv_ord(nv s) { return nv_int(nv_ord_raw(s)); }

static nv nv_typeof_builtin(nv v) { return nv_str(nv_type_name(v)); }

/* cmd.exe strips the outer quotes of `"prog" "arg"`; one more pair of
 * quotes around the whole line keeps them intact. */
static const char *nv_shell_line(const char *cmd) {
#ifdef _WIN32
    size_t n = strlen(cmd);
    char *buf = (char *)nv_alloc_atomic(n + 3);
    buf[0] = '"';
    memcpy(buf + 1, cmd, n);
    buf[n + 1] = '"';
    buf[n + 2] = 0;
    return buf;
#else
    return cmd;
#endif
}

static int nv_exit_status(int rc) {
#ifdef _WIN32
    return rc;
#else
    if (rc == -1) {
        return -1;
    }
    if (WIFEXITED(rc)) {
        return WEXITSTATUS(rc);
    }
    return -1;
#endif
}

static nv nv_exec(nv cmd) {
    int rc;
    fflush(stdout);
    fflush(stderr);
    rc = system(nv_shell_line(nv_display(cmd)));
    return nv_int(nv_exit_status(rc));
}

/* Executes `exe` directly with `args` (no /bin/sh wrapper). On POSIX, when
 * `replace` is true, replaces the current process via execv() so there is
 * neither an extra fork nor a lingering parent process. Returns -2 when not
 * supported on this platform so the caller can fall back to nv_exec(). */
static nv nv_exec_program(nv exe, nv args, nv replace) {
#ifdef _WIN32
    (void)exe;
    (void)args;
    (void)replace;
    return nv_int(-2);
#else
    const char *path = nv_cstr(exe);
    int n = (nv_type_of(args) == NV_ARR) ? args->a->len : 0;
    char **argv = (char **)malloc(sizeof(char *) * (size_t)(n + 2));
    int i;
    if (!argv) {
        return nv_int(-1);
    }
    argv[0] = (char *)path;
    for (i = 0; i < n; i++) {
        argv[i + 1] = (char *)nv_cstr(args->a->items[i]);
    }
    argv[n + 1] = 0;
    fflush(stdout);
    fflush(stderr);
    if (nv_truthy(replace)) {
        execv(path, argv);
        free(argv);
        return nv_int(-1);
    }
    {
        pid_t pid = fork();
        if (pid == 0) {
            execv(path, argv);
            _exit(127);
        }
        free(argv);
        if (pid < 0) {
            return nv_int(-1);
        }
        {
            int status = 0;
            while (waitpid(pid, &status, 0) < 0) {
                if (errno != EINTR) {
                    return nv_int(-1);
                }
            }
            return nv_int(nv_exit_status(status));
        }
    }
#endif
}

static nv nv_env(nv name) {
    const char *v = getenv(nv_display(name));
    return nv_str(v ? v : "");
}

static nv nv_exit(nv code) {
    nv_terminate((int)nv_as_int(code));
    return nv_nil;
}

static nv nv_platform(void) {
#if defined(_WIN32)
    return nv_str("windows");
#elif defined(__APPLE__) && defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE
    return nv_str("ios");
#elif defined(__APPLE__)
    return nv_str("macos");
#elif defined(__ANDROID__)
    return nv_str("android");
#elif defined(__linux__)
    return nv_str("linux");
#else
    return nv_str("unix");
#endif
}

static nv nv_arch(void) {
    return nv_str(nv_arch_cstr());
}


#endif /* NV_IO_H */
