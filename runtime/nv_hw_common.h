/* nv_hw_common.h - shared helpers for the hardware runtime. Part of the Novus runtime; included by nv_hardware.h. */
#ifndef NV_HW_COMMON_H
#define NV_HW_COMMON_H

#ifndef _WIN32
#include <dlfcn.h>
#include <sys/ioctl.h>
#include <sys/statvfs.h>
#endif

#if defined(__APPLE__)
#include <sys/sysctl.h>
#include <sys/mount.h>
#include <mach/mach.h>
#include <mach/mach_host.h>
#include <mach/processor_info.h>
#endif

static NV_TLS char nv_hw_err_buf[256];

static void nv_hw_clear_err(void) {
    nv_hw_err_buf[0] = 0;
}

static void nv_hw_set_err(const char *what, const char *detail) {
    if (detail && detail[0]) {
        snprintf(nv_hw_err_buf, sizeof(nv_hw_err_buf), "%s: %s", what, detail);
    } else {
        snprintf(nv_hw_err_buf, sizeof(nv_hw_err_buf), "%s", what);
    }
}

static void nv_hw_set_errno(const char *what) {
#ifdef _WIN32
    snprintf(nv_hw_err_buf, sizeof(nv_hw_err_buf), "%s: win32 error %lu", what, (unsigned long)GetLastError());
#else
    snprintf(nv_hw_err_buf, sizeof(nv_hw_err_buf), "%s: %s", what, strerror(errno));
#endif
}

static nv nv_hw_last_error(void) {
    return nv_str(nv_hw_err_buf);
}

static int nv_hw_read_small_file(const char *path, char *buf, size_t cap) {
    FILE *f = fopen(path, "rb");
    size_t n;
    if (!f) {
        if (cap > 0) {
            buf[0] = 0;
        }
        return 0;
    }
    n = fread(buf, 1, cap - 1, f);
    buf[n] = 0;
    fclose(f);
    return 1;
}

static char *nv_hw_trim(char *s) {
    size_t len;
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') {
        s++;
    }
    len = strlen(s);
    while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t' || s[len - 1] == '\r' || s[len - 1] == '\n')) {
        s[--len] = 0;
    }
    return s;
}

static int nv_hw_read_trimmed(const char *path, char *buf, size_t cap) {
    char *t;
    if (!nv_hw_read_small_file(path, buf, cap)) {
        return 0;
    }
    t = nv_hw_trim(buf);
    if (t != buf) {
        memmove(buf, t, strlen(t) + 1);
    }
    return buf[0] != 0;
}

static long long nv_hw_read_ll(const char *path, long long fallback) {
    char buf[128];
    if (!nv_hw_read_trimmed(path, buf, sizeof(buf))) {
        return fallback;
    }
    return strtoll(buf, 0, 0);
}

/* Maps an integer handle slot to a native fd/HANDLE safely across platforms. */
#define NV_HW_MAX_HANDLES 256

typedef struct NvHwHandle {
    int used;
    int kind; /* 1=fd, 2=winhandle, 3=gpio_v1_fd, 4=i2c_fd, 5=spi_fd, 6=hid_fd */
#ifdef _WIN32
    HANDLE h;
#else
    int fd;
#endif
    int extra;
    int extra2;
} NvHwHandle;

static NvHwHandle nv_hw_handles[NV_HW_MAX_HANDLES];
NV_STATIC_MUTEX(nv_hw_handle_lock);

static int nv_hw_alloc_handle(int kind) {
    int i;
    NV_STATIC_LOCK(nv_hw_handle_lock);
    for (i = 0; i < NV_HW_MAX_HANDLES; i++) {
        if (!nv_hw_handles[i].used) {
            memset(&nv_hw_handles[i], 0, sizeof(NvHwHandle));
            nv_hw_handles[i].used = 1;
            nv_hw_handles[i].kind = kind;
#ifdef _WIN32
            nv_hw_handles[i].h = INVALID_HANDLE_VALUE;
#else
            nv_hw_handles[i].fd = -1;
#endif
            NV_STATIC_UNLOCK(nv_hw_handle_lock);
            return i;
        }
    }
    NV_STATIC_UNLOCK(nv_hw_handle_lock);
    nv_hw_set_err("hardware handle table full", "");
    return -1;
}

static NvHwHandle *nv_hw_get_handle(long long id, int expected_kind) {
    NvHwHandle *hh = 0;
    if (id < 0 || id >= NV_HW_MAX_HANDLES) {
        nv_hw_set_err("invalid hardware handle", "");
        return 0;
    }
    NV_STATIC_LOCK(nv_hw_handle_lock);
    if (!nv_hw_handles[id].used) {
        NV_STATIC_UNLOCK(nv_hw_handle_lock);
        nv_hw_set_err("closed hardware handle", "");
        return 0;
    }
    if (expected_kind != 0 && nv_hw_handles[id].kind != expected_kind) {
        NV_STATIC_UNLOCK(nv_hw_handle_lock);
        nv_hw_set_err("hardware handle kind mismatch", "");
        return 0;
    }
    hh = &nv_hw_handles[id];
    NV_STATIC_UNLOCK(nv_hw_handle_lock);
    return hh;
}

static void nv_hw_free_handle(long long id) {
    if (id < 0 || id >= NV_HW_MAX_HANDLES) {
        return;
    }
    NV_STATIC_LOCK(nv_hw_handle_lock);
    nv_hw_handles[id].used = 0;
#ifdef _WIN32
    nv_hw_handles[id].h = INVALID_HANDLE_VALUE;
#else
    nv_hw_handles[id].fd = -1;
#endif
    NV_STATIC_UNLOCK(nv_hw_handle_lock);
}

#endif /* NV_HW_COMMON_H */
