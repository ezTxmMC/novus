/* nv_hw_lowlevel.h - low-level OS hardware primitives (raw devices, ioctl, mmap, MMIO).
 * Part of the Novus runtime; included by nv_hardware.h. */
#ifndef NV_HW_LOWLEVEL_H
#define NV_HW_LOWLEVEL_H

/* ------------------------------------------------------------------ */
/* Raw device file descriptors                                         */
/* ------------------------------------------------------------------ */

static nv nv_hw_dev_open(nv pathVal, nv flagsVal) {
    const char *path = nv_display(pathVal);
    const char *fstr = nv_display(flagsVal);
    int id;
    NvHwHandle *hh;
    nv_hw_clear_err();
    id = nv_hw_alloc_handle(1);
    if (id < 0) {
        return nv_int(-1);
    }
    hh = &nv_hw_handles[id];
#ifdef _WIN32
    {
        DWORD access = GENERIC_READ;
        if (strcmp(fstr, "w") == 0) access = GENERIC_WRITE;
        else if (strstr(fstr, "rw") != 0) access = GENERIC_READ | GENERIC_WRITE;
        hh->h = CreateFileA(path, access, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
        if (hh->h == INVALID_HANDLE_VALUE) {
            nv_hw_set_errno("devOpen");
            nv_hw_free_handle(id);
            return nv_int(-1);
        }
    }
#else
    {
        int flags = O_RDONLY;
        if (strcmp(fstr, "w") == 0) flags = O_WRONLY;
        else if (strstr(fstr, "rw") != 0) flags = O_RDWR;
        if (strstr(fstr, "nonblock") != 0) flags |= O_NONBLOCK;
#ifdef O_SYNC
        if (strstr(fstr, "sync") != 0) flags |= O_SYNC;
#endif
#ifdef O_CLOEXEC
        flags |= O_CLOEXEC;
#endif
        hh->fd = open(path, flags);
        if (hh->fd < 0) {
            nv_hw_set_errno("devOpen");
            nv_hw_free_handle(id);
            return nv_int(-1);
        }
    }
#endif
    return nv_int(id);
}

static nv nv_hw_dev_read(nv id, nv countVal) {
    NvHwHandle *hh = nv_hw_get_handle(nv_as_int(id), 1);
    long long n = nv_as_int(countVal);
    char *buf;
    nv_hw_clear_err();
    if (!hh || n <= 0) {
        return nv_str("");
    }
    if (n > 16777216) n = 16777216;
    buf = (char *)nv_alloc_atomic((size_t)n + 1);
#ifdef _WIN32
    {
        DWORD rd = 0;
        if (!ReadFile(hh->h, buf, (DWORD)n, &rd, 0)) {
            nv_hw_set_errno("devRead");
            return nv_str("");
        }
        buf[rd] = 0;
        return nv_str_own(buf, (int)rd);
    }
#else
    {
        ssize_t rd = read(hh->fd, buf, (size_t)n);
        if (rd <= 0) {
            if (rd < 0) nv_hw_set_errno("devRead");
            return nv_str("");
        }
        buf[rd] = 0;
        return nv_str_own(buf, (int)rd);
    }
#endif
}

static nv nv_hw_dev_write(nv id, nv data) {
    NvHwHandle *hh = nv_hw_get_handle(nv_as_int(id), 1);
    int len = 0;
    const char *p = nv_bin(data, &len);
    nv_hw_clear_err();
    if (!hh) {
        return nv_int(-1);
    }
#ifdef _WIN32
    {
        DWORD wr = 0;
        if (!WriteFile(hh->h, p, (DWORD)len, &wr, 0)) {
            nv_hw_set_errno("devWrite");
            return nv_int(-1);
        }
        return nv_int((long long)wr);
    }
#else
    {
        ssize_t wr = write(hh->fd, p, (size_t)len);
        if (wr < 0) {
            nv_hw_set_errno("devWrite");
            return nv_int(-1);
        }
        return nv_int((long long)wr);
    }
#endif
}

static nv nv_hw_dev_seek(nv id, nv offsetVal, nv whenceVal) {
    NvHwHandle *hh = nv_hw_get_handle(nv_as_int(id), 1);
    long long off = nv_as_int(offsetVal);
    int w = (int)nv_as_int(whenceVal);
    nv_hw_clear_err();
    if (!hh) {
        return nv_int(-1);
    }
#ifdef _WIN32
    {
        LARGE_INTEGER li, out;
        DWORD method = FILE_BEGIN;
        if (w == 1) method = FILE_CURRENT;
        else if (w == 2) method = FILE_END;
        li.QuadPart = off;
        if (!SetFilePointerEx(hh->h, li, &out, method)) {
            nv_hw_set_errno("devSeek");
            return nv_int(-1);
        }
        return nv_int((long long)out.QuadPart);
    }
#else
    {
        int sw = SEEK_SET;
        off_t pos;
        if (w == 1) sw = SEEK_CUR;
        else if (w == 2) sw = SEEK_END;
        pos = lseek(hh->fd, (off_t)off, sw);
        if (pos < 0) {
            nv_hw_set_errno("devSeek");
            return nv_int(-1);
        }
        return nv_int((long long)pos);
    }
#endif
}

static nv nv_hw_dev_close(nv id) {
    NvHwHandle *hh = nv_hw_get_handle(nv_as_int(id), 1);
    nv_hw_clear_err();
    if (!hh) {
        return nv_bool(0);
    }
#ifdef _WIN32
    CloseHandle(hh->h);
#else
    close(hh->fd);
#endif
    nv_hw_free_handle(nv_as_int(id));
    return nv_bool(1);
}

/* ------------------------------------------------------------------ */
/* ioctl / DeviceIoControl                                             */
/* ------------------------------------------------------------------ */

static nv nv_hw_ioctl_int(nv id, nv reqVal, nv argVal) {
    NvHwHandle *hh = nv_hw_get_handle(nv_as_int(id), 0);
    nv_hw_clear_err();
    if (!hh) {
        return nv_int(-1);
    }
#ifdef _WIN32
    {
        DWORD out_bytes = 0;
        long long arg = nv_as_int(argVal);
        if (!DeviceIoControl(hh->h, (DWORD)nv_as_int(reqVal), &arg, sizeof(arg), &arg, sizeof(arg), &out_bytes, 0)) {
            nv_hw_set_errno("ioctlInt");
            return nv_int(-1);
        }
        return nv_int(arg);
    }
#else
    {
        int rc = ioctl(hh->fd, (unsigned long)nv_as_int(reqVal), (unsigned long)nv_as_int(argVal));
        if (rc < 0) {
            nv_hw_set_errno("ioctlInt");
        }
        return nv_int((long long)rc);
    }
#endif
}

static nv nv_hw_ioctl_bytes(nv id, nv reqVal, nv dataVal) {
    nv res = nv_map();
    NvHwHandle *hh = nv_hw_get_handle(nv_as_int(id), 0);
    int len = 0;
    const char *src = nv_bin(dataVal, &len);
    char *buf;
    nv_hw_clear_err();
    if (!hh) {
        nv_map_set_static(res->m, "ok", nv_bool(0));
        nv_map_set_static(res->m, "rc", nv_int(-1));
        nv_map_set_static(res->m, "data", nv_str(""));
        return res;
    }
    buf = (char *)nv_alloc_atomic((size_t)(len > 0 ? len : 1) + 1);
    if (len > 0) {
        memcpy(buf, src, (size_t)len);
    }
    buf[len] = 0;
#ifdef _WIN32
    {
        DWORD out_bytes = 0;
        BOOL ok = DeviceIoControl(hh->h, (DWORD)nv_as_int(reqVal), buf, (DWORD)len, buf, (DWORD)len, &out_bytes, 0);
        if (!ok) nv_hw_set_errno("ioctlBytes");
        nv_map_set_static(res->m, "ok", nv_bool(ok != 0));
        nv_map_set_static(res->m, "rc", nv_int(ok ? (long long)out_bytes : -1));
        nv_map_set_static(res->m, "data", nv_str_own(buf, len));
    }
#else
    {
        int rc = ioctl(hh->fd, (unsigned long)nv_as_int(reqVal), buf);
        if (rc < 0) nv_hw_set_errno("ioctlBytes");
        nv_map_set_static(res->m, "ok", nv_bool(rc >= 0));
        nv_map_set_static(res->m, "rc", nv_int((long long)rc));
        nv_map_set_static(res->m, "data", nv_str_own(buf, len));
    }
#endif
    return res;
}

/* ------------------------------------------------------------------ */
/* Managed mmap / MMIO                                                 */
/* ------------------------------------------------------------------ */

#define NV_HW_MAX_MMAPS 64

typedef struct NvHwMmap {
    int used;
    unsigned char *ptr;
    size_t length;
    int writable;
    int anon;
#ifdef _WIN32
    HANDLE hfile;
    HANDLE hmap;
#else
    int fd;
#endif
} NvHwMmap;

static NvHwMmap nv_hw_mmaps[NV_HW_MAX_MMAPS];
NV_STATIC_MUTEX(nv_hw_mmap_lock);

static NvHwMmap *nv_hw_get_mmap(long long id) {
    NvHwMmap *mm = 0;
    if (id < 0 || id >= NV_HW_MAX_MMAPS) {
        nv_hw_set_err("invalid mmap handle", "");
        return 0;
    }
    NV_STATIC_LOCK(nv_hw_mmap_lock);
    if (nv_hw_mmaps[id].used) {
        mm = &nv_hw_mmaps[id];
    }
    NV_STATIC_UNLOCK(nv_hw_mmap_lock);
    if (!mm) {
        nv_hw_set_err("invalid mmap handle", "");
    }
    return mm;
}

static void nv_hw_release_mmap_slot(int slot) {
    NV_STATIC_LOCK(nv_hw_mmap_lock);
    nv_hw_mmaps[slot].used = 0;
    NV_STATIC_UNLOCK(nv_hw_mmap_lock);
}

static nv nv_hw_mmap_open(nv pathVal, nv offsetVal, nv lengthVal, nv writableVal) {
    const char *path = nv_display(pathVal);
    long long offset = nv_as_int(offsetVal);
    long long length = nv_as_int(lengthVal);
    int writable = nv_truthy(writableVal);
    int slot = -1, i;
    nv_hw_clear_err();
    if (length <= 0 || offset < 0) {
        nv_hw_set_err("mmapOpen", "invalid offset or length");
        return nv_int(-1);
    }
    NV_STATIC_LOCK(nv_hw_mmap_lock);
    for (i = 0; i < NV_HW_MAX_MMAPS; i++) {
        if (!nv_hw_mmaps[i].used) {
            slot = i;
            nv_hw_mmaps[i].used = 1;
            break;
        }
    }
    NV_STATIC_UNLOCK(nv_hw_mmap_lock);
    if (slot < 0) {
        nv_hw_set_err("mmapOpen", "mmap table full");
        return nv_int(-1);
    }
    memset(&nv_hw_mmaps[slot], 0, sizeof(NvHwMmap));
    nv_hw_mmaps[slot].used = 1;
    nv_hw_mmaps[slot].length = (size_t)length;
    nv_hw_mmaps[slot].writable = writable;
    nv_hw_mmaps[slot].anon = (path[0] == 0);
#ifdef _WIN32
    {
        HANDLE hf = INVALID_HANDLE_VALUE;
        HANDLE hm;
        void *p;
        if (path[0] != 0) {
            hf = CreateFileA(path, writable ? (GENERIC_READ | GENERIC_WRITE) : GENERIC_READ,
                             FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
            if (hf == INVALID_HANDLE_VALUE) {
                nv_hw_set_errno("mmapOpen CreateFile");
                nv_hw_release_mmap_slot(slot);
                return nv_int(-1);
            }
        }
        hm = CreateFileMappingA(hf, 0, writable ? PAGE_READWRITE : PAGE_READONLY,
                                (DWORD)((unsigned long long)(offset + length) >> 32),
                                (DWORD)((unsigned long long)(offset + length) & 0xFFFFFFFFULL), 0);
        if (!hm) {
            nv_hw_set_errno("mmapOpen CreateFileMapping");
            if (hf != INVALID_HANDLE_VALUE) CloseHandle(hf);
            nv_hw_release_mmap_slot(slot);
            return nv_int(-1);
        }
        p = MapViewOfFile(hm, writable ? FILE_MAP_ALL_ACCESS : FILE_MAP_READ,
                          (DWORD)((unsigned long long)offset >> 32),
                          (DWORD)((unsigned long long)offset & 0xFFFFFFFFULL), (SIZE_T)length);
        if (!p) {
            nv_hw_set_errno("mmapOpen MapViewOfFile");
            CloseHandle(hm);
            if (hf != INVALID_HANDLE_VALUE) CloseHandle(hf);
            nv_hw_release_mmap_slot(slot);
            return nv_int(-1);
        }
        nv_hw_mmaps[slot].hfile = hf;
        nv_hw_mmaps[slot].hmap = hm;
        nv_hw_mmaps[slot].ptr = (unsigned char *)p;
    }
#else
    {
        int fd = -1;
        int prot = PROT_READ | (writable ? PROT_WRITE : 0);
        int flags = MAP_SHARED;
        void *p;
        if (path[0] == 0) {
            flags = MAP_PRIVATE | MAP_ANON;
        } else {
            int oflags = writable ? O_RDWR : O_RDONLY;
#ifdef O_CLOEXEC
            oflags |= O_CLOEXEC;
#endif
            fd = open(path, oflags);
            if (fd < 0) {
                nv_hw_set_errno("mmapOpen open");
                nv_hw_release_mmap_slot(slot);
                return nv_int(-1);
            }
        }
        p = mmap(0, (size_t)length, prot, flags, fd, (off_t)offset);
        if (p == MAP_FAILED) {
            nv_hw_set_errno("mmapOpen mmap");
            if (fd >= 0) close(fd);
            nv_hw_release_mmap_slot(slot);
            return nv_int(-1);
        }
        nv_hw_mmaps[slot].fd = fd;
        nv_hw_mmaps[slot].ptr = (unsigned char *)p;
    }
#endif
    return nv_int(slot);
}

static int nv_hw_mmap_in_bounds(NvHwMmap *mm, long long off, size_t len) {
    return mm != 0 && off >= 0 && (size_t)off <= mm->length && len <= mm->length - (size_t)off;
}

static nv nv_hw_mmap_read(nv id, nv offVal, nv lenVal) {
    NvHwMmap *mm = nv_hw_get_mmap(nv_as_int(id));
    long long off = nv_as_int(offVal);
    long long len = nv_as_int(lenVal);
    char *buf;
    nv_hw_clear_err();
    if (len <= 0 || !nv_hw_mmap_in_bounds(mm, off, (size_t)len)) {
        nv_hw_set_err("mmapRead", "offset/length out of bounds");
        return nv_str("");
    }
    nv_check_text_length((size_t)len);
    buf = (char *)nv_alloc_atomic((size_t)len + 1);
    memcpy(buf, mm->ptr + off, (size_t)len);
    buf[len] = 0;
    return nv_str_own(buf, (int)len);
}

static nv nv_hw_mmap_write(nv id, nv offVal, nv dataVal) {
    NvHwMmap *mm = nv_hw_get_mmap(nv_as_int(id));
    long long off = nv_as_int(offVal);
    int len = 0;
    const char *src = nv_bin(dataVal, &len);
    nv_hw_clear_err();
    if (!mm || !mm->writable || len < 0 || !nv_hw_mmap_in_bounds(mm, off, (size_t)len)) {
        nv_hw_set_err("mmapWrite", "not writable or out of bounds");
        return nv_int(-1);
    }
    memcpy(mm->ptr + off, src, (size_t)len);
    return nv_int((long long)len);
}

static nv nv_hw_mmap_read_u8(nv id, nv offVal) {
    NvHwMmap *mm = nv_hw_get_mmap(nv_as_int(id));
    long long off = nv_as_int(offVal);
    if (!nv_hw_mmap_in_bounds(mm, off, 1)) return nv_int(-1);
    return nv_int((long long)(*(volatile uint8_t *)(mm->ptr + off)));
}

static nv nv_hw_mmap_read_u16(nv id, nv offVal) {
    NvHwMmap *mm = nv_hw_get_mmap(nv_as_int(id));
    long long off = nv_as_int(offVal);
    uint16_t v;
    if (!nv_hw_mmap_in_bounds(mm, off, 2)) return nv_int(-1);
    if ((((uintptr_t)(mm->ptr + off)) & 1u) == 0) {
        v = *(volatile uint16_t *)(mm->ptr + off);
    } else {
        unsigned char tmp[2];
        tmp[0] = *(volatile unsigned char *)(mm->ptr + off);
        tmp[1] = *(volatile unsigned char *)(mm->ptr + off + 1);
        memcpy(&v, tmp, 2);
    }
    return nv_int((long long)v);
}

static nv nv_hw_mmap_read_u32(nv id, nv offVal) {
    NvHwMmap *mm = nv_hw_get_mmap(nv_as_int(id));
    long long off = nv_as_int(offVal);
    uint32_t v;
    if (!nv_hw_mmap_in_bounds(mm, off, 4)) return nv_int(-1);
    if ((((uintptr_t)(mm->ptr + off)) & 3u) == 0) {
        v = *(volatile uint32_t *)(mm->ptr + off);
    } else {
        unsigned char tmp[4];
        int i;
        for (i = 0; i < 4; i++) tmp[i] = *(volatile unsigned char *)(mm->ptr + off + i);
        memcpy(&v, tmp, 4);
    }
    return nv_int((long long)v);
}

static nv nv_hw_mmap_read_u64(nv id, nv offVal) {
    NvHwMmap *mm = nv_hw_get_mmap(nv_as_int(id));
    long long off = nv_as_int(offVal);
    uint64_t v;
    if (!nv_hw_mmap_in_bounds(mm, off, 8)) return nv_int(-1);
    if ((((uintptr_t)(mm->ptr + off)) & 7u) == 0) {
        v = *(volatile uint64_t *)(mm->ptr + off);
    } else {
        unsigned char tmp[8];
        int i;
        for (i = 0; i < 8; i++) tmp[i] = *(volatile unsigned char *)(mm->ptr + off + i);
        memcpy(&v, tmp, 8);
    }
    return nv_int((long long)v);
}

static nv nv_hw_mmap_write_u8(nv id, nv offVal, nv val) {
    NvHwMmap *mm = nv_hw_get_mmap(nv_as_int(id));
    long long off = nv_as_int(offVal);
    if (!mm || !mm->writable || !nv_hw_mmap_in_bounds(mm, off, 1)) return nv_bool(0);
    *(volatile uint8_t *)(mm->ptr + off) = (uint8_t)nv_as_int(val);
    return nv_bool(1);
}

static nv nv_hw_mmap_write_u16(nv id, nv offVal, nv val) {
    NvHwMmap *mm = nv_hw_get_mmap(nv_as_int(id));
    long long off = nv_as_int(offVal);
    uint16_t v = (uint16_t)nv_as_int(val);
    if (!mm || !mm->writable || !nv_hw_mmap_in_bounds(mm, off, 2)) return nv_bool(0);
    if ((((uintptr_t)(mm->ptr + off)) & 1u) == 0) {
        *(volatile uint16_t *)(mm->ptr + off) = v;
    } else {
        unsigned char tmp[2];
        memcpy(tmp, &v, 2);
        *(volatile unsigned char *)(mm->ptr + off) = tmp[0];
        *(volatile unsigned char *)(mm->ptr + off + 1) = tmp[1];
    }
    return nv_bool(1);
}

static nv nv_hw_mmap_write_u32(nv id, nv offVal, nv val) {
    NvHwMmap *mm = nv_hw_get_mmap(nv_as_int(id));
    long long off = nv_as_int(offVal);
    uint32_t v = (uint32_t)nv_as_int(val);
    if (!mm || !mm->writable || !nv_hw_mmap_in_bounds(mm, off, 4)) return nv_bool(0);
    if ((((uintptr_t)(mm->ptr + off)) & 3u) == 0) {
        *(volatile uint32_t *)(mm->ptr + off) = v;
    } else {
        unsigned char tmp[4];
        int i;
        memcpy(tmp, &v, 4);
        for (i = 0; i < 4; i++) *(volatile unsigned char *)(mm->ptr + off + i) = tmp[i];
    }
    return nv_bool(1);
}

static nv nv_hw_mmap_write_u64(nv id, nv offVal, nv val) {
    NvHwMmap *mm = nv_hw_get_mmap(nv_as_int(id));
    long long off = nv_as_int(offVal);
    uint64_t v = (uint64_t)nv_as_int(val);
    if (!mm || !mm->writable || !nv_hw_mmap_in_bounds(mm, off, 8)) return nv_bool(0);
    if ((((uintptr_t)(mm->ptr + off)) & 7u) == 0) {
        *(volatile uint64_t *)(mm->ptr + off) = v;
    } else {
        unsigned char tmp[8];
        int i;
        memcpy(tmp, &v, 8);
        for (i = 0; i < 8; i++) *(volatile unsigned char *)(mm->ptr + off + i) = tmp[i];
    }
    return nv_bool(1);
}

static nv nv_hw_mmap_sync(nv id) {
    NvHwMmap *mm = nv_hw_get_mmap(nv_as_int(id));
    nv_hw_clear_err();
    if (!mm) return nv_bool(0);
#ifdef _WIN32
    return nv_bool(FlushViewOfFile(mm->ptr, mm->length) != 0);
#else
    return nv_bool(msync(mm->ptr, mm->length, MS_SYNC) == 0);
#endif
}

static nv nv_hw_mmap_close(nv id) {
    long long slot = nv_as_int(id);
    NvHwMmap *mm = nv_hw_get_mmap(slot);
    nv_hw_clear_err();
    if (!mm) return nv_bool(0);
#ifdef _WIN32
    UnmapViewOfFile(mm->ptr);
    if (mm->hmap) CloseHandle(mm->hmap);
    if (mm->hfile != INVALID_HANDLE_VALUE) CloseHandle(mm->hfile);
#else
    munmap(mm->ptr, mm->length);
    if (mm->fd >= 0) close(mm->fd);
#endif
    NV_STATIC_LOCK(nv_hw_mmap_lock);
    mm->used = 0;
    NV_STATIC_UNLOCK(nv_hw_mmap_lock);
    return nv_bool(1);
}

#endif /* NV_HW_LOWLEVEL_H */
