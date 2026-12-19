/* nv_http.h - the http module (driven by curl). Part of the Novus runtime; included by novus_rt.h. */
#ifndef NV_HTTP_H
#define NV_HTTP_H

/* ------------------------------------------------------------------ */
/* http module - driven by the curl command line tool                  */
/* ------------------------------------------------------------------ */

static nv nv_json_stringify(nv v);

static volatile long nv_http_counter = 0;

static nv nv_http_temp_file(const char *what, const char *data, int dataLen) {
#ifdef _WIN32
    char buf[96];
    long id;
#ifdef _MSC_VER
    id = InterlockedIncrement(&nv_http_counter);
#elif defined(__GNUC__)
    id = __atomic_add_fetch(&nv_http_counter, 1, __ATOMIC_RELAXED);
#else
    id = ++nv_http_counter;
#endif
    snprintf(buf, sizeof(buf), "novus-http-%lld-%ld-%s", (long long)NV_GETPID(), id, what);
    {
        nv path = nv_path_join(2, nv_path_temp(), nv_str(buf));
        if (data) {
            FILE *f = fopen(nv_cstr(path), "wb");
            if (!f) {
                nv_error("http: cannot create temp file");
            }
            if (dataLen > 0 && fwrite(data, 1, (size_t)dataLen, f) != (size_t)dataLen) {
                fclose(f);
                remove(nv_cstr(path));
                nv_error("http: cannot write temp file");
            }
            if (fclose(f) != 0) {
                remove(nv_cstr(path));
                nv_error("http: cannot write temp file");
            }
        }
        return path;
    }
#else
    char tmplName[96];
    nv joined;
    char *pathBuf;
    int fd;
    snprintf(tmplName, sizeof(tmplName), "novus-http-%s-XXXXXX", what);
    joined = nv_path_join(2, nv_path_temp(), nv_str(tmplName));
    pathBuf = nv_strndup(nv_cstr(joined), (size_t)joined->slen);
    fd = mkstemp(pathBuf);
    if (fd < 0) {
        nv_error("http: cannot create temp file");
    }
    if (data && dataLen > 0) {
        size_t written = 0;
        while (written < (size_t)dataLen) {
            ssize_t w = write(fd, data + written, (size_t)dataLen - written);
            if (w > 0) {
                written += (size_t)w;
            } else if (w < 0 && errno == EINTR) {
                continue;
            } else {
                close(fd);
                remove(pathBuf);
                nv_error("http: cannot write temp file");
            }
        }
    }
    if (close(fd) != 0) {
        remove(pathBuf);
        nv_error("http: cannot close temp file");
    }
    return nv_str_own(pathBuf, (int)strlen(pathBuf));
#endif
}

static void nv_http_append_cfg_header(NvSb *cfg, const char *key, const char *val) {
    const char *p;
    nv_sb_add(cfg, "header = \"");
    for (p = key; *p; p++) {
        if (*p == '\r' || *p == '\n') {
            continue;
        }
        if (*p == '\\' || *p == '"') {
            nv_sb_addc(cfg, '\\');
        }
        nv_sb_addc(cfg, *p);
    }
    nv_sb_add(cfg, ": ");
    for (p = val; *p; p++) {
        if (*p == '\r' || *p == '\n') {
            continue;
        }
        if (*p == '\\' || *p == '"') {
            nv_sb_addc(cfg, '\\');
        }
        nv_sb_addc(cfg, *p);
    }
    nv_sb_add(cfg, "\"\n");
}

/* Parses "Key: value" lines of a dumped header block into a map.
 * On redirects curl dumps each response's headers in order, so each
 * "HTTP/" status line resets the map to keep only the final response. */
static nv nv_http_parse_headers(nv text) {
    nv lines = nv_str_split(text, nv_str("\n"));
    nv out = nv_map();
    int i;
    for (i = 0; i < lines->a->len; i++) {
        nv line = nv_str_trim(lines->a->items[i]);
        const char *s = nv_cstr(line);
        const char *colon;
        if (strncmp(s, "HTTP/", 5) == 0) {
            out = nv_map();
            continue;
        }
        colon = strchr(s, ':');
        if (!colon) {
            continue;
        }
        {
            nv key = nv_str_trim(nv_strn(s, (int)(colon - s)));
            nv val = nv_str_trim(nv_str(colon + 1));
            nv_map_set(out->m, nv_cstr(nv_str_case(key, 0)), val);
        }
    }
    return out;
}

static void nv_http_wipe_and_remove(const char *path) {
    if (!path || !path[0]) {
        return;
    }
    {
        FILE *f = fopen(path, "r+b");
        if (f) {
            if (fseek(f, 0, SEEK_END) == 0) {
                long sz = ftell(f);
                if (sz > 0 && sz <= 1048576 && fseek(f, 0, SEEK_SET) == 0) {
                    unsigned char zeros[1024];
                    memset(zeros, 0, sizeof(zeros));
                    while (sz > 0) {
                        size_t chunk = (size_t)(sz > (long)sizeof(zeros) ? (long)sizeof(zeros) : sz);
                        if (fwrite(zeros, 1, chunk, f) != chunk) {
                            break;
                        }
                        sz -= (long)chunk;
                    }
                    fflush(f);
                }
            }
            fclose(f);
        }
    }
    remove(path);
}

static int nv_http_valid_method(const char *m, int len) {
    int i;
    if (len <= 0 || len > 16) {
        return 0;
    }
    for (i = 0; i < len; i++) {
        unsigned char c = (unsigned char)m[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))) {
            return 0;
        }
    }
    return 1;
}

static int nv_http_valid_url(const char *u, int len) {
    int i;
    if (len <= 0 || len > 16384) {
        return 0;
    }
    for (i = 0; i < len; i++) {
        unsigned char c = (unsigned char)u[i];
        if (c < 0x20u || c == 0x7fu) {
            return 0;
        }
    }
    return 1;
}

static long long nv_http_max_bytes(void) {
    const char *env = getenv("NOVUS_HTTP_MAX_BYTES");
    if (env && env[0]) {
        long long v = atoll(env);
        return v > 0 ? v : 0;
    }
    return 268435456LL; /* 256 MiB default cap */
}

/* {status, ok, body, headers, error} - never aborts on transport errors. */
static nv nv_http_request(nv method, nv url, nv body, nv headers) {
    nv methodStr = nv_to_str(method);
    nv urlStr = nv_to_str(url);
    nv result = nv_map();
    nv outFile, hdrFile, errFile;
    nv cfgFile = 0;
    nv bodyFile = 0;
    nv statusText;
    NvSb cmd, cfg;
    int hasContentType = 0, i;
    long long maxBytes;
    if (!nv_http_valid_method(nv_cstr(methodStr), methodStr->slen)) {
        nv_map_set(result->m, "status", nv_int(0));
        nv_map_set(result->m, "ok", nv_bool(0));
        nv_map_set(result->m, "body", &nv_empty_str_val);
        nv_map_set(result->m, "headers", nv_map());
        nv_map_set(result->m, "error", nv_str("http: invalid HTTP method"));
        return result;
    }
    if (!nv_http_valid_url(nv_cstr(urlStr), urlStr->slen)) {
        nv_map_set(result->m, "status", nv_int(0));
        nv_map_set(result->m, "ok", nv_bool(0));
        nv_map_set(result->m, "body", &nv_empty_str_val);
        nv_map_set(result->m, "headers", nv_map());
        nv_map_set(result->m, "error", nv_str("http: invalid URL (empty or control characters)"));
        return result;
    }
    outFile = nv_http_temp_file("body", 0, 0);
    hdrFile = nv_http_temp_file("headers", 0, 0);
    errFile = nv_http_temp_file("stderr", 0, 0);
    nv_sb_init(&cmd);
    nv_sb_init(&cfg);
    nv_sb_add(&cmd, "curl -s -S -L --max-redirs 10 --proto =http,https --proto-redir =http,https --connect-timeout 30 --max-time 300");
    maxBytes = nv_http_max_bytes();
    if (maxBytes > 0) {
        char maxBuf[48];
        snprintf(maxBuf, sizeof(maxBuf), " --max-filesize %lld", maxBytes);
        nv_sb_add(&cmd, maxBuf);
    }
    nv_sb_add(&cmd, " -X ");
    nv_sb_add(&cmd, nv_shell_quote(nv_cstr(nv_str_case(methodStr, 1))));
    nv_sb_add(&cmd, " --output ");
    nv_sb_add(&cmd, nv_shell_quote(nv_cstr(outFile)));
    nv_sb_add(&cmd, " --dump-header ");
    nv_sb_add(&cmd, nv_shell_quote(nv_cstr(hdrFile)));
    nv_sb_add(&cmd, " --stderr ");
    nv_sb_add(&cmd, nv_shell_quote(nv_cstr(errFile)));
    nv_sb_add(&cmd, " --write-out ");
    nv_sb_add(&cmd, nv_shell_quote("%{http_code}"));
    if (headers && nv_type_of(headers) == NV_MAP) {
        nv_map_order(headers->m);
        for (i = 0; i < headers->m->len; i++) {
            const char *k = nv_map_nth(headers->m, i)->key;
            const char *v = nv_display(nv_map_nth(headers->m, i)->val);
            if (strcmp(nv_cstr(nv_str_case(nv_str(k), 0)), "content-type") == 0) {
                hasContentType = 1;
            }
            nv_http_append_cfg_header(&cfg, k, v);
        }
    }
    if (body && nv_type_of(body) != NV_NULL && !(nv_type_of(body) == NV_STR && body->slen == 0)) {
        nv text = body;
        int bodyLen = 0;
        const char *bodyBytes;
        if (nv_type_of(body) == NV_MAP || nv_type_of(body) == NV_ARR || nv_type_of(body) == NV_OBJ) {
            text = nv_json_stringify(body);
            if (!hasContentType) {
                nv_http_append_cfg_header(&cfg, "Content-Type", "application/json");
            }
        }
        bodyBytes = nv_bin(text, &bodyLen);
        bodyFile = nv_http_temp_file("request", bodyBytes, bodyLen);
        nv_sb_add(&cmd, " --data-binary @");
        nv_sb_add(&cmd, nv_shell_quote(nv_cstr(bodyFile)));
    }
    if (cfg.len > 0) {
        cfgFile = nv_http_temp_file("cfg", cfg.buf, cfg.len);
        nv_sb_add(&cmd, " --config ");
        nv_sb_add(&cmd, nv_shell_quote(nv_cstr(cfgFile)));
    }
    nv_sb_free(&cfg);
    nv_sb_add(&cmd, " -- ");
    nv_sb_add(&cmd, nv_shell_quote(nv_display(url)));
    {
        nv command = nv_sb_finish_val(&cmd);
        nv runRes = nv_os_run(command);
        statusText = nv_str_trim(nv_map_get(runRes->m, "output"));
    }
    {
        long long status = atoll(nv_cstr(statusText));
        nv error = nv_str_trim(nv_read_file(errFile));
        if (statusText->slen == 0) {
            error = nv_str("http: could not run curl (is it installed and in PATH?)");
        }
        nv_map_set(result->m, "status", nv_int(status));
        nv_map_set(result->m, "ok", nv_bool(status >= 200 && status < 300));
        nv_map_set(result->m, "body", nv_read_file(outFile));
        nv_map_set(result->m, "headers", nv_http_parse_headers(nv_read_file(hdrFile)));
        nv_map_set(result->m, "error", status == 0 ? (error->slen ? error : nv_str("http: request failed")) : nv_str(""));
    }
    remove(nv_cstr(outFile));
    remove(nv_cstr(hdrFile));
    remove(nv_cstr(errFile));
    if (cfgFile) {
        nv_http_wipe_and_remove(nv_cstr(cfgFile));
    }
    if (bodyFile) {
        nv_http_wipe_and_remove(nv_cstr(bodyFile));
    }
    return result;
}

static nv nv_http_simple(const char *method, nv url, nv body) {
    nv r = nv_http_request(nv_str(method), url, body, nv_map());
    nv error = nv_map_get(r->m, "error");
    if (error->slen) {
        nv_error("%s (%s %s)", nv_cstr(error), method, nv_display(url));
    }
    return nv_map_get(r->m, "body");
}

static nv nv_http_get(nv url) { return nv_http_simple("GET", url, nv_nil); }
static nv nv_http_post(nv url, nv body) { return nv_http_simple("POST", url, body); }
static nv nv_http_put(nv url, nv body) { return nv_http_simple("PUT", url, body); }
static nv nv_http_delete(nv url) { return nv_http_simple("DELETE", url, nv_nil); }

static nv nv_http_download(nv url, nv file) {
    nv r = nv_http_request(nv_str("GET"), url, nv_nil, nv_map());
    if (!nv_truthy(nv_map_get(r->m, "ok"))) {
        return nv_bool(0);
    }
    nv_write_file(file, nv_map_get(r->m, "body"));
    return nv_bool(1);
}


#endif /* NV_HTTP_H */
