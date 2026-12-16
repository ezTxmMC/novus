/* nv_hw_sys.h - system hardware telemetry (CPU, RAM, GPUs, disks, battery, thermals, displays, NICs).
 * Part of the Novus runtime; included by nv_hardware.h. */
#ifndef NV_HW_SYS_H
#define NV_HW_SYS_H

#if !defined(_WIN32) && !defined(__ANDROID__)
#include <ifaddrs.h>
#include <net/if.h>
#endif

static nv nv_hw_arch(void) {
    return nv_str(nv_arch_cstr());
}

static nv nv_hw_endian(void) {
    unsigned short x = 1;
    return nv_str(*((unsigned char *)&x) == 1 ? "little" : "big");
}

static nv nv_hw_page_size(void) {
#ifdef _WIN32
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    return nv_int((long long)si.dwPageSize);
#elif defined(_SC_PAGESIZE)
    long p = sysconf(_SC_PAGESIZE);
    return nv_int(p > 0 ? (long long)p : 4096LL);
#else
    return nv_int(4096LL);
#endif
}

static nv nv_hw_hostname(void) {
    char buf[256];
    memset(buf, 0, sizeof(buf));
#ifdef _WIN32
    DWORD len = (DWORD)sizeof(buf);
    if (GetComputerNameA(buf, &len)) {
        return nv_str(buf);
    }
    return nv_str("unknown");
#else
    if (gethostname(buf, sizeof(buf) - 1) == 0) {
        buf[sizeof(buf) - 1] = 0;
        return nv_str(buf);
    }
    return nv_str("unknown");
#endif
}

static nv nv_hw_uptime(void) {
#ifdef _WIN32
    return nv_float((double)GetTickCount64() / 1000.0);
#elif defined(__linux__)
    char buf[128];
    if (nv_hw_read_small_file("/proc/uptime", buf, sizeof(buf))) {
        double up = 0.0;
        if (sscanf(buf, "%lf", &up) == 1) {
            return nv_float(up);
        }
    }
    return nv_float(0.0);
#elif defined(__APPLE__)
    struct timeval boottime;
    size_t len = sizeof(boottime);
    int mib[2] = {CTL_KERN, KERN_BOOTTIME};
    if (sysctl(mib, 2, &boottime, &len, 0, 0) == 0) {
        struct timeval now;
        gettimeofday(&now, 0);
        return nv_float((double)(now.tv_sec - boottime.tv_sec) + (double)(now.tv_usec - boottime.tv_usec) / 1000000.0);
    }
    return nv_float(0.0);
#else
    return nv_float(0.0);
#endif
}

/* CPU usage snapshot helper (total ticks, idle ticks). */
static int nv_hw_cpu_ticks(unsigned long long *total_out, unsigned long long *idle_out) {
#ifdef _WIN32
    FILETIME idle, kernel, user;
    if (!GetSystemTimes(&idle, &kernel, &user)) {
        return 0;
    }
    {
        unsigned long long i = ((unsigned long long)idle.dwHighDateTime << 32) | idle.dwLowDateTime;
        unsigned long long k = ((unsigned long long)kernel.dwHighDateTime << 32) | kernel.dwLowDateTime;
        unsigned long long u = ((unsigned long long)user.dwHighDateTime << 32) | user.dwLowDateTime;
        *idle_out = i;
        *total_out = k + u;
        return 1;
    }
#elif defined(__linux__)
    char buf[512];
    if (!nv_hw_read_small_file("/proc/stat", buf, sizeof(buf))) {
        return 0;
    }
    {
        unsigned long long user = 0, nice = 0, sys = 0, idle = 0, iowait = 0, irq = 0, softirq = 0, steal = 0;
        if (sscanf(buf, "cpu %llu %llu %llu %llu %llu %llu %llu %llu",
                   &user, &nice, &sys, &idle, &iowait, &irq, &softirq, &steal) < 4) {
            return 0;
        }
        *idle_out = idle + iowait;
        *total_out = user + nice + sys + idle + iowait + irq + softirq + steal;
        return 1;
    }
#elif defined(__APPLE__)
    host_cpu_load_info_data_t info;
    mach_msg_type_number_t count = HOST_CPU_LOAD_INFO_COUNT;
    if (host_statistics(mach_host_self(), HOST_CPU_LOAD_INFO, (host_info_t)&info, &count) != KERN_SUCCESS) {
        return 0;
    }
    *idle_out = (unsigned long long)info.cpu_ticks[CPU_STATE_IDLE];
    *total_out = (unsigned long long)info.cpu_ticks[CPU_STATE_USER] +
                 (unsigned long long)info.cpu_ticks[CPU_STATE_SYSTEM] +
                 (unsigned long long)info.cpu_ticks[CPU_STATE_IDLE] +
                 (unsigned long long)info.cpu_ticks[CPU_STATE_NICE];
    return 1;
#else
    (void)total_out;
    (void)idle_out;
    return 0;
#endif
}

static nv nv_hw_cpu_usage(nv sampleMs) {
    long long ms = nv_as_int(sampleMs);
    unsigned long long t1 = 0, i1 = 0, t2 = 0, i2 = 0;
    if (ms < 10) {
        ms = 10;
    }
    if (ms > 5000) {
        ms = 5000;
    }
    if (!nv_hw_cpu_ticks(&t1, &i1)) {
        return nv_float(0.0);
    }
    nv_os_sleep(nv_int(ms));
    if (!nv_hw_cpu_ticks(&t2, &i2) || t2 <= t1) {
        return nv_float(0.0);
    }
    {
        unsigned long long dt = t2 - t1;
        unsigned long long di = (i2 >= i1) ? (i2 - i1) : 0;
        double pct = 100.0 * (double)(dt > di ? dt - di : 0) / (double)dt;
        return nv_float(pct);
    }
}

static nv nv_hw_cpu(void) {
    nv m = nv_map();
    char model[256] = "unknown";
    char vendor[128] = "unknown";
    int cores = nv_cpu_count();
    int physical = cores;
    double freq_mhz = 0.0;
    double l1 = 0.0, l5 = 0.0, l15 = 0.0;

#ifdef _WIN32
    {
        HKEY hkey;
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", 0, KEY_READ, &hkey) == ERROR_SUCCESS) {
            DWORD sz = sizeof(model);
            RegQueryValueExA(hkey, "ProcessorNameString", 0, 0, (LPBYTE)model, &sz);
            sz = sizeof(vendor);
            RegQueryValueExA(hkey, "VendorIdentifier", 0, 0, (LPBYTE)vendor, &sz);
            {
                DWORD mhz = 0;
                sz = sizeof(mhz);
                if (RegQueryValueExA(hkey, "~MHz", 0, 0, (LPBYTE)&mhz, &sz) == ERROR_SUCCESS) {
                    freq_mhz = (double)mhz;
                }
            }
            RegCloseKey(hkey);
        }
    }
#elif defined(__linux__)
    {
        FILE *f = fopen("/proc/cpuinfo", "rb");
        if (f) {
            char line[512];
            int cpu_cores_val = 0;
            while (fgets(line, sizeof(line), f)) {
                char *colon = strchr(line, ':');
                if (!colon) {
                    continue;
                }
                *colon = 0;
                {
                    char *k = nv_hw_trim(line);
                    char *v = nv_hw_trim(colon + 1);
                    if ((strcmp(k, "model name") == 0 || strcmp(k, "Hardware") == 0 || strcmp(k, "Processor") == 0) && strcmp(model, "unknown") == 0 && v[0]) {
                        snprintf(model, sizeof(model), "%s", v);
                    } else if ((strcmp(k, "vendor_id") == 0 || strcmp(k, "CPU implementer") == 0) && strcmp(vendor, "unknown") == 0 && v[0]) {
                        snprintf(vendor, sizeof(vendor), "%s", v);
                    } else if (strcmp(k, "cpu MHz") == 0 && freq_mhz <= 0.0) {
                        freq_mhz = atof(v);
                    } else if (strcmp(k, "cpu cores") == 0 && cpu_cores_val == 0) {
                        cpu_cores_val = atoi(v);
                    }
                }
            }
            fclose(f);
            if (cpu_cores_val > 0 && cpu_cores_val <= cores) {
                physical = cpu_cores_val;
            }
        }
        if (freq_mhz <= 0.0) {
            long long khz = nv_hw_read_ll("/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq", 0);
            if (khz <= 0) {
                khz = nv_hw_read_ll("/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_max_freq", 0);
            }
            if (khz > 0) {
                freq_mhz = (double)khz / 1000.0;
            }
        }
        {
            char lbuf[128];
            if (nv_hw_read_small_file("/proc/loadavg", lbuf, sizeof(lbuf))) {
                sscanf(lbuf, "%lf %lf %lf", &l1, &l5, &l15);
            }
        }
    }
#elif defined(__APPLE__)
    {
        size_t sz = sizeof(model);
        if (sysctlbyname("machdep.cpu.brand_string", model, &sz, 0, 0) != 0) {
            sz = sizeof(model);
            sysctlbyname("hw.model", model, &sz, 0, 0);
        }
        sz = sizeof(vendor);
        if (sysctlbyname("machdep.cpu.vendor", vendor, &sz, 0, 0) != 0) {
            snprintf(vendor, sizeof(vendor), "Apple");
        }
        {
            int phys = 0;
            sz = sizeof(phys);
            if (sysctlbyname("hw.physicalcpu", &phys, &sz, 0, 0) == 0 && phys > 0) {
                physical = phys;
            }
        }
        {
            uint64_t hz = 0;
            sz = sizeof(hz);
            if (sysctlbyname("hw.cpufrequency", &hz, &sz, 0, 0) == 0 && hz > 0) {
                freq_mhz = (double)hz / 1000000.0;
            }
        }
        {
            double avg[3] = {0.0, 0.0, 0.0};
            if (getloadavg(avg, 3) == 3) {
                l1 = avg[0];
                l5 = avg[1];
                l15 = avg[2];
            }
        }
    }
#endif

    nv_map_set_static(m->m, "model", nv_str(nv_hw_trim(model)));
    nv_map_set_static(m->m, "vendor", nv_str(nv_hw_trim(vendor)));
    nv_map_set_static(m->m, "arch", nv_str(nv_arch_cstr()));
    nv_map_set_static(m->m, "cores", nv_int(cores));
    nv_map_set_static(m->m, "physicalCores", nv_int(physical));
    nv_map_set_static(m->m, "freqMHz", nv_float(freq_mhz));
    nv_map_set_static(m->m, "load1", nv_float(l1));
    nv_map_set_static(m->m, "load5", nv_float(l5));
    nv_map_set_static(m->m, "load15", nv_float(l15));
    return m;
}

static nv nv_hw_memory(void) {
    nv m = nv_map();
    long long total = 0, free_mem = 0, avail = 0, used = 0;
    long long swap_total = 0, swap_free = 0, swap_used = 0;

#ifdef _WIN32
    {
        MEMORYSTATUSEX st;
        st.dwLength = sizeof(st);
        if (GlobalMemoryStatusEx(&st)) {
            total = (long long)st.ullTotalPhys;
            avail = (long long)st.ullAvailPhys;
            free_mem = avail;
            used = total > avail ? total - avail : 0;
            swap_total = (long long)(st.ullTotalPageFile > st.ullTotalPhys ? st.ullTotalPageFile - st.ullTotalPhys : 0);
            swap_free = (long long)(st.ullAvailPageFile > st.ullAvailPhys ? st.ullAvailPageFile - st.ullAvailPhys : 0);
            swap_used = swap_total > swap_free ? swap_total - swap_free : 0;
        }
    }
#elif defined(__linux__)
    {
        FILE *f = fopen("/proc/meminfo", "rb");
        if (f) {
            char line[256];
            long long buffers = 0, cached = 0;
            while (fgets(line, sizeof(line), f)) {
                unsigned long long kb = 0;
                if (sscanf(line, "MemTotal: %llu kB", &kb) == 1) {
                    total = (long long)kb * 1024LL;
                } else if (sscanf(line, "MemFree: %llu kB", &kb) == 1) {
                    free_mem = (long long)kb * 1024LL;
                } else if (sscanf(line, "MemAvailable: %llu kB", &kb) == 1) {
                    avail = (long long)kb * 1024LL;
                } else if (sscanf(line, "Buffers: %llu kB", &kb) == 1) {
                    buffers = (long long)kb * 1024LL;
                } else if (sscanf(line, "Cached: %llu kB", &kb) == 1) {
                    cached = (long long)kb * 1024LL;
                } else if (sscanf(line, "SwapTotal: %llu kB", &kb) == 1) {
                    swap_total = (long long)kb * 1024LL;
                } else if (sscanf(line, "SwapFree: %llu kB", &kb) == 1) {
                    swap_free = (long long)kb * 1024LL;
                }
            }
            fclose(f);
            if (avail == 0 && total > 0) {
                avail = free_mem + buffers + cached;
            }
            used = total > avail ? total - avail : 0;
            swap_used = swap_total > swap_free ? swap_total - swap_free : 0;
        }
    }
#elif defined(__APPLE__)
    {
        uint64_t memsize = 0;
        size_t sz = sizeof(memsize);
        if (sysctlbyname("hw.memsize", &memsize, &sz, 0, 0) == 0) {
            total = (long long)memsize;
        }
        {
            vm_size_t page_size = 4096;
            vm_statistics64_data_t vm;
            mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
            host_page_size(mach_host_self(), &page_size);
            if (host_statistics64(mach_host_self(), HOST_VM_INFO64, (host_info64_t)&vm, &count) == KERN_SUCCESS) {
                free_mem = (long long)vm.free_count * (long long)page_size;
                avail = (long long)(vm.free_count + vm.inactive_count) * (long long)page_size;
                used = total > avail ? total - avail : 0;
            }
        }
        {
            struct xsw_usage xsw;
            sz = sizeof(xsw);
            if (sysctlbyname("vm.swapusage", &xsw, &sz, 0, 0) == 0) {
                swap_total = (long long)xsw.xsu_total;
                swap_used = (long long)xsw.xsu_used;
                swap_free = (long long)xsw.xsu_avail;
            }
        }
    }
#endif

    nv_map_set_static(m->m, "total", nv_int(total));
    nv_map_set_static(m->m, "free", nv_int(free_mem));
    nv_map_set_static(m->m, "available", nv_int(avail));
    nv_map_set_static(m->m, "used", nv_int(used));
    nv_map_set_static(m->m, "swapTotal", nv_int(swap_total));
    nv_map_set_static(m->m, "swapFree", nv_int(swap_free));
    nv_map_set_static(m->m, "swapUsed", nv_int(swap_used));
    nv_map_set_static(m->m, "usedPercent", nv_float(total > 0 ? (100.0 * (double)used / (double)total) : 0.0));
    return m;
}

static nv nv_hw_disks(void) {
    nv list = nv_arr();
#ifdef _WIN32
    {
        char drives[512];
        DWORD len = GetLogicalDriveStringsA(sizeof(drives) - 1, drives);
        char *p = drives;
        while (len > 0 && *p) {
            ULARGE_INTEGER avail, total, freeb;
            if (GetDiskFreeSpaceExA(p, &avail, &total, &freeb)) {
                char fs[64] = "";
                nv d = nv_map();
                long long t = (long long)total.QuadPart;
                long long a = (long long)avail.QuadPart;
                long long u = t > a ? t - a : 0;
                GetVolumeInformationA(p, 0, 0, 0, 0, 0, fs, sizeof(fs));
                nv_map_set_static(d->m, "device", nv_str(p));
                nv_map_set_static(d->m, "mount", nv_str(p));
                nv_map_set_static(d->m, "fsType", nv_str(fs));
                nv_map_set_static(d->m, "total", nv_int(t));
                nv_map_set_static(d->m, "free", nv_int((long long)freeb.QuadPart));
                nv_map_set_static(d->m, "available", nv_int(a));
                nv_map_set_static(d->m, "used", nv_int(u));
                nv_map_set_static(d->m, "usedPercent", nv_float(t > 0 ? 100.0 * (double)u / (double)t : 0.0));
                nv_arr_push(list->a, d);
            }
            p += strlen(p) + 1;
        }
    }
#elif defined(__linux__)
    {
        FILE *f = fopen("/proc/mounts", "rb");
        if (f) {
            char line[1024];
            while (fgets(line, sizeof(line), f)) {
                char dev[256], mnt[256], fstype[64];
                if (sscanf(line, "%255s %255s %63s", dev, mnt, fstype) == 3) {
                    struct statvfs st;
                    if (dev[0] != '/' && strcmp(fstype, "tmpfs") != 0 && strcmp(fstype, "zfs") != 0) {
                        continue;
                    }
                    if (statvfs(mnt, &st) == 0 && st.f_blocks > 0) {
                        long long fr = (long long)(st.f_frsize ? st.f_frsize : st.f_bsize);
                        long long t = (long long)st.f_blocks * fr;
                        long long frb = (long long)st.f_bfree * fr;
                        long long av = (long long)st.f_bavail * fr;
                        long long u = t > frb ? t - frb : 0;
                        nv d = nv_map();
                        nv_map_set_static(d->m, "device", nv_str(dev));
                        nv_map_set_static(d->m, "mount", nv_str(mnt));
                        nv_map_set_static(d->m, "fsType", nv_str(fstype));
                        nv_map_set_static(d->m, "total", nv_int(t));
                        nv_map_set_static(d->m, "free", nv_int(frb));
                        nv_map_set_static(d->m, "available", nv_int(av));
                        nv_map_set_static(d->m, "used", nv_int(u));
                        nv_map_set_static(d->m, "usedPercent", nv_float(t > 0 ? 100.0 * (double)u / (double)t : 0.0));
                        nv_arr_push(list->a, d);
                    }
                }
            }
            fclose(f);
        }
    }
#elif defined(__APPLE__)
    {
        int count = getfsstat(0, 0, MNT_NOWAIT);
        if (count > 0) {
            struct statfs *buf = (struct statfs *)malloc(sizeof(struct statfs) * (size_t)count);
            if (buf) {
                int n = getfsstat(buf, (int)(sizeof(struct statfs) * (size_t)count), MNT_NOWAIT);
                int i;
                for (i = 0; i < n; i++) {
                    long long bs = (long long)buf[i].f_bsize;
                    long long t = (long long)buf[i].f_blocks * bs;
                    long long fr = (long long)buf[i].f_bfree * bs;
                    long long av = (long long)buf[i].f_bavail * bs;
                    long long u = t > fr ? t - fr : 0;
                    nv d = nv_map();
                    if (t <= 0) {
                        continue;
                    }
                    nv_map_set_static(d->m, "device", nv_str(buf[i].f_mntfromname));
                    nv_map_set_static(d->m, "mount", nv_str(buf[i].f_mntonname));
                    nv_map_set_static(d->m, "fsType", nv_str(buf[i].f_fstypename));
                    nv_map_set_static(d->m, "total", nv_int(t));
                    nv_map_set_static(d->m, "free", nv_int(fr));
                    nv_map_set_static(d->m, "available", nv_int(av));
                    nv_map_set_static(d->m, "used", nv_int(u));
                    nv_map_set_static(d->m, "usedPercent", nv_float(t > 0 ? 100.0 * (double)u / (double)t : 0.0));
                    nv_arr_push(list->a, d);
                }
                free(buf);
            }
        }
    }
#endif
    return list;
}

static const char *nv_hw_pci_vendor_name(const char *vid) {
    if (strcmp(vid, "0x10de") == 0) return "NVIDIA";
    if (strcmp(vid, "0x1002") == 0) return "AMD";
    if (strcmp(vid, "0x8086") == 0) return "Intel";
    if (strcmp(vid, "0x106b") == 0) return "Apple";
    if (strcmp(vid, "0x1414") == 0) return "Microsoft";
    if (strcmp(vid, "0x1af4") == 0 || strcmp(vid, "0x1234") == 0) return "VirtIO/QEMU";
    if (strcmp(vid, "0x15ad") == 0) return "VMware";
    return "Unknown";
}

static nv nv_hw_gpus(void) {
    nv list = nv_arr();
#ifdef _WIN32
    {
        DISPLAY_DEVICEA dd;
        DWORD i = 0;
        memset(&dd, 0, sizeof(dd));
        dd.cb = sizeof(dd);
        while (EnumDisplayDevicesA(0, i, &dd, 0)) {
            if (dd.DeviceString[0]) {
                nv g = nv_map();
                nv_map_set_static(g->m, "name", nv_str(dd.DeviceString));
                nv_map_set_static(g->m, "vendor", nv_str(""));
                nv_map_set_static(g->m, "vendorId", nv_str(""));
                nv_map_set_static(g->m, "deviceId", nv_str(dd.DeviceID));
                nv_map_set_static(g->m, "driver", nv_str(dd.DeviceName));
                nv_map_set_static(g->m, "vramBytes", nv_int(0));
                nv_arr_push(list->a, g);
            }
            i++;
            memset(&dd, 0, sizeof(dd));
            dd.cb = sizeof(dd);
        }
    }
#elif defined(__linux__)
    {
        DIR *dir = opendir("/sys/class/drm");
        if (dir) {
            struct dirent *ent;
            while ((ent = readdir(dir)) != 0) {
                char p[512], vid[64] = "", did[64] = "", drv[128] = "", uev[1024] = "";
                long long vram = 0;
                if (strncmp(ent->d_name, "card", 4) != 0 || strchr(ent->d_name, '-') != 0) {
                    continue;
                }
                snprintf(p, sizeof(p), "/sys/class/drm/%s/device/vendor", ent->d_name);
                if (!nv_hw_read_trimmed(p, vid, sizeof(vid))) {
                    continue;
                }
                snprintf(p, sizeof(p), "/sys/class/drm/%s/device/device", ent->d_name);
                nv_hw_read_trimmed(p, did, sizeof(did));
                snprintf(p, sizeof(p), "/sys/class/drm/%s/device/mem_info_vram_total", ent->d_name);
                vram = nv_hw_read_ll(p, 0);
                snprintf(p, sizeof(p), "/sys/class/drm/%s/device/uevent", ent->d_name);
                if (nv_hw_read_small_file(p, uev, sizeof(uev))) {
                    char *dp = strstr(uev, "DRIVER=");
                    if (dp) {
                        char *nl = strchr(dp + 7, '\n');
                        size_t dlen = nl ? (size_t)(nl - (dp + 7)) : strlen(dp + 7);
                        if (dlen >= sizeof(drv)) dlen = sizeof(drv) - 1;
                        memcpy(drv, dp + 7, dlen);
                        drv[dlen] = 0;
                    }
                }
                {
                    nv g = nv_map();
                    char name[256];
                    snprintf(name, sizeof(name), "%s GPU (%s:%s)", nv_hw_pci_vendor_name(vid), vid, did);
                    nv_map_set_static(g->m, "name", nv_str(name));
                    nv_map_set_static(g->m, "vendor", nv_str(nv_hw_pci_vendor_name(vid)));
                    nv_map_set_static(g->m, "vendorId", nv_str(vid));
                    nv_map_set_static(g->m, "deviceId", nv_str(did));
                    nv_map_set_static(g->m, "driver", nv_str(drv));
                    nv_map_set_static(g->m, "vramBytes", nv_int(vram));
                    nv_arr_push(list->a, g);
                }
            }
            closedir(dir);
        }
    }
#elif defined(__APPLE__)
    {
        nv g = nv_map();
        char model[128] = "Apple GPU";
        size_t sz = sizeof(model);
        sysctlbyname("hw.model", model, &sz, 0, 0);
        nv_map_set_static(g->m, "name", nv_str(model));
        nv_map_set_static(g->m, "vendor", nv_str("Apple"));
        nv_map_set_static(g->m, "vendorId", nv_str("0x106b"));
        nv_map_set_static(g->m, "deviceId", nv_str(""));
        nv_map_set_static(g->m, "driver", nv_str("Metal"));
        nv_map_set_static(g->m, "vramBytes", nv_int(0));
        nv_arr_push(list->a, g);
    }
#endif
    return list;
}

static nv nv_hw_battery(void) {
    nv m = nv_map();
    int present = 0;
    int charging = 0;
    char status[64] = "unknown";
    double percent = -1.0;
    long long voltage_mv = 0, current_ma = 0, power_mw = 0, cycles = 0;

#ifdef _WIN32
    {
        SYSTEM_POWER_STATUS sps;
        if (GetSystemPowerStatus(&sps)) {
            present = (sps.BatteryFlag != 128 && sps.BatteryFlag != 255);
            charging = (sps.ACLineStatus == 1) || ((sps.BatteryFlag & 8) != 0);
            if (sps.BatteryLifePercent <= 100) {
                percent = (double)sps.BatteryLifePercent;
            }
            snprintf(status, sizeof(status), "%s", !present ? "none" : (charging ? "charging" : "discharging"));
        }
    }
#elif defined(__linux__)
    {
        DIR *dir = opendir("/sys/class/power_supply");
        if (dir) {
            struct dirent *ent;
            while ((ent = readdir(dir)) != 0) {
                char p[512], typ[64] = "";
                if (ent->d_name[0] == '.') {
                    continue;
                }
                snprintf(p, sizeof(p), "/sys/class/power_supply/%s/type", ent->d_name);
                if (!nv_hw_read_trimmed(p, typ, sizeof(typ)) || strcmp(typ, "Battery") != 0) {
                    continue;
                }
                present = 1;
                snprintf(p, sizeof(p), "/sys/class/power_supply/%s/capacity", ent->d_name);
                percent = (double)nv_hw_read_ll(p, -1);
                snprintf(p, sizeof(p), "/sys/class/power_supply/%s/status", ent->d_name);
                if (nv_hw_read_trimmed(p, status, sizeof(status))) {
                    charging = (strcmp(status, "Charging") == 0 || strcmp(status, "Full") == 0);
                }
                snprintf(p, sizeof(p), "/sys/class/power_supply/%s/voltage_now", ent->d_name);
                voltage_mv = nv_hw_read_ll(p, 0) / 1000LL;
                snprintf(p, sizeof(p), "/sys/class/power_supply/%s/current_now", ent->d_name);
                current_ma = nv_hw_read_ll(p, 0) / 1000LL;
                snprintf(p, sizeof(p), "/sys/class/power_supply/%s/power_now", ent->d_name);
                power_mw = nv_hw_read_ll(p, 0) / 1000LL;
                snprintf(p, sizeof(p), "/sys/class/power_supply/%s/cycle_count", ent->d_name);
                cycles = nv_hw_read_ll(p, 0);
                break;
            }
            closedir(dir);
        }
    }
#endif

    nv_map_set_static(m->m, "present", nv_bool(present));
    nv_map_set_static(m->m, "charging", nv_bool(charging));
    nv_map_set_static(m->m, "status", nv_str(status));
    nv_map_set_static(m->m, "percent", nv_float(percent));
    nv_map_set_static(m->m, "voltageMv", nv_int(voltage_mv));
    nv_map_set_static(m->m, "currentMa", nv_int(current_ma));
    nv_map_set_static(m->m, "powerMw", nv_int(power_mw));
    nv_map_set_static(m->m, "cycleCount", nv_int(cycles));
    return m;
}

static nv nv_hw_temperatures(void) {
    nv list = nv_arr();
#ifdef __linux__
    {
        DIR *dir = opendir("/sys/class/thermal");
        if (dir) {
            struct dirent *ent;
            while ((ent = readdir(dir)) != 0) {
                char p[512], label[128] = "";
                long long mc;
                if (strncmp(ent->d_name, "thermal_zone", 12) != 0) {
                    continue;
                }
                snprintf(p, sizeof(p), "/sys/class/thermal/%s/temp", ent->d_name);
                mc = nv_hw_read_ll(p, -999999);
                if (mc == -999999) {
                    continue;
                }
                snprintf(p, sizeof(p), "/sys/class/thermal/%s/type", ent->d_name);
                nv_hw_read_trimmed(p, label, sizeof(label));
                {
                    nv t = nv_map();
                    nv_map_set_static(t->m, "name", nv_str(ent->d_name));
                    nv_map_set_static(t->m, "label", nv_str(label[0] ? label : ent->d_name));
                    nv_map_set_static(t->m, "celsius", nv_float((double)mc / 1000.0));
                    nv_arr_push(list->a, t);
                }
            }
            closedir(dir);
        }
    }
    {
        DIR *dir = opendir("/sys/class/hwmon");
        if (dir) {
            struct dirent *ent;
            while ((ent = readdir(dir)) != 0) {
                char hname[128] = "";
                char base[300];
                int idx;
                if (strncmp(ent->d_name, "hwmon", 5) != 0) {
                    continue;
                }
                snprintf(base, sizeof(base), "/sys/class/hwmon/%s", ent->d_name);
                {
                    char np[384];
                    snprintf(np, sizeof(np), "%s/name", base);
                    nv_hw_read_trimmed(np, hname, sizeof(hname));
                }
                for (idx = 1; idx <= 16; idx++) {
                    char tp[384], lp[384], label[128] = "";
                    long long mc;
                    snprintf(tp, sizeof(tp), "%s/temp%d_input", base, idx);
                    mc = nv_hw_read_ll(tp, -999999);
                    if (mc == -999999) {
                        continue;
                    }
                    snprintf(lp, sizeof(lp), "%s/temp%d_label", base, idx);
                    nv_hw_read_trimmed(lp, label, sizeof(label));
                    {
                        nv t = nv_map();
                        char full[320];
                        snprintf(full, sizeof(full), "%s/temp%d", hname[0] ? hname : ent->d_name, idx);
                        nv_map_set_static(t->m, "name", nv_str(full));
                        nv_map_set_static(t->m, "label", nv_str(label[0] ? label : full));
                        nv_map_set_static(t->m, "celsius", nv_float((double)mc / 1000.0));
                        nv_arr_push(list->a, t);
                    }
                }
            }
            closedir(dir);
        }
    }
#endif
    return list;
}

#ifdef _WIN32
static BOOL CALLBACK nv_hw_win_mon_cb(HMONITOR hmon, HDC hdc, LPRECT rc, LPARAM data) {
    nv list = (nv)data;
    MONITORINFOEXA mi;
    DEVMODEA dm;
    nv d = nv_map();
    (void)hdc;
    memset(&mi, 0, sizeof(mi));
    mi.cbSize = sizeof(mi);
    GetMonitorInfoA(hmon, (LPMONITORINFO)&mi);
    memset(&dm, 0, sizeof(dm));
    dm.dmSize = sizeof(dm);
    EnumDisplaySettingsA(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm);
    nv_map_set_static(d->m, "name", nv_str(mi.szDevice));
    nv_map_set_static(d->m, "width", nv_int(dm.dmPelsWidth ? (long long)dm.dmPelsWidth : (long long)(rc->right - rc->left)));
    nv_map_set_static(d->m, "height", nv_int(dm.dmPelsHeight ? (long long)dm.dmPelsHeight : (long long)(rc->bottom - rc->top)));
    nv_map_set_static(d->m, "refreshHz", nv_int((long long)dm.dmDisplayFrequency));
    nv_map_set_static(d->m, "primary", nv_bool((mi.dwFlags & MONITORINFOF_PRIMARY) != 0));
    nv_map_set_static(d->m, "connected", nv_bool(1));
    nv_arr_push(list->a, d);
    return TRUE;
}
#endif

static nv nv_hw_displays(void) {
    nv list = nv_arr();
#ifdef _WIN32
    EnumDisplayMonitors(0, 0, nv_hw_win_mon_cb, (LPARAM)list);
#elif defined(__linux__)
    {
        DIR *dir = opendir("/sys/class/drm");
        int idx = 0;
        if (dir) {
            struct dirent *ent;
            while ((ent = readdir(dir)) != 0) {
                char p[512], status[64] = "", modes[256] = "";
                int w = 0, h = 0;
                if (strncmp(ent->d_name, "card", 4) != 0 || strchr(ent->d_name, '-') == 0) {
                    continue;
                }
                snprintf(p, sizeof(p), "/sys/class/drm/%s/status", ent->d_name);
                if (!nv_hw_read_trimmed(p, status, sizeof(status))) {
                    continue;
                }
                if (strcmp(status, "connected") != 0) {
                    continue;
                }
                snprintf(p, sizeof(p), "/sys/class/drm/%s/modes", ent->d_name);
                if (nv_hw_read_small_file(p, modes, sizeof(modes))) {
                    sscanf(modes, "%dx%d", &w, &h);
                }
                {
                    nv d = nv_map();
                    nv_map_set_static(d->m, "name", nv_str(ent->d_name));
                    nv_map_set_static(d->m, "width", nv_int(w));
                    nv_map_set_static(d->m, "height", nv_int(h));
                    nv_map_set_static(d->m, "refreshHz", nv_int(60));
                    nv_map_set_static(d->m, "primary", nv_bool(idx == 0));
                    nv_map_set_static(d->m, "connected", nv_bool(1));
                    nv_arr_push(list->a, d);
                    idx++;
                }
            }
            closedir(dir);
        }
    }
#elif defined(__APPLE__) && !(defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE)
    {
        void *cg = dlopen("/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics", RTLD_LAZY);
        if (cg) {
            typedef uint32_t (*fn_list)(uint32_t, uint32_t *, uint32_t *);
            typedef size_t (*fn_dim)(uint32_t);
            typedef uint32_t (*fn_main)(void);
            fn_list get_list = (fn_list)dlsym(cg, "CGGetActiveDisplayList");
            fn_dim get_w = (fn_dim)dlsym(cg, "CGDisplayPixelsWide");
            fn_dim get_h = (fn_dim)dlsym(cg, "CGDisplayPixelsHigh");
            fn_main get_main = (fn_main)dlsym(cg, "CGMainDisplayID");
            if (get_list && get_w && get_h) {
                uint32_t ids[16];
                uint32_t count = 0;
                uint32_t main_id = get_main ? get_main() : 0;
                if (get_list(16, ids, &count) == 0) {
                    uint32_t i;
                    for (i = 0; i < count; i++) {
                        nv d = nv_map();
                        char nm[32];
                        snprintf(nm, sizeof(nm), "Display-%u", (unsigned)ids[i]);
                        nv_map_set_static(d->m, "name", nv_str(nm));
                        nv_map_set_static(d->m, "width", nv_int((long long)get_w(ids[i])));
                        nv_map_set_static(d->m, "height", nv_int((long long)get_h(ids[i])));
                        nv_map_set_static(d->m, "refreshHz", nv_int(60));
                        nv_map_set_static(d->m, "primary", nv_bool(ids[i] == main_id));
                        nv_map_set_static(d->m, "connected", nv_bool(1));
                        nv_arr_push(list->a, d);
                    }
                }
            }
            dlclose(cg);
        }
    }
#endif
    return list;
}

static nv nv_hw_net_interfaces(void) {
    nv list = nv_arr();
#if !defined(_WIN32) && !defined(__ANDROID__)
    {
        struct ifaddrs *ifap = 0, *ifa;
        nv by_name = nv_map();
        if (getifaddrs(&ifap) == 0 && ifap) {
            for (ifa = ifap; ifa; ifa = ifa->ifa_next) {
                nv entry;
                if (!ifa->ifa_name) {
                    continue;
                }
                entry = nv_map_get(by_name->m, ifa->ifa_name);
                if (!entry) {
                    entry = nv_map();
                    nv_map_set_static(entry->m, "name", nv_str(ifa->ifa_name));
                    nv_map_set_static(entry->m, "mac", nv_str(""));
                    nv_map_set_static(entry->m, "ipv4", nv_str(""));
                    nv_map_set_static(entry->m, "ipv6", nv_str(""));
                    nv_map_set_static(entry->m, "up", nv_bool((ifa->ifa_flags & IFF_UP) != 0));
                    nv_map_set_static(entry->m, "loopback", nv_bool((ifa->ifa_flags & IFF_LOOPBACK) != 0));
                    nv_map_set_static(entry->m, "mtu", nv_int(0));
                    nv_map_set_static(entry->m, "rxBytes", nv_int(0));
                    nv_map_set_static(entry->m, "txBytes", nv_int(0));
#ifdef __linux__
                    {
                        char p[256], mac[64] = "";
                        snprintf(p, sizeof(p), "/sys/class/net/%s/address", ifa->ifa_name);
                        if (nv_hw_read_trimmed(p, mac, sizeof(mac))) {
                            nv_map_set_static(entry->m, "mac", nv_str(mac));
                        }
                        snprintf(p, sizeof(p), "/sys/class/net/%s/mtu", ifa->ifa_name);
                        nv_map_set_static(entry->m, "mtu", nv_int(nv_hw_read_ll(p, 0)));
                        snprintf(p, sizeof(p), "/sys/class/net/%s/statistics/rx_bytes", ifa->ifa_name);
                        nv_map_set_static(entry->m, "rxBytes", nv_int(nv_hw_read_ll(p, 0)));
                        snprintf(p, sizeof(p), "/sys/class/net/%s/statistics/tx_bytes", ifa->ifa_name);
                        nv_map_set_static(entry->m, "txBytes", nv_int(nv_hw_read_ll(p, 0)));
                    }
#endif
                    nv_map_set(by_name->m, ifa->ifa_name, entry);
                    nv_arr_push(list->a, entry);
                }
                if (ifa->ifa_addr) {
                    char addr[INET6_ADDRSTRLEN] = "";
                    if (ifa->ifa_addr->sa_family == AF_INET) {
                        struct sockaddr_in *s4 = (struct sockaddr_in *)ifa->ifa_addr;
                        if (inet_ntop(AF_INET, &s4->sin_addr, addr, sizeof(addr))) {
                            nv_map_set_static(entry->m, "ipv4", nv_str(addr));
                        }
                    } else if (ifa->ifa_addr->sa_family == AF_INET6) {
                        struct sockaddr_in6 *s6 = (struct sockaddr_in6 *)ifa->ifa_addr;
                        if (inet_ntop(AF_INET6, &s6->sin6_addr, addr, sizeof(addr))) {
                            nv_map_set_static(entry->m, "ipv6", nv_str(addr));
                        }
                    }
                }
            }
            freeifaddrs(ifap);
        }
    }
#endif
    return list;
}

static nv nv_hw_info(void) {
    nv m = nv_map();
    nv_map_set_static(m->m, "platform", nv_platform());
    nv_map_set_static(m->m, "arch", nv_hw_arch());
    nv_map_set_static(m->m, "endian", nv_hw_endian());
    nv_map_set_static(m->m, "pageSize", nv_hw_page_size());
    nv_map_set_static(m->m, "hostname", nv_hw_hostname());
    nv_map_set_static(m->m, "uptime", nv_hw_uptime());
    nv_map_set_static(m->m, "cpu", nv_hw_cpu());
    nv_map_set_static(m->m, "memory", nv_hw_memory());
    nv_map_set_static(m->m, "battery", nv_hw_battery());
    return m;
}

#endif /* NV_HW_SYS_H */
