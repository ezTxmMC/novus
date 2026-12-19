/* nv_os_proc.h - running commands: os.output and os.run. Part of the Novus runtime; included by nv_os.h.
 * Depends on: nv_shell.h (nv_shell_line via nv_io.h), nv_data.h (NvSb, nv_error). */
#ifndef NV_OS_PROC_H
#define NV_OS_PROC_H

/* ------------------------------------------------------------------ */
/* os: processes                                                       */
/* ------------------------------------------------------------------ */

static nv nv_os_read_stream(FILE *stream) {
    NvSb sb;
    char buf[4096];
    size_t n;
    int len;
    nv_sb_init(&sb);
    while ((n = fread(buf, 1, sizeof(buf), stream)) > 0) {
        nv_sb_addn(&sb, buf, (int)n);
    }
    len = sb.len;
    return nv_str_own(nv_sb_finish(&sb), len);
}

/* Runs a command and returns what it printed to stdout. */
static nv nv_os_output(nv cmd) {
    FILE *p;
    nv text;
    fflush(stdout);
    fflush(stderr);
    p = NV_POPEN(nv_shell_line(nv_display(cmd)), "r");
    if (!p) {
        nv_error("cannot run '%s'", nv_display(cmd));
    }
    text = nv_os_read_stream(p);
    NV_PCLOSE(p);
    return text;
}

/* The command line os.run hands to the shell: the child must not read the
 * program's stdin (for a language server that is the protocol stream).
 * unix: the shell's own stdin is closed to /dev/null first.
 * Windows: a leading `<NUL` redirects the first command of the line, which
 * keeps pipelines and the command's own redirections working (the last
 * redirection of a command wins). A line such as `a & b` leaves `b` on the
 * inherited stdin; write `a <NUL & b <NUL` for that. Run under Wine, not on
 * a real Windows machine. */
static const char *nv_os_run_line(const char *cmd) {
    NvSb sb;
    nv_sb_init(&sb);
#ifdef _WIN32
    nv_sb_add(&sb, "<NUL ");
    nv_sb_add(&sb, cmd);
    return nv_shell_line(nv_sb_finish(&sb));
#else
    nv_sb_add(&sb, "exec </dev/null; ");
    nv_sb_add(&sb, cmd);
    return nv_sb_finish(&sb);
#endif
}

/* {code, output}: the command's exit code (-1 when it was killed by a signal
 * or could not be waited for) and what it printed to stdout. stderr is not
 * captured - add 2>&1 to the command to get it into `output`. */
static nv nv_os_run(nv cmd) {
    FILE *p;
    nv result = nv_map();
    nv text;
    int status;
    fflush(stdout);
    fflush(stderr);
    p = NV_POPEN(nv_os_run_line(nv_display(cmd)), "r");
    if (!p) {
        nv_error("cannot run '%s'", nv_display(cmd));
    }
    text = nv_os_read_stream(p);
    status = NV_PCLOSE(p);
    nv_map_set(result->m, "code", nv_int(nv_exit_status(status)));
    nv_map_set(result->m, "output", text);
    return result;
}

#ifndef _WIN32
extern char **environ;

typedef struct {
    char *key;
    char *val;
    int unset;
} NvEnvEdit;

static NvEnvEdit *nv_proc_extract_env(nv optsVal, int *outCount) {
    *outCount = 0;
    if (!optsVal || nv_type_of(optsVal) != NV_MAP) {
        return 0;
    }
    nv envVal = nv_map_get(optsVal->m, "env");
    if (!envVal || nv_type_of(envVal) != NV_MAP || envVal->m->len == 0) {
        return 0;
    }
    NvMap *m = envVal->m;
    NvEnvEdit *edits = (NvEnvEdit *)calloc((size_t)m->len, sizeof(NvEnvEdit));
    if (!edits) {
        nv_error("out of memory");
    }
    int n = 0;
    for (int i = 0; i < m->len; i++) {
        edits[n].key = strdup(m->items[i].key);
        if (!m->items[i].val || nv_type_of(m->items[i].val) == NV_NULL) {
            edits[n].unset = 1;
            edits[n].val = 0;
        } else {
            edits[n].unset = 0;
            edits[n].val = strdup(nv_display(m->items[i].val));
        }
        n++;
    }
    *outCount = n;
    return edits;
}

static void nv_proc_free_env(NvEnvEdit *edits, int count) {
    if (!edits) {
        return;
    }
    for (int i = 0; i < count; i++) {
        free(edits[i].key);
        free(edits[i].val);
    }
    free(edits);
}

/* Builds a standalone envp array BEFORE fork() so the child process never
 * calls malloc/setenv/unsetenv (which are not async-signal-safe). */
static char **nv_proc_build_envp(const NvEnvEdit *edits, int count) {
    int baseCount = 0;
    char **envp;
    int out = 0, i, j;
    if (count <= 0) {
        return 0;
    }
    if (environ) {
        while (environ[baseCount]) {
            baseCount++;
        }
    }
    envp = (char **)calloc((size_t)(baseCount + count + 1), sizeof(char *));
    if (!envp) {
        nv_error("out of memory");
    }
    for (i = 0; i < baseCount; i++) {
        const char *entry = environ[i];
        const char *eq = strchr(entry, '=');
        size_t klen = eq ? (size_t)(eq - entry) : strlen(entry);
        int overridden = 0;
        for (j = 0; j < count; j++) {
            if (edits[j].key && strlen(edits[j].key) == klen && memcmp(edits[j].key, entry, klen) == 0) {
                overridden = 1;
                break;
            }
        }
        if (!overridden) {
            envp[out++] = strdup(entry);
        }
    }
    for (j = 0; j < count; j++) {
        if (!edits[j].key || edits[j].unset || !edits[j].val) {
            continue;
        }
        size_t kl = strlen(edits[j].key);
        size_t vl = strlen(edits[j].val);
        char *kv = (char *)malloc(kl + 1 + vl + 1);
        if (kv) {
            memcpy(kv, edits[j].key, kl);
            kv[kl] = '=';
            memcpy(kv + kl + 1, edits[j].val, vl + 1);
            envp[out++] = kv;
        }
    }
    envp[out] = 0;
    return envp;
}

static void nv_proc_free_envp(char **envp) {
    int i;
    if (!envp) {
        return;
    }
    for (i = 0; envp[i]; i++) {
        free(envp[i]);
    }
    free(envp);
}

static void nv_proc_set_cloexec(int fd) {
    if (fd >= 0) {
        int fl = fcntl(fd, F_GETFD, 0);
        if (fl >= 0) {
            fcntl(fd, F_SETFD, fl | FD_CLOEXEC);
        }
    }
}

static long long nv_rusage_max_rss_kb(const struct rusage *ru) {
#ifdef __APPLE__
    return (long long)(ru->ru_maxrss / 1024);
#else
    return (long long)ru->ru_maxrss;
#endif
}
#endif

#ifdef _WIN32
static const char *nv_win_slashes(const char *path) {
    NvSb sb;
    nv_sb_init(&sb);
    for (; *path; path++) {
        nv_sb_addc(&sb, *path == '/' ? '\\' : *path);
    }
    return nv_sb_finish(&sb);
}

static int nv_win_env_key_valid(const char *k) {
    const char *p;
    if (!k || !k[0]) {
        return 0;
    }
    for (p = k; *p; p++) {
        unsigned char c = (unsigned char)*p;
        if (!(isalnum(c) || c == '_' || c == '.' || c == '-')) {
            return 0;
        }
    }
    return 1;
}

static int nv_win_env_val_safe(const char *v) {
    const char *p;
    for (p = v; *p; p++) {
        if (*p == '"' || *p == '%' || *p == '!' || *p == '\r' || *p == '\n') {
            return 0;
        }
    }
    return 1;
}
#endif

/* Non-shell subprocess execution: `os.spawn(program, args, opts)`.
 * opts may include: "stdin" (string), "cwd" (string), "timeoutMs" (integer), "env" (map).
 * Returns {code, stdout, stderr, timedOut, maxRssKb}. */
static nv nv_os_spawn(nv program, nv argsVal, nv optsVal) {
    const char *prog = nv_display(program);
    nv result = nv_map_val_cap(5);
#ifdef _WIN32
    NvSb cmd;
    int i;
    int hasPrefix = 0;
    nv runRes;
    nv_sb_init(&cmd);
    if (optsVal && nv_type_of(optsVal) == NV_MAP) {
        nv vEnv = nv_map_get(optsVal->m, "env");
        if (vEnv && nv_type_of(vEnv) == NV_MAP) {
            for (i = 0; i < vEnv->m->len; i++) {
                const char *k = vEnv->m->items[i].key;
                nv v = vEnv->m->items[i].val;
                if (!nv_win_env_key_valid(k)) {
                    nv_sb_free(&cmd);
                    nv_error("os.spawn: unsafe env key '%s'", k);
                }
                nv_sb_add(&cmd, "set \"");
                nv_sb_add(&cmd, k);
                nv_sb_addc(&cmd, '=');
                if (v && nv_type_of(v) != NV_NULL) {
                    const char *vs = nv_display(v);
                    if (!nv_win_env_val_safe(vs)) {
                        nv_sb_free(&cmd);
                        nv_error("os.spawn: unsafe character in env value for '%s'", k);
                    }
                    nv_sb_add(&cmd, vs);
                }
                nv_sb_add(&cmd, "\" & ");
                hasPrefix = 1;
            }
        }
        nv vCwd = nv_map_get(optsVal->m, "cwd");
        if (vCwd && nv_type_of(vCwd) == NV_STR && vCwd->slen > 0) {
            nv_sb_add(&cmd, "cd /d ");
            nv_sb_add(&cmd, nv_shell_quote(nv_win_slashes(nv_display(vCwd))));
            nv_sb_add(&cmd, " && ");
            hasPrefix = 1;
        }
    }
    if (hasPrefix) {
        nv_sb_add(&cmd, "<NUL ");
    }
    nv_sb_add(&cmd, nv_shell_quote(nv_win_slashes(prog)));
    if (argsVal && nv_type_of(argsVal) == NV_ARR) {
        for (i = 0; i < argsVal->a->len; i++) {
            nv_sb_addc(&cmd, ' ');
            nv_sb_add(&cmd, nv_shell_quote(nv_display(argsVal->a->items[i])));
        }
    }
    char errPath[512];
    char tmpDir[400];
    static volatile LONG nv_win_err_seq = 0;
    long seq = (long)InterlockedIncrement(&nv_win_err_seq);
    DWORD tmpLen = GetTempPathA((DWORD)sizeof(tmpDir), tmpDir);
    if (tmpLen > 0 && tmpLen < sizeof(tmpDir)) {
        const char *sep = (tmpDir[tmpLen - 1] == '\\' || tmpDir[tmpLen - 1] == '/') ? "" : "\\";
        snprintf(errPath, sizeof(errPath), "%s%snv_err_%lu_%ld.tmp",
            tmpDir, sep, (unsigned long)GetCurrentProcessId(), seq);
    } else {
        snprintf(errPath, sizeof(errPath), "nv_err_%lu_%ld.tmp",
            (unsigned long)GetCurrentProcessId(), seq);
    }
    nv_sb_add(&cmd, " 2>");
    nv_sb_add(&cmd, nv_shell_quote(errPath));
    runRes = nv_os_run(nv_sb_finish_val(&cmd));
    {
        nv errText = &nv_empty_str_val;
        FILE *ef = fopen(errPath, "r");
        if (ef) {
            errText = nv_os_read_stream(ef);
            fclose(ef);
            remove(errPath);
        }
        nv_map_set_static(result->m, "code", nv_map_get(runRes->m, "code"));
        nv_map_set_static(result->m, "stdout", nv_map_get(runRes->m, "output"));
        nv_map_set_static(result->m, "stderr", errText);
    }
    nv_map_set_static(result->m, "timedOut", nv_bool(0));
    nv_map_set_static(result->m, "maxRssKb", nv_int(0));
    return result;
#else
    int argc = (argsVal && nv_type_of(argsVal) == NV_ARR) ? argsVal->a->len : 0;
    const char *stdinData = 0;
    int stdinLen = 0;
    const char *cwdPath = 0;
    long long timeoutMs = 0;
    int envCount = 0;
    NvEnvEdit *envEdits = nv_proc_extract_env(optsVal, &envCount);
    char **childEnvp = nv_proc_build_envp(envEdits, envCount);
    int inPipe[2] = {-1, -1};
    int outPipe[2] = {-1, -1};
    int errPipe[2] = {-1, -1};
    char **argv;
    char *cwdCopy = 0;
    pid_t pid;
    int i;
    nv_proc_free_env(envEdits, envCount);
    if (optsVal && nv_type_of(optsVal) == NV_MAP) {
        nv vIn = nv_map_get(optsVal->m, "stdin");
        nv vCwd = nv_map_get(optsVal->m, "cwd");
        nv vTo = nv_map_get(optsVal->m, "timeoutMs");
        if (vIn && nv_type_of(vIn) != NV_NULL) {
            stdinData = nv_bin(vIn, &stdinLen);
        }
        if (vCwd && nv_type_of(vCwd) == NV_STR && vCwd->slen > 0) {
            cwdPath = nv_display(vCwd);
        }
        if (vTo && nv_type_of(vTo) != NV_NULL) {
            timeoutMs = nv_as_int(vTo);
        }
    }
    argv = (char **)calloc((size_t)(argc + 2), sizeof(char *));
    if (!argv) {
        nv_proc_free_envp(childEnvp);
        nv_error("out of memory");
    }
    argv[0] = strdup(prog);
    for (i = 0; i < argc; i++) {
        argv[i + 1] = strdup(nv_display(argsVal->a->items[i]));
    }
    argv[argc + 1] = 0;
    if (cwdPath) {
        cwdCopy = strdup(cwdPath);
    }
    if (pipe(outPipe) != 0 || pipe(errPipe) != 0 || (stdinData && pipe(inPipe) != 0)) {
        if (inPipe[0] >= 0) { close(inPipe[0]); close(inPipe[1]); }
        if (outPipe[0] >= 0) { close(outPipe[0]); close(outPipe[1]); }
        if (errPipe[0] >= 0) { close(errPipe[0]); close(errPipe[1]); }
        for (i = 0; i <= argc; i++) { free(argv[i]); }
        free(argv);
        free(cwdCopy);
        nv_proc_free_envp(childEnvp);
        nv_error("os.spawn: pipe failed");
    }
    nv_proc_set_cloexec(inPipe[0]); nv_proc_set_cloexec(inPipe[1]);
    nv_proc_set_cloexec(outPipe[0]); nv_proc_set_cloexec(outPipe[1]);
    nv_proc_set_cloexec(errPipe[0]); nv_proc_set_cloexec(errPipe[1]);
    if (stdinData) {
        signal(SIGPIPE, SIG_IGN);
    }
    fflush(stdout);
    fflush(stderr);
    pid = fork();
    if (pid == 0) {
        if (stdinData) {
            dup2(inPipe[0], STDIN_FILENO);
            close(inPipe[0]);
            close(inPipe[1]);
        } else {
            int devNull = open("/dev/null", O_RDONLY);
            if (devNull >= 0) {
                dup2(devNull, STDIN_FILENO);
                close(devNull);
            }
        }
        dup2(outPipe[1], STDOUT_FILENO);
        dup2(errPipe[1], STDERR_FILENO);
        close(outPipe[0]); close(outPipe[1]);
        close(errPipe[0]); close(errPipe[1]);
        if (childEnvp) {
            environ = childEnvp;
        }
        if (cwdCopy && chdir(cwdCopy) != 0) {
            _exit(126);
        }
        execvp(argv[0], argv);
        _exit(127);
    }
    for (i = 0; i <= argc; i++) { free(argv[i]); }
    free(argv);
    free(cwdCopy);
    nv_proc_free_envp(childEnvp);
    if (inPipe[0] >= 0) { close(inPipe[0]); }
    close(outPipe[1]);
    close(errPipe[1]);
    if (pid < 0) {
        if (inPipe[1] >= 0) { close(inPipe[1]); }
        close(outPipe[0]);
        close(errPipe[0]);
        nv_map_set_static(result->m, "code", nv_int(-1));
        nv_map_set_static(result->m, "stdout", &nv_empty_str_val);
        nv_map_set_static(result->m, "stderr", nv_str("fork failed"));
        nv_map_set_static(result->m, "timedOut", nv_bool(0));
        nv_map_set_static(result->m, "maxRssKb", nv_int(0));
        return result;
    }
    {
        NvSb outSb, errSb;
        int outOpen = 1, errOpen = 1, inOpen = (inPipe[1] >= 0);
        int inOff = 0, timedOut = 0, status = 0;
        long long deadline = timeoutMs > 0 ? nv_now_ms() + timeoutMs : 0;
        nv_sb_init(&outSb);
        nv_sb_init(&errSb);
        if (inOpen) {
            fcntl(inPipe[1], F_SETFL, fcntl(inPipe[1], F_GETFL, 0) | O_NONBLOCK);
            if (stdinLen == 0) {
                close(inPipe[1]);
                inPipe[1] = -1;
                inOpen = 0;
            }
        }
        fcntl(outPipe[0], F_SETFL, fcntl(outPipe[0], F_GETFL, 0) | O_NONBLOCK);
        fcntl(errPipe[0], F_SETFL, fcntl(errPipe[0], F_GETFL, 0) | O_NONBLOCK);
        while (outOpen || errOpen || inOpen) {
            struct pollfd fds[3];
            int nfds = 0;
            int outIdx = -1, errIdx = -1, inIdx = -1;
            int waitMs = -1;
            if (outOpen) { outIdx = nfds; fds[nfds].fd = outPipe[0]; fds[nfds].events = POLLIN; nfds++; }
            if (errOpen) { errIdx = nfds; fds[nfds].fd = errPipe[0]; fds[nfds].events = POLLIN; nfds++; }
            if (inOpen) { inIdx = nfds; fds[nfds].fd = inPipe[1]; fds[nfds].events = POLLOUT; nfds++; }
            if (deadline > 0) {
                long long rem = deadline - nv_now_ms();
                if (rem <= 0) {
                    timedOut = 1;
                    kill(pid, SIGKILL);
                    break;
                }
                waitMs = rem > 60000 ? 60000 : (int)rem;
            }
            {
                int pr = poll(fds, (nfds_t)nfds, waitMs);
                if (pr < 0 && errno == EINTR) {
                    continue;
                }
                if (pr == 0 && deadline > 0 && nv_now_ms() >= deadline) {
                    timedOut = 1;
                    kill(pid, SIGKILL);
                    break;
                }
            }
            if (inIdx >= 0 && (fds[inIdx].revents & (POLLOUT | POLLERR | POLLHUP))) {
                ssize_t w = write(inPipe[1], stdinData + inOff, (size_t)(stdinLen - inOff));
                if (w > 0) {
                    inOff += (int)w;
                    if (inOff >= stdinLen) {
                        close(inPipe[1]);
                        inPipe[1] = -1;
                        inOpen = 0;
                    }
                } else if (w < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
                    close(inPipe[1]);
                    inPipe[1] = -1;
                    inOpen = 0;
                }
            }
            if (outIdx >= 0 && (fds[outIdx].revents & (POLLIN | POLLHUP | POLLERR))) {
                char buf[4096];
                ssize_t r = read(outPipe[0], buf, sizeof(buf));
                if (r > 0) {
                    nv_sb_addn(&outSb, buf, (int)r);
                } else if (r == 0 || (r < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) {
                    outOpen = 0;
                }
            }
            if (errIdx >= 0 && (fds[errIdx].revents & (POLLIN | POLLHUP | POLLERR))) {
                char buf[4096];
                ssize_t r = read(errPipe[0], buf, sizeof(buf));
                if (r > 0) {
                    nv_sb_addn(&errSb, buf, (int)r);
                } else if (r == 0 || (r < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) {
                    errOpen = 0;
                }
            }
        }
        if (inPipe[1] >= 0) { close(inPipe[1]); }
        close(outPipe[0]);
        close(errPipe[0]);
        struct rusage ru;
        memset(&ru, 0, sizeof(ru));
        while (wait4(pid, &status, 0, &ru) < 0 && errno == EINTR) {}
        nv_map_set_static(result->m, "code", nv_int(timedOut ? -1 : nv_exit_status(status)));
        nv_map_set_static(result->m, "stdout", nv_sb_finish_val(&outSb));
        nv_map_set_static(result->m, "stderr", nv_sb_finish_val(&errSb));
        nv_map_set_static(result->m, "timedOut", nv_bool(timedOut));
        nv_map_set_static(result->m, "maxRssKb", nv_int(nv_rusage_max_rss_kb(&ru)));
    }
    return result;
#endif
}

#endif /* NV_OS_PROC_H */
