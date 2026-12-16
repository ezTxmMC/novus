/* nv_hw_desktop.h - desktop/user hardware (clipboard, notifications, audio, input/HID).
 * Part of the Novus runtime; included by nv_hardware.h. */
#ifndef NV_HW_DESKTOP_H
#define NV_HW_DESKTOP_H

/* ------------------------------------------------------------------ */
/* Clipboard                                                           */
/* ------------------------------------------------------------------ */

static nv nv_hw_run_capture(const char *cmd) {
    FILE *p = NV_POPEN(cmd, "r");
    NvSb sb;
    char buf[512];
    size_t n;
    if (!p) {
        return nv_str("");
    }
    nv_sb_init(&sb);
    while ((n = fread(buf, 1, sizeof(buf), p)) > 0) {
        nv_sb_addn(&sb, buf, (int)n);
    }
    NV_PCLOSE(p);
    return nv_str_own(nv_sb_finish(&sb), sb.len);
}

static int nv_hw_run_feed(const char *cmd, const char *data, int len) {
    FILE *p = NV_POPEN(cmd, "w");
    int rc;
    if (!p) {
        return 0;
    }
    if (len > 0) {
        fwrite(data, 1, (size_t)len, p);
    }
    rc = NV_PCLOSE(p);
    return rc == 0;
}

static nv nv_hw_clipboard_get(void) {
    nv_hw_clear_err();
#ifdef _WIN32
    if (!OpenClipboard(0)) {
        nv_hw_set_errno("OpenClipboard");
        return nv_str("");
    }
    {
        HANDLE h = GetClipboardData(CF_UNICODETEXT);
        nv out = nv_str("");
        if (h) {
            const wchar_t *ws = (const wchar_t *)GlobalLock(h);
            if (ws) {
                int need = WideCharToMultiByte(CP_UTF8, 0, ws, -1, 0, 0, 0, 0);
                if (need > 1) {
                    char *buf = (char *)nv_alloc_atomic((size_t)need);
                    WideCharToMultiByte(CP_UTF8, 0, ws, -1, buf, need, 0, 0);
                    out = nv_str_own(buf, need - 1);
                }
                GlobalUnlock(h);
            }
        }
        CloseClipboard();
        return out;
    }
#elif defined(__APPLE__) && !(defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE)
    return nv_hw_run_capture("pbpaste 2>/dev/null");
#elif defined(__linux__) && !defined(__ANDROID__)
    if (getenv("WAYLAND_DISPLAY")) {
        nv s = nv_hw_run_capture("wl-paste -n 2>/dev/null");
        if (s->slen > 0) return s;
    }
    {
        nv s = nv_hw_run_capture("xclip -selection clipboard -o 2>/dev/null");
        if (s->slen > 0) return s;
    }
    return nv_hw_run_capture("xsel --clipboard --output 2>/dev/null");
#else
    return nv_str("");
#endif
}

static nv nv_hw_clipboard_set(nv textVal) {
    int len = 0;
    const char *text = nv_bin(textVal, &len);
    nv_hw_clear_err();
#ifdef _WIN32
    if (!OpenClipboard(0)) {
        nv_hw_set_errno("OpenClipboard");
        return nv_bool(0);
    }
    EmptyClipboard();
    {
        int wlen = MultiByteToWideChar(CP_UTF8, 0, text, len, 0, 0);
        HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, (size_t)(wlen + 1) * sizeof(wchar_t));
        if (!h) {
            CloseClipboard();
            return nv_bool(0);
        }
        {
            wchar_t *ws = (wchar_t *)GlobalLock(h);
            MultiByteToWideChar(CP_UTF8, 0, text, len, ws, wlen);
            ws[wlen] = 0;
            GlobalUnlock(h);
        }
        SetClipboardData(CF_UNICODETEXT, h);
        CloseClipboard();
        return nv_bool(1);
    }
#elif defined(__APPLE__) && !(defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE)
    return nv_bool(nv_hw_run_feed("pbcopy 2>/dev/null", text, len));
#elif defined(__linux__) && !defined(__ANDROID__)
    if (getenv("WAYLAND_DISPLAY")) {
        if (nv_hw_run_feed("wl-copy 2>/dev/null", text, len)) return nv_bool(1);
    }
    if (nv_hw_run_feed("xclip -selection clipboard -i 2>/dev/null", text, len)) return nv_bool(1);
    return nv_bool(nv_hw_run_feed("xsel --clipboard --input 2>/dev/null", text, len));
#else
    (void)text;
    (void)len;
    return nv_bool(0);
#endif
}

/* ------------------------------------------------------------------ */
/* System notifications                                                */
/* ------------------------------------------------------------------ */

static nv nv_hw_notify(nv titleVal, nv bodyVal) {
    nv_hw_clear_err();
#ifdef _WIN32
    (void)titleVal;
    (void)bodyVal;
    MessageBeep(MB_OK);
    return nv_bool(1);
#elif defined(__APPLE__) && !(defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE)
    {
        nv qt = nv_os_shell_quote(titleVal);
        nv qb = nv_os_shell_quote(bodyVal);
        char cmd[1024];
        snprintf(cmd, sizeof(cmd), "osascript -e 'on run argv' -e 'display notification (item 2 of argv) with title (item 1 of argv)' -e 'end run' %s %s >/dev/null 2>&1",
                 nv_display(qt), nv_display(qb));
        return nv_bool(system(cmd) == 0);
    }
#elif defined(__linux__) && !defined(__ANDROID__)
    {
        nv qt = nv_os_shell_quote(titleVal);
        nv qb = nv_os_shell_quote(bodyVal);
        char cmd[1024];
        snprintf(cmd, sizeof(cmd), "notify-send %s %s >/dev/null 2>&1", nv_display(qt), nv_display(qb));
        return nv_bool(system(cmd) == 0);
    }
#else
    (void)titleVal;
    (void)bodyVal;
    return nv_bool(0);
#endif
}

/* ------------------------------------------------------------------ */
/* Audio devices & tone / beep                                         */
/* ------------------------------------------------------------------ */

static nv nv_hw_audio_devices(void) {
    nv list = nv_arr();
#ifdef _WIN32
    {
        HMODULE wm = LoadLibraryA("winmm.dll");
        if (wm) {
            typedef UINT (WINAPI *fn_num)(void);
            fn_num get_num = (fn_num)GetProcAddress(wm, "waveOutGetNumDevs");
            if (get_num) {
                UINT n = get_num();
                UINT i;
                for (i = 0; i < n; i++) {
                    nv d = nv_map();
                    char nm[64];
                    snprintf(nm, sizeof(nm), "waveOut-%u", (unsigned)i);
                    nv_map_set_static(d->m, "id", nv_int((long long)i));
                    nv_map_set_static(d->m, "name", nv_str(nm));
                    nv_map_set_static(d->m, "driver", nv_str("winmm"));
                    nv_arr_push(list->a, d);
                }
            }
            FreeLibrary(wm);
        }
    }
#elif defined(__linux__)
    {
        FILE *f = fopen("/proc/asound/cards", "rb");
        if (f) {
            char line[256];
            while (fgets(line, sizeof(line), f)) {
                int idx = -1;
                char rest[200] = "";
                if (sscanf(line, " %d [%*[^]]]: %199[^\n]", &idx, rest) == 2) {
                    nv d = nv_map();
                    nv_map_set_static(d->m, "id", nv_int(idx));
                    nv_map_set_static(d->m, "name", nv_str(nv_hw_trim(rest)));
                    nv_map_set_static(d->m, "driver", nv_str("alsa"));
                    nv_arr_push(list->a, d);
                }
            }
            fclose(f);
        }
    }
#endif
    return list;
}

static nv nv_hw_beep(nv freqVal, nv durVal) {
    long long freq = nv_as_int(freqVal);
    long long dur = nv_as_int(durVal);
    nv_hw_clear_err();
    if (freq < 20) freq = 440;
    if (freq > 20000) freq = 20000;
    if (dur < 10) dur = 100;
    if (dur > 10000) dur = 10000;
#ifdef _WIN32
    return nv_bool(Beep((DWORD)freq, (DWORD)dur) != 0);
#elif defined(__linux__) && !defined(__ANDROID__)
    /* Synthesize a clean sine wave via dynamically loaded libasound (ALSA). */
    {
        void *lib = dlopen("libasound.so.2", RTLD_LAZY);
        if (lib) {
            typedef int (*fn_open)(void **, const char *, int, int);
            typedef int (*fn_params)(void *, int, int, unsigned int, unsigned int, int, unsigned int);
            typedef long (*fn_writei)(void *, const void *, unsigned long);
            typedef int (*fn_drain)(void *);
            typedef int (*fn_close)(void *);
            fn_open p_open = (fn_open)dlsym(lib, "snd_pcm_open");
            fn_params p_params = (fn_params)dlsym(lib, "snd_pcm_set_params");
            fn_writei p_writei = (fn_writei)dlsym(lib, "snd_pcm_writei");
            fn_drain p_drain = (fn_drain)dlsym(lib, "snd_pcm_drain");
            fn_close p_close = (fn_close)dlsym(lib, "snd_pcm_close");
            if (p_open && p_params && p_writei && p_drain && p_close) {
                void *pcm = 0;
                if (p_open(&pcm, "default", 0, 0) == 0) {
                    unsigned int rate = 44100;
                    /* SND_PCM_FORMAT_S16_LE = 2, SND_PCM_ACCESS_RW_INTERLEAVED = 3 */
                    if (p_params(pcm, 2, 3, 1, rate, 1, 50000) == 0) {
                        unsigned long frames = (unsigned long)((rate * (unsigned long)dur) / 1000UL);
                        int16_t *samples = (int16_t *)malloc(sizeof(int16_t) * frames);
                        if (samples) {
                            unsigned long i;
                            for (i = 0; i < frames; i++) {
                                double t = (double)i / (double)rate;
                                samples[i] = (int16_t)(12000.0 * sin(6.283185307179586 * (double)freq * t));
                            }
                            p_writei(pcm, samples, frames);
                            p_drain(pcm);
                            free(samples);
                            p_close(pcm);
                            dlclose(lib);
                            return nv_bool(1);
                        }
                    }
                    p_close(pcm);
                }
            }
            dlclose(lib);
        }
    }
    fputc('\a', stdout);
    fflush(stdout);
    return nv_bool(1);
#else
    fputc('\a', stdout);
    fflush(stdout);
    return nv_bool(1);
#endif
}

/* ------------------------------------------------------------------ */
/* Input & HID devices                                                 */
/* ------------------------------------------------------------------ */

static nv nv_hw_input_devices(void) {
    nv list = nv_arr();
#ifdef __linux__
    FILE *f = fopen("/proc/bus/input/devices", "rb");
    if (f) {
        char line[512];
        char name[256] = "", handlers[256] = "", vendor[32] = "", product[32] = "";
        int have = 0;
        while (fgets(line, sizeof(line), f)) {
            if (line[0] == '\n' || line[0] == '\r') {
                if (have) {
                    nv d = nv_map();
                    nv_map_set_static(d->m, "name", nv_str(name));
                    nv_map_set_static(d->m, "vendorId", nv_str(vendor));
                    nv_map_set_static(d->m, "productId", nv_str(product));
                    nv_map_set_static(d->m, "handlers", nv_str(handlers));
                    nv_arr_push(list->a, d);
                }
                name[0] = handlers[0] = vendor[0] = product[0] = 0;
                have = 0;
                continue;
            }
            if (strncmp(line, "I: ", 3) == 0) {
                char *vp = strstr(line, "Vendor=");
                char *pp = strstr(line, "Product=");
                if (vp) sscanf(vp + 7, "%31s", vendor);
                if (pp) sscanf(pp + 8, "%31s", product);
                have = 1;
            } else if (strncmp(line, "N: Name=\"", 9) == 0) {
                char *end = strrchr(line + 9, '"');
                size_t n = end ? (size_t)(end - (line + 9)) : strlen(line + 9);
                if (n >= sizeof(name)) n = sizeof(name) - 1;
                memcpy(name, line + 9, n);
                name[n] = 0;
                have = 1;
            } else if (strncmp(line, "H: Handlers=", 12) == 0) {
                snprintf(handlers, sizeof(handlers), "%s", nv_hw_trim(line + 12));
                have = 1;
            }
        }
        if (have) {
            nv d = nv_map();
            nv_map_set_static(d->m, "name", nv_str(name));
            nv_map_set_static(d->m, "vendorId", nv_str(vendor));
            nv_map_set_static(d->m, "productId", nv_str(product));
            nv_map_set_static(d->m, "handlers", nv_str(handlers));
            nv_arr_push(list->a, d);
        }
        fclose(f);
    }
#endif
    return list;
}

static nv nv_hw_hid_devices(void) {
    nv list = nv_arr();
#ifdef __linux__
    DIR *dir = opendir("/sys/class/hidraw");
    if (dir) {
        struct dirent *ent;
        while ((ent = readdir(dir)) != 0) {
            char p[512], uev[1024] = "", name[256] = "", hid_id[64] = "", devpath[300];
            if (strncmp(ent->d_name, "hidraw", 6) != 0) {
                continue;
            }
            snprintf(p, sizeof(p), "/sys/class/hidraw/%s/device/uevent", ent->d_name);
            if (nv_hw_read_small_file(p, uev, sizeof(uev))) {
                char *np = strstr(uev, "HID_NAME=");
                char *ip = strstr(uev, "HID_ID=");
                if (np) {
                    char *nl = strchr(np + 9, '\n');
                    size_t n = nl ? (size_t)(nl - (np + 9)) : strlen(np + 9);
                    if (n >= sizeof(name)) n = sizeof(name) - 1;
                    memcpy(name, np + 9, n);
                    name[n] = 0;
                }
                if (ip) {
                    char *nl = strchr(ip + 7, '\n');
                    size_t n = nl ? (size_t)(nl - (ip + 7)) : strlen(ip + 7);
                    if (n >= sizeof(hid_id)) n = sizeof(hid_id) - 1;
                    memcpy(hid_id, ip + 7, n);
                    hid_id[n] = 0;
                }
            }
            snprintf(devpath, sizeof(devpath), "/dev/%s", ent->d_name);
            {
                nv d = nv_map();
                nv_map_set_static(d->m, "path", nv_str(devpath));
                nv_map_set_static(d->m, "name", nv_str(name));
                nv_map_set_static(d->m, "id", nv_str(hid_id));
                nv_arr_push(list->a, d);
            }
        }
        closedir(dir);
    }
#endif
    return list;
}

static nv nv_hw_hid_open(nv pathVal) {
    nv_hw_clear_err();
    return nv_hw_dev_open(pathVal, nv_str("rw_nonblock"));
}

static nv nv_hw_hid_read(nv id, nv maxBytes, nv timeoutMs) {
    return nv_hw_serial_read(id, maxBytes, timeoutMs);
}

static nv nv_hw_hid_write(nv id, nv data) {
    return nv_hw_dev_write(id, data);
}

static nv nv_hw_hid_close(nv id) {
    return nv_hw_dev_close(id);
}

#endif /* NV_HW_DESKTOP_H */
