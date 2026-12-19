/* nv_os_pipe.h - interactive child process handles (stdin/stdout/stderr pipes, signals, wait4).
 * Part of the Novus runtime; included by nv_os.h after nv_os_proc.h. */
#ifndef NV_OS_PIPE_H
#define NV_OS_PIPE_H

#ifndef _WIN32
#define NV_MAX_PROCS 256
#define NV_PROC_BUF_SIZE 8192

typedef struct {
    int inUse;
    pid_t pid;
    int inFd;
    int outFd;
    int errFd;
    int outEof;
    int exited;
    int exitCode;
    int termSig;
    long long maxRssKb;
    unsigned char outBuf[NV_PROC_BUF_SIZE];
    int outPos;
    int outLen;
} NvProcSlot;

static NvProcSlot nv_proc_slots[NV_MAX_PROCS];
NV_STATIC_MUTEX(nv_proc_mu);

static NvProcSlot *nv_proc_get(int handle) {
    if (handle < 0 || handle >= NV_MAX_PROCS || !nv_proc_slots[handle].inUse) {
        return 0;
    }
    return &nv_proc_slots[handle];
}

static int nv_proc_poll_fd(int fd, short events, long long deadline) {
    for (;;) {
        struct pollfd pfd;
        int waitMs = -1;
        if (deadline >= 0) {
            long long rem = deadline - nv_now_ms();
            if (rem <= 0) {
                return 0;
            }
            waitMs = rem > 60000 ? 60000 : (int)rem;
        }
        pfd.fd = fd;
        pfd.events = events;
        pfd.revents = 0;
        int pr = poll(&pfd, 1, waitMs);
        if (pr < 0 && errno == EINTR) {
            continue;
        }
        return pr;
    }
}

static int nv_proc_fill_buf(NvProcSlot *slot, long long deadline) {
    if (slot->outPos < slot->outLen) {
        return 1;
    }
    slot->outPos = 0;
    slot->outLen = 0;
    if (slot->outFd < 0 || slot->outEof) {
        return 0;
    }
    int pr = nv_proc_poll_fd(slot->outFd, POLLIN, deadline);
    if (pr <= 0) {
        return pr < 0 ? -1 : 0;
    }
    for (;;) {
        ssize_t got = read(slot->outFd, slot->outBuf, NV_PROC_BUF_SIZE);
        if (got > 0) {
            slot->outLen = (int)got;
            return 1;
        }
        if (got == 0) {
            slot->outEof = 1;
            return 0;
        }
        if (errno == EINTR) {
            continue;
        }
        slot->outEof = 1;
        return 0;
    }
}

static void nv_proc_record_status(NvProcSlot *slot, int status, const struct rusage *ru) {
    slot->exited = 1;
    if (WIFEXITED(status)) {
        slot->exitCode = WEXITSTATUS(status);
        slot->termSig = 0;
    } else if (WIFSIGNALED(status)) {
        slot->exitCode = -WTERMSIG(status);
        slot->termSig = WTERMSIG(status);
    } else {
        slot->exitCode = -1;
        slot->termSig = 0;
    }
    slot->maxRssKb = nv_rusage_max_rss_kb(ru);
}
#endif

static nv nv_os_proc_start(nv program, nv argsVal, nv optsVal) {
#ifdef _WIN32
    (void)program; (void)argsVal; (void)optsVal;
    return nv_int(-1);
#else
    const char *prog = nv_display(program);
    int argc = (argsVal && nv_type_of(argsVal) == NV_ARR) ? argsVal->a->len : 0;
    const char *cwdPath = 0;
    const char *stderrPath = 0;
    int envCount = 0;
    NvEnvEdit *envEdits = nv_proc_extract_env(optsVal, &envCount);
    char **childEnvp = nv_proc_build_envp(envEdits, envCount);
    nv_proc_free_env(envEdits, envCount);
    if (optsVal && nv_type_of(optsVal) == NV_MAP) {
        nv vCwd = nv_map_get(optsVal->m, "cwd");
        nv vErr = nv_map_get(optsVal->m, "stderrPath");
        if (vCwd && nv_type_of(vCwd) == NV_STR && vCwd->slen > 0) {
            cwdPath = nv_display(vCwd);
        }
        if (vErr && nv_type_of(vErr) == NV_STR && vErr->slen > 0) {
            stderrPath = nv_display(vErr);
        }
    }
    int slotIdx = -1;
    NV_STATIC_LOCK(nv_proc_mu);
    for (int i = 0; i < NV_MAX_PROCS; i++) {
        if (!nv_proc_slots[i].inUse) {
            memset(&nv_proc_slots[i], 0, sizeof(NvProcSlot));
            nv_proc_slots[i].inUse = 1;
            nv_proc_slots[i].inFd = -1;
            nv_proc_slots[i].outFd = -1;
            nv_proc_slots[i].errFd = -1;
            slotIdx = i;
            break;
        }
    }
    NV_STATIC_UNLOCK(nv_proc_mu);
    if (slotIdx < 0) {
        nv_proc_free_envp(childEnvp);
        return nv_int(-1);
    }
    int inPipe[2] = {-1, -1};
    int outPipe[2] = {-1, -1};
    int errPipe[2] = {-1, -1};
    if (pipe(inPipe) != 0 || pipe(outPipe) != 0 || (!stderrPath && pipe(errPipe) != 0)) {
        if (inPipe[0] >= 0) { close(inPipe[0]); close(inPipe[1]); }
        if (outPipe[0] >= 0) { close(outPipe[0]); close(outPipe[1]); }
        if (errPipe[0] >= 0) { close(errPipe[0]); close(errPipe[1]); }
        NV_STATIC_LOCK(nv_proc_mu);
        nv_proc_slots[slotIdx].inUse = 0;
        NV_STATIC_UNLOCK(nv_proc_mu);
        nv_proc_free_envp(childEnvp);
        return nv_int(-1);
    }
    nv_proc_set_cloexec(inPipe[0]); nv_proc_set_cloexec(inPipe[1]);
    nv_proc_set_cloexec(outPipe[0]); nv_proc_set_cloexec(outPipe[1]);
    nv_proc_set_cloexec(errPipe[0]); nv_proc_set_cloexec(errPipe[1]);
    char **argv = (char **)calloc((size_t)(argc + 2), sizeof(char *));
    if (!argv) {
        if (inPipe[0] >= 0) { close(inPipe[0]); close(inPipe[1]); }
        if (outPipe[0] >= 0) { close(outPipe[0]); close(outPipe[1]); }
        if (errPipe[0] >= 0) { close(errPipe[0]); close(errPipe[1]); }
        NV_STATIC_LOCK(nv_proc_mu);
        nv_proc_slots[slotIdx].inUse = 0;
        NV_STATIC_UNLOCK(nv_proc_mu);
        nv_proc_free_envp(childEnvp);
        nv_error("out of memory");
    }
    argv[0] = strdup(prog);
    for (int i = 0; i < argc; i++) {
        argv[i + 1] = strdup(nv_display(argsVal->a->items[i]));
    }
    argv[argc + 1] = 0;
    char *cwdCopy = cwdPath ? strdup(cwdPath) : 0;
    char *errCopy = stderrPath ? strdup(stderrPath) : 0;
    signal(SIGPIPE, SIG_IGN);
    fflush(stdout);
    fflush(stderr);
    pid_t pid = fork();
    if (pid == 0) {
        dup2(inPipe[0], STDIN_FILENO);
        dup2(outPipe[1], STDOUT_FILENO);
        close(inPipe[0]); close(inPipe[1]);
        close(outPipe[0]); close(outPipe[1]);
        if (errCopy) {
            int efd = open(errCopy, O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (efd >= 0) {
                dup2(efd, STDERR_FILENO);
                close(efd);
            }
        } else {
            dup2(errPipe[1], STDERR_FILENO);
            close(errPipe[0]); close(errPipe[1]);
        }
        if (childEnvp) {
            environ = childEnvp;
        }
        if (cwdCopy && chdir(cwdCopy) != 0) {
            _exit(126);
        }
        execvp(argv[0], argv);
        _exit(127);
    }
    for (int i = 0; i <= argc; i++) { free(argv[i]); }
    free(argv);
    free(cwdCopy);
    free(errCopy);
    nv_proc_free_envp(childEnvp);
    close(inPipe[0]);
    close(outPipe[1]);
    if (errPipe[1] >= 0) { close(errPipe[1]); }
    if (pid < 0) {
        close(inPipe[1]);
        close(outPipe[0]);
        if (errPipe[0] >= 0) { close(errPipe[0]); }
        NV_STATIC_LOCK(nv_proc_mu);
        nv_proc_slots[slotIdx].inUse = 0;
        NV_STATIC_UNLOCK(nv_proc_mu);
        return nv_int(-1);
    }
    nv_proc_slots[slotIdx].pid = pid;
    nv_proc_slots[slotIdx].inFd = inPipe[1];
    nv_proc_slots[slotIdx].outFd = outPipe[0];
    nv_proc_slots[slotIdx].errFd = errPipe[0];
    return nv_int(slotIdx);
#endif
}

static nv nv_os_proc_pid(nv handleVal) {
#ifdef _WIN32
    (void)handleVal;
    return nv_int(-1);
#else
    NvProcSlot *slot = nv_proc_get((int)nv_as_int(handleVal));
    return nv_int(slot ? (long long)slot->pid : -1);
#endif
}

static nv nv_os_proc_write(nv handleVal, nv dataVal) {
#ifdef _WIN32
    (void)handleVal; (void)dataVal;
    return nv_bool(0);
#else
    NvProcSlot *slot = nv_proc_get((int)nv_as_int(handleVal));
    if (!slot || slot->inFd < 0) {
        return nv_bool(0);
    }
    int len = 0;
    const char *bytes = nv_bin(dataVal, &len);
    int off = 0;
    while (off < len) {
        ssize_t written = write(slot->inFd, bytes + off, (size_t)(len - off));
        if (written > 0) {
            off += (int)written;
            continue;
        }
        if (written < 0 && errno == EINTR) {
            continue;
        }
        return nv_bool(0);
    }
    return nv_bool(1);
#endif
}

static nv nv_os_proc_close_stdin(nv handleVal) {
#ifdef _WIN32
    (void)handleVal;
    return nv_bool(0);
#else
    NvProcSlot *slot = nv_proc_get((int)nv_as_int(handleVal));
    if (!slot) {
        return nv_bool(0);
    }
    if (slot->inFd >= 0) {
        close(slot->inFd);
        slot->inFd = -1;
    }
    return nv_bool(1);
#endif
}

static nv nv_os_proc_read(nv handleVal, nv maxVal, nv timeoutVal) {
#ifdef _WIN32
    (void)handleVal; (void)maxVal; (void)timeoutVal;
    return &nv_empty_str_val;
#else
    NvProcSlot *slot = nv_proc_get((int)nv_as_int(handleVal));
    int maxBytes = (int)nv_as_int(maxVal);
    long long timeoutMs = nv_as_int(timeoutVal);
    if (!slot || maxBytes <= 0) {
        return &nv_empty_str_val;
    }
    long long deadline = timeoutMs >= 0 ? nv_now_ms() + timeoutMs : -1;
    if (nv_proc_fill_buf(slot, deadline) <= 0) {
        return &nv_empty_str_val;
    }
    int avail = slot->outLen - slot->outPos;
    int take = avail < maxBytes ? avail : maxBytes;
    NvSb sb;
    nv_sb_init(&sb);
    nv_sb_addn(&sb, (const char *)(slot->outBuf + slot->outPos), take);
    slot->outPos += take;
    return nv_sb_finish_val(&sb);
#endif
}

static nv nv_os_proc_read_line(nv handleVal, nv timeoutVal) {
#ifdef _WIN32
    (void)handleVal; (void)timeoutVal;
    return &nv_empty_str_val;
#else
    NvProcSlot *slot = nv_proc_get((int)nv_as_int(handleVal));
    long long timeoutMs = nv_as_int(timeoutVal);
    if (!slot) {
        return &nv_empty_str_val;
    }
    long long deadline = timeoutMs >= 0 ? nv_now_ms() + timeoutMs : -1;
    NvSb sb;
    nv_sb_init(&sb);
    for (;;) {
        if (nv_proc_fill_buf(slot, deadline) <= 0) {
            break;
        }
        int start = slot->outPos;
        int found = -1;
        for (int i = start; i < slot->outLen; i++) {
            if (slot->outBuf[i] == '\n') {
                found = i;
                break;
            }
        }
        if (found >= 0) {
            nv_sb_addn(&sb, (const char *)(slot->outBuf + start), found - start + 1);
            slot->outPos = found + 1;
            break;
        }
        nv_sb_addn(&sb, (const char *)(slot->outBuf + start), slot->outLen - start);
        slot->outPos = slot->outLen;
    }
    return nv_sb_finish_val(&sb);
#endif
}

static nv nv_os_proc_read_exact(nv handleVal, nv countVal, nv timeoutVal) {
#ifdef _WIN32
    (void)handleVal; (void)countVal; (void)timeoutVal;
    return &nv_empty_str_val;
#else
    NvProcSlot *slot = nv_proc_get((int)nv_as_int(handleVal));
    int want = (int)nv_as_int(countVal);
    long long timeoutMs = nv_as_int(timeoutVal);
    if (!slot || want <= 0) {
        return &nv_empty_str_val;
    }
    long long deadline = timeoutMs >= 0 ? nv_now_ms() + timeoutMs : -1;
    NvSb sb;
    nv_sb_init(&sb);
    while (sb.len < want) {
        if (nv_proc_fill_buf(slot, deadline) <= 0) {
            break;
        }
        int avail = slot->outLen - slot->outPos;
        int need = want - sb.len;
        int take = avail < need ? avail : need;
        nv_sb_addn(&sb, (const char *)(slot->outBuf + slot->outPos), take);
        slot->outPos += take;
    }
    return nv_sb_finish_val(&sb);
#endif
}

static nv nv_os_proc_read_err(nv handleVal, nv maxVal, nv timeoutVal) {
#ifdef _WIN32
    (void)handleVal; (void)maxVal; (void)timeoutVal;
    return &nv_empty_str_val;
#else
    NvProcSlot *slot = nv_proc_get((int)nv_as_int(handleVal));
    int maxBytes = (int)nv_as_int(maxVal);
    long long timeoutMs = nv_as_int(timeoutVal);
    if (!slot || slot->errFd < 0 || maxBytes <= 0) {
        return &nv_empty_str_val;
    }
    long long deadline = timeoutMs >= 0 ? nv_now_ms() + timeoutMs : -1;
    if (nv_proc_poll_fd(slot->errFd, POLLIN, deadline) <= 0) {
        return &nv_empty_str_val;
    }
    int cap = maxBytes > 65536 ? 65536 : maxBytes;
    char *buf = (char *)malloc((size_t)cap);
    if (!buf) {
        nv_error("out of memory");
    }
    ssize_t got = read(slot->errFd, buf, (size_t)cap);
    if (got <= 0) {
        free(buf);
        if (got == 0) {
            close(slot->errFd);
            slot->errFd = -1;
        }
        return &nv_empty_str_val;
    }
    NvSb sb;
    nv_sb_init(&sb);
    nv_sb_addn(&sb, buf, (int)got);
    free(buf);
    return nv_sb_finish_val(&sb);
#endif
}

static nv nv_os_proc_eof(nv handleVal) {
#ifdef _WIN32
    (void)handleVal;
    return nv_bool(1);
#else
    NvProcSlot *slot = nv_proc_get((int)nv_as_int(handleVal));
    if (!slot) {
        return nv_bool(1);
    }
    return nv_bool(slot->outEof && slot->outPos >= slot->outLen);
#endif
}

static nv nv_os_proc_signal(nv handleVal, nv sigVal) {
#ifdef _WIN32
    (void)handleVal; (void)sigVal;
    return nv_bool(0);
#else
    NvProcSlot *slot = nv_proc_get((int)nv_as_int(handleVal));
    if (!slot || slot->exited || slot->pid <= 0) {
        return nv_bool(0);
    }
    return nv_bool(kill(slot->pid, (int)nv_as_int(sigVal)) == 0);
#endif
}

static nv nv_os_proc_wait(nv handleVal, nv timeoutVal) {
    nv out = nv_map_val_cap(4);
#ifdef _WIN32
    (void)handleVal; (void)timeoutVal;
    nv_map_set_static(out->m, "exited", nv_bool(1));
    nv_map_set_static(out->m, "code", nv_int(-1));
    nv_map_set_static(out->m, "signal", nv_int(0));
    nv_map_set_static(out->m, "maxRssKb", nv_int(0));
    return out;
#else
    NvProcSlot *slot = nv_proc_get((int)nv_as_int(handleVal));
    long long timeoutMs = nv_as_int(timeoutVal);
    if (!slot) {
        nv_map_set_static(out->m, "exited", nv_bool(1));
        nv_map_set_static(out->m, "code", nv_int(-1));
        nv_map_set_static(out->m, "signal", nv_int(0));
        nv_map_set_static(out->m, "maxRssKb", nv_int(0));
        return out;
    }
    if (!slot->exited) {
        int status = 0;
        struct rusage ru;
        memset(&ru, 0, sizeof(ru));
        if (timeoutMs < 0) {
            while (wait4(slot->pid, &status, 0, &ru) < 0 && errno == EINTR) {}
            nv_proc_record_status(slot, status, &ru);
        } else {
            long long deadline = nv_now_ms() + timeoutMs;
            for (;;) {
                pid_t got = wait4(slot->pid, &status, WNOHANG, &ru);
                if (got > 0) {
                    nv_proc_record_status(slot, status, &ru);
                    break;
                }
                if (got < 0) {
                    if (errno == EINTR) {
                        continue;
                    }
                    slot->exited = 1;
                    slot->exitCode = -1;
                    break;
                }
                if (nv_now_ms() >= deadline) {
                    break;
                }
                struct timespec ts;
                ts.tv_sec = 0;
                ts.tv_nsec = 5000000L;
                nanosleep(&ts, 0);
            }
        }
    }
    nv_map_set_static(out->m, "exited", nv_bool(slot->exited));
    nv_map_set_static(out->m, "code", nv_int(slot->exitCode));
    nv_map_set_static(out->m, "signal", nv_int(slot->termSig));
    nv_map_set_static(out->m, "maxRssKb", nv_int(slot->maxRssKb));
    return out;
#endif
}

static nv nv_os_proc_close(nv handleVal) {
#ifdef _WIN32
    (void)handleVal;
    return nv_bool(0);
#else
    int idx = (int)nv_as_int(handleVal);
    NvProcSlot *slot = nv_proc_get(idx);
    if (!slot) {
        return nv_bool(0);
    }
    if (slot->inFd >= 0) { close(slot->inFd); slot->inFd = -1; }
    if (slot->outFd >= 0) { close(slot->outFd); slot->outFd = -1; }
    if (slot->errFd >= 0) { close(slot->errFd); slot->errFd = -1; }
    if (!slot->exited && slot->pid > 0) {
        int status = 0;
        struct rusage ru;
        if (wait4(slot->pid, &status, WNOHANG, &ru) == 0) {
            kill(slot->pid, SIGKILL);
            while (wait4(slot->pid, &status, 0, &ru) < 0 && errno == EINTR) {}
        }
    }
    NV_STATIC_LOCK(nv_proc_mu);
    slot->inUse = 0;
    NV_STATIC_UNLOCK(nv_proc_mu);
    return nv_bool(1);
#endif
}

#endif /* NV_OS_PIPE_H */
