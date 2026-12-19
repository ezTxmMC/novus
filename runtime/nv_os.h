/* nv_os.h - the os module. Part of the Novus runtime; included by novus_rt.h. */
#ifndef NV_OS_H
#define NV_OS_H

/* ------------------------------------------------------------------ */
/* os module                                                           */
/* ------------------------------------------------------------------ */

#include "nv_shell.h"   /* shell quoting */
#include "nv_os_stat.h" /* file times, realpath, symlinks (needs nv_path.h) */
#include "nv_os_fs.h"   /* files and directories */
#include "nv_os_proc.h" /* os.output, os.run, os.spawn */
#include "nv_os_pipe.h" /* interactive child process pipes */

static nv nv_os_set_env(nv name, nv value) {
#ifdef _WIN32
    const char *k = nv_display(name);
    const char *v = nv_display(value);
    if (!k || !k[0]) {
        return nv_bool(0);
    }
    _putenv_s(k, v);
    return nv_bool(SetEnvironmentVariableA(k, v) != 0);
#else
    return nv_bool(setenv(nv_display(name), nv_display(value), 1) == 0);
#endif
}

static nv nv_os_has_env(nv name) {
#ifdef _WIN32
    const char *k = nv_display(name);
    char probe[2];
    if (!k || !k[0]) {
        return nv_bool(0);
    }
    if (getenv(k) != 0) {
        return nv_bool(1);
    }
    SetLastError(0);
    if (GetEnvironmentVariableA(k, probe, (DWORD)sizeof(probe)) > 0) {
        return nv_bool(1);
    }
    return nv_bool(GetLastError() != ERROR_ENVVAR_NOT_FOUND);
#else
    return nv_bool(getenv(nv_display(name)) != 0);
#endif
}

static nv nv_os_unset_env(nv name) {
#ifdef _WIN32
    const char *k = nv_display(name);
    if (!k || !k[0]) {
        return nv_bool(0);
    }
    _putenv_s(k, "");
    return nv_bool(SetEnvironmentVariableA(k, NULL) != 0);
#else
    return nv_bool(unsetenv(nv_display(name)) == 0);
#endif
}

static nv nv_os_env_all(void) {
    nv out = nv_map();
#ifdef _WIN32
    LPCH env = GetEnvironmentStringsA();
    if (env) {
        LPCH p = env;
        while (*p) {
            const char *eq = strchr(p, '=');
            if (eq && eq > p) {
                nv k = nv_strn(p, (int)(eq - p));
                nv_map_set(out->m, nv_cstr(k), nv_str(eq + 1));
            }
            p += strlen(p) + 1;
        }
        FreeEnvironmentStringsA(env);
    }
#else
    extern char **environ;
    if (environ) {
        char **p;
        for (p = environ; *p; p++) {
            const char *eq = strchr(*p, '=');
            if (eq && eq > *p) {
                nv k = nv_strn(*p, (int)(eq - *p));
                nv_map_set(out->m, nv_cstr(k), nv_str(eq + 1));
            }
        }
    }
#endif
    return out;
}

static nv nv_os_time(void) { return nv_int((long long)time(0)); }

static nv nv_os_monotonic(void) {
#ifdef _WIN32
    LARGE_INTEGER f, c;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return nv_float((double)c.QuadPart / (double)f.QuadPart);
#elif defined(CLOCK_MONOTONIC)
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return nv_float((double)ts.tv_sec + (double)ts.tv_nsec / 1000000000.0);
#else
    return nv_os_clock();
#endif
}

static nv nv_os_clock(void) {
#ifdef _WIN32
    FILETIME ft;
    unsigned long long t;
    GetSystemTimeAsFileTime(&ft);
    t = ((unsigned long long)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    return nv_float((double)((long long)t - NV_WINDOWS_EPOCH_TICKS) / (double)NV_TICKS_PER_SECOND);
#else
    struct timeval tv;
    gettimeofday(&tv, 0);
    return nv_float((double)tv.tv_sec + (double)tv.tv_usec / 1000000.0);
#endif
}

static nv nv_os_sleep(nv ms) {
    long long m = nv_as_int(ms);
    if (m <= 0) {
        return nv_nil;
    }
#ifdef _WIN32
    Sleep((DWORD)(m > 0x7fffffffLL ? 0x7fffffffLL : m));
#else
    struct timespec ts, left;
    ts.tv_sec = (time_t)(m / 1000);
    ts.tv_nsec = (long)(m % 1000) * 1000000L;
    /* a collection interrupts the sleep with a signal: sleep on for the rest */
    while (nanosleep(&ts, &left) != 0 && errno == EINTR) {
        ts = left;
    }
#endif
    return nv_nil;
}

static nv nv_os_home(void) {
    const char *h = getenv("HOME");
    if (!h || !h[0]) {
        h = getenv("USERPROFILE");
    }
    return nv_path_slashes(h ? h : "");
}

/* Interrupts.
 *
 * A program that owns something worth writing out - a world, a database, an
 * open file - has to be told that it is being asked to stop, rather than
 * simply being killed. The handler only raises a flag; interrupted() reads it
 * and clears it, so the program decides when and where to act on it. */
static volatile sig_atomic_t nv_interrupt_flag = 0;

static void nv_interrupt_handler(int signal_number) {
    (void)signal_number;
    nv_interrupt_flag = 1;
}

static nv nv_os_catch_interrupt(void) {
    signal(SIGINT, nv_interrupt_handler);
#ifdef SIGTERM
    signal(SIGTERM, nv_interrupt_handler);
#endif
    return nv_nil;
}

static nv nv_os_interrupted(void) {
    int raised = nv_interrupt_flag != 0;
    nv_interrupt_flag = 0;
    return nv_bool(raised);
}

static nv nv_os_pid(void) { return nv_int((long long)NV_GETPID()); }

/* Absolute path of the currently running executable, or "" if unavailable. */
static nv nv_os_exe_path(void) {
#ifdef _WIN32
    char buf[4096];
    DWORD n = GetModuleFileNameA(0, buf, (DWORD)sizeof(buf));
    if (n > 0 && n < (DWORD)sizeof(buf)) {
        return nv_path_slashes(buf);
    }
    return &nv_empty_str_val;
#elif defined(__APPLE__)
    char buf[4096];
    uint32_t sz = (uint32_t)sizeof(buf);
    if (_NSGetExecutablePath(buf, &sz) == 0) {
        char resolved[PATH_MAX];
        if (realpath(buf, resolved)) {
            return nv_str(resolved);
        }
        return nv_str(buf);
    }
    return &nv_empty_str_val;
#else
    char buf[4096];
    ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n > 0) {
        buf[n] = 0;
        return nv_strn(buf, (int)n);
    }
    return &nv_empty_str_val;
#endif
}

#endif /* NV_OS_H */
