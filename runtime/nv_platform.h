/* nv_platform.h - system headers, feature macros and platform shims. Part of the Novus runtime; included by novus_rt.h. */
#ifndef NV_PLATFORM_H
#define NV_PLATFORM_H

/* POSIX extensions (popen, setenv, gettimeofday, nanosleep, dirent) */
#if !defined(_WIN32)
#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE 1 /* pthread_getattr_np: the garbage collector needs the stack bounds */
#endif
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE 1
#endif
#ifndef _DARWIN_C_SOURCE
#define _DARWIN_C_SOURCE 1
#endif
#ifdef __APPLE__
#include <TargetConditionals.h>
/* makecontext/swapcontext, which the virtual threads switch stacks with,
 * are hidden there without it (and _DARWIN_C_SOURCE above keeps the BSD
 * extensions that _XOPEN_SOURCE would otherwise take away) */
#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 700
#endif
#endif
#endif

#include <ctype.h>
#include <limits.h>
#include <math.h>
#include <setjmp.h>
#if defined(_WIN32) && defined(__MINGW32__) && (defined(__x86_64__) || defined(_M_X64))
/* On x86_64 MinGW-w64 (UCRT/MSVCRT), passing NULL as the frame pointer skips
 * Windows SEH RtlUnwindEx during longjmp(), avoiding 0xC0000005 crashes in
 * C++17 SEH frames and virtual-thread fibers while preserving full register restore. */
#define nv_setjmp(buf) _setjmp((buf), 0)
#elif defined(_WIN32) && defined(__MINGW32__) && (defined(__aarch64__) || defined(_M_ARM64))
#define nv_setjmp(buf) _setjmpex((buf), 0)
#else
#define nv_setjmp(buf) setjmp(buf)
#endif
#include <signal.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include <time.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <direct.h>
#include <fcntl.h>
#include <io.h>
#include <process.h>
#include <windows.h>
#define NV_GETCWD _getcwd
#define NV_CHDIR _chdir
#define NV_RMDIR _rmdir
#define NV_MKDIR(p) _mkdir(p)
#define NV_POPEN _popen
#define NV_PCLOSE _pclose
#define NV_GETPID _getpid
#else
#include <arpa/inet.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <pthread.h>
#include <sched.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#ifdef __linux__
#include <sys/syscall.h>
#endif
#define NV_GETCWD getcwd
#define NV_CHDIR chdir
#define NV_RMDIR rmdir
#define NV_MKDIR(p) mkdir(p, 0755)
#define NV_POPEN popen
#define NV_PCLOSE pclose
#define NV_GETPID getpid
#endif

#ifdef __GNUC__
#define NV_UNUSED __attribute__((unused))
#define NV_NOINLINE __attribute__((noinline))
#define NV_COLD __attribute__((cold))
#define NV_NORETURN __attribute__((noreturn))
#define NV_LIKELY(x) __builtin_expect(!!(x), 1)
#define NV_UNLIKELY(x) __builtin_expect(!!(x), 0)
#define NV_RESTRICT __restrict__
#define NV_COMPILER_BARRIER() __asm__ __volatile__("" ::: "memory")
#elif defined(_MSC_VER)
#define NV_UNUSED
#define NV_NOINLINE __declspec(noinline)
#define NV_COLD
#define NV_NORETURN __declspec(noreturn)
#define NV_LIKELY(x) (x)
#define NV_UNLIKELY(x) (x)
#define NV_RESTRICT __restrict
#define NV_COMPILER_BARRIER() ((void)0)
#else
#define NV_UNUSED
#define NV_NOINLINE
#define NV_COLD
#define NV_NORETURN
#define NV_LIKELY(x) (x)
#define NV_UNLIKELY(x) (x)
#define NV_RESTRICT
#define NV_COMPILER_BARRIER() ((void)0)
#endif

#if defined(_MSC_VER)
#define NV_ATOMIC_LOAD(p) (MemoryBarrier(), *(p))
#define NV_ATOMIC_STORE(p, v) (MemoryBarrier(), (*(p) = (v)), MemoryBarrier())
#elif defined(__GNUC__) || defined(__clang__)
#define NV_ATOMIC_LOAD(p) __atomic_load_n((p), __ATOMIC_ACQUIRE)
#define NV_ATOMIC_STORE(p, v) __atomic_store_n((p), (v), __ATOMIC_RELEASE)
#else
#define NV_ATOMIC_LOAD(p) (*(volatile typeof(*(p)) *)(p))
#define NV_ATOMIC_STORE(p, v) (*(volatile typeof(*(p)) *)(p) = (v))
#endif

/* Thread local storage. Everything a thread mutates while it runs - its
 * allocation buffers, the caches, the last error of a subsystem - lives
 * here, so threads never contend for it and never see each other's. */
#if defined(_MSC_VER)
#define NV_TLS __declspec(thread)
#elif defined(__GNUC__)
#define NV_TLS __thread
#else
#define NV_TLS _Thread_local
#endif

/* ------------------------------------------------------------------ */
/* Thread primitives                                                   */
/* ------------------------------------------------------------------ */

/* Mutexes, condition variables, the clock and the processor count: what the
 * allocator (nv_memory.h) and the scheduler (nv_threads.h) both build on. */
#ifdef _WIN32

typedef CRITICAL_SECTION NvMutexRaw;
typedef CONDITION_VARIABLE NvCondRaw;
#define NV_MUTEX_INIT(m) InitializeCriticalSection(m)
#define NV_MUTEX_LOCK(m) EnterCriticalSection(m)
#define NV_MUTEX_UNLOCK(m) LeaveCriticalSection(m)
#define NV_STATIC_MUTEX(name) static SRWLOCK name = SRWLOCK_INIT
#define NV_STATIC_LOCK(name) AcquireSRWLockExclusive(&(name))
#define NV_STATIC_UNLOCK(name) ReleaseSRWLockExclusive(&(name))
#define NV_COND_INIT(c) InitializeConditionVariable(c)
#define NV_COND_WAIT(c, m) SleepConditionVariableCS(c, m, INFINITE)
#define NV_COND_WAIT_MS(c, m, ms) SleepConditionVariableCS(c, m, (DWORD)(ms))
#define NV_COND_SIGNAL(c) WakeConditionVariable(c)
#define NV_COND_BROADCAST(c) WakeAllConditionVariable(c)
#define NV_HAVE_FIBERS 1

#else

#if (defined(__unix__) || defined(__APPLE__)) && !defined(__ANDROID__) && !(defined(__APPLE__) && defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE)
#include <ucontext.h>
#define NV_HAVE_FIBERS 1
#else
#define NV_HAVE_FIBERS 0
#endif

typedef pthread_mutex_t NvMutexRaw;
typedef pthread_cond_t NvCondRaw;
#define NV_MUTEX_INIT(m) pthread_mutex_init(m, 0)
#define NV_MUTEX_LOCK(m) pthread_mutex_lock(m)
#define NV_MUTEX_UNLOCK(m) pthread_mutex_unlock(m)
#define NV_STATIC_MUTEX(name) static pthread_mutex_t name = PTHREAD_MUTEX_INITIALIZER
#define NV_STATIC_LOCK(name) pthread_mutex_lock(&(name))
#define NV_STATIC_UNLOCK(name) pthread_mutex_unlock(&(name))
#if defined(CLOCK_MONOTONIC) && defined(_POSIX_CLOCK_SELECTION) && (_POSIX_CLOCK_SELECTION > 0)
static void nv_cond_init(NvCondRaw *c) {
    pthread_condattr_t attr;
    pthread_condattr_init(&attr);
    pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
    pthread_cond_init(c, &attr);
    pthread_condattr_destroy(&attr);
}
#define NV_COND_INIT(c) nv_cond_init(c)
#define NV_COND_CLOCK CLOCK_MONOTONIC
#else
#define NV_COND_INIT(c) pthread_cond_init(c, 0)
#ifdef CLOCK_REALTIME
#define NV_COND_CLOCK CLOCK_REALTIME
#endif
#endif
#define NV_COND_WAIT(c, m) pthread_cond_wait(c, m)
#define NV_COND_SIGNAL(c) pthread_cond_signal(c)
#define NV_COND_BROADCAST(c) pthread_cond_broadcast(c)

static void nv_cond_wait_ms(NvCondRaw *c, NvMutexRaw *m, long long ms) {
    struct timespec ts;
#if defined(NV_COND_CLOCK)
    clock_gettime(NV_COND_CLOCK, &ts);
#else
    ts.tv_sec = time(0);
    ts.tv_nsec = 0;
#endif
    ts.tv_sec += (time_t)(ms / 1000);
    ts.tv_nsec += (long)((ms % 1000) * 1000000L);
    if (ts.tv_nsec >= 1000000000L) {
        ts.tv_sec += 1;
        ts.tv_nsec -= 1000000000L;
    }
    pthread_cond_timedwait(c, m, &ts);
}
#define NV_COND_WAIT_MS(c, m, ms) nv_cond_wait_ms(c, m, ms)

#endif

static long long nv_now_ms(void) {
#ifdef _WIN32
    return (long long)GetTickCount64();
#elif defined(CLOCK_MONOTONIC)
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
#else
    return (long long)time(0) * 1000;
#endif
}

static int nv_cpu_count(void) {
#ifdef _WIN32
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    return si.dwNumberOfProcessors < 1 ? 1 : (int)si.dwNumberOfProcessors;
#elif defined(_SC_NPROCESSORS_ONLN)
    long n = sysconf(_SC_NPROCESSORS_ONLN);
    return n < 1 ? 1 : (int)n;
#else
    return 1;
#endif
}

static const char *nv_arch_cstr(void) {
#if defined(__x86_64__) || defined(_M_X64) || defined(__amd64__)
    return "x86_64";
#elif defined(__aarch64__) || defined(_M_ARM64)
    return "arm64";
#elif defined(__i386__) || defined(_M_IX86)
    return "x86";
#elif defined(__arm__) || defined(_M_ARM)
    return "arm";
#elif defined(__riscv) && (__riscv_xlen == 64)
    return "riscv64";
#elif defined(__riscv)
    return "riscv32";
#else
    return "unknown";
#endif
}

#endif /* NV_PLATFORM_H */
