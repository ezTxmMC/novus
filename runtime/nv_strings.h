/* nv_strings.h - string helpers (substring, split, words, replace, trim, join). Part of the Novus runtime; included by novus_rt.h. */
#ifndef NV_STRINGS_H
#define NV_STRINGS_H

/* ------------------------------------------------------------------ */
/* Strings helpers                                                     */
/* ------------------------------------------------------------------ */

static const unsigned char nv_space_tbl[256] = {
    0,0,0,0,0,0,0,0,0,1,1,1,1,1,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
};

static inline int nv_is_space(unsigned char c) { return nv_space_tbl[c]; }

static nv nv_substr(nv s, long long start, long long end) {
    long long n = s->slen;
    nv v;
    if (start < 0) {
        start = 0;
    }
    if (end > n) {
        end = n;
    }
    if (start > end) {
        start = end;
    }
    if (end - start <= 1) {
        return nv_strn(s->s + start, (int)(end - start));
    }
    v = nv_new(NV_STR);
    v->s = s->s + start;
    v->slen = (int)(end - start);
    return v;
}

static long long nv_mem_find(const char *hay, size_t hl, const char *needle, size_t nl, size_t from) {
    const char *at;
    if (from > hl || nl > hl - from) {
        return -1;
    }
    if (nl == 0) {
        return (long long)from;
    }
    if (nl == 1) {
        at = (const char *)memchr(hay + from, (unsigned char)needle[0], hl - from);
        return at ? (long long)(at - hay) : -1;
    }
#if defined(__linux__) || defined(__APPLE__)
    at = (const char *)memmem(hay + from, hl - from, needle, nl);
    return at ? (long long)(at - hay) : -1;
#else
    {
        const char *last = hay + hl - nl;
        at = hay + from;
        while (at <= last) {
            at = (const char *)memchr(at, (unsigned char)needle[0], (size_t)(last - at) + 1);
            if (!at) {
                return -1;
            }
            if (at[nl - 1] == needle[nl - 1] && memcmp(at + 1, needle + 1, nl - 1) == 0) {
                return (long long)(at - hay);
            }
            at++;
        }
        return -1;
    }
#endif
}

static long long nv_str_index_of(nv s, nv needle, long long from) {
    size_t needleLen;
    const char *needleText = nv_arg_text(needle, &needleLen);
    if (from < 0) {
        from = 0;
    }
    if (from > s->slen) {
        return -1;
    }
    return nv_mem_find(s->s, (size_t)s->slen, needleText, needleLen, (size_t)from);
}

/* Stack-local direct-mapped token cache for splitting/word-tokenizing text:
 * immutable short tokens (<= 32 bytes) that repeat reuse the exact same
 * NV_F_STABLE nv cell, slashing allocations and enabling pointer-equality hits
 * in downstream maps. */
#define NV_TOK_CACHE_BITS 8
#define NV_TOK_CACHE_SIZE (1u << NV_TOK_CACHE_BITS)
#define NV_TOK_CACHE_MAXLEN 32

static inline nv nv_strn_cached(nv seen[NV_TOK_CACHE_SIZE], const char *s, int n) {
    if (n <= 1) {
        return nv_strn(s, n);
    }
    if (n <= NV_TOK_CACHE_MAXLEN) {
        unsigned h = nv_key_hash_n(s, (size_t)n) & (NV_TOK_CACHE_SIZE - 1);
        nv hit = seen[h];
        if (hit && hit->slen == n && hit->s[0] == s[0] && memcmp(hit->s, s, (size_t)n) == 0) {
            return hit;
        }
        hit = nv_strn(s, n);
        seen[h] = hit;
        return hit;
    }
    return nv_strn(s, n);
}

static nv nv_str_split(nv s, nv sep) {
    nv out;
    size_t sepLen;
    const char *sepText = nv_arg_text(sep, &sepLen);
    const char *text = s->s;
    size_t slen = (size_t)s->slen;
    if (sepLen == 0) {
        size_t i;
        out = nv_arr_val_cap(s->slen);
        for (i = 0; i < slen; i++) {
            out->a->items[i] = nv_strn(text + i, 1);
        }
        out->a->len = s->slen;
        return out;
    }
    /* Short strings (e.g. CSV rows, paths, headers): skip the 2 KB token cache
     * memset and start with a 4-slot array to cut stack work and heap pressure. */
    if (slen <= 128) {
        size_t start = 0;
        out = nv_arr_val_cap(4);
        if (sepLen == 1) {
            unsigned char sc = (unsigned char)sepText[0];
            for (;;) {
                const char *at = (const char *)memchr(text + start, sc, slen - start);
                if (!at) {
                    break;
                }
                nv_arr_push(out->a, nv_strn(text + start, (int)((size_t)(at - text) - start)));
                start = (size_t)(at - text) + 1;
            }
        } else {
            long long at;
            while ((at = nv_mem_find(text, slen, sepText, sepLen, start)) >= 0) {
                nv_arr_push(out->a, nv_strn(text + start, (int)((size_t)at - start)));
                start = (size_t)at + sepLen;
            }
        }
        nv_arr_push(out->a, nv_strn(text + start, (int)(slen - start)));
        return out;
    }
    {
        nv seen[NV_TOK_CACHE_SIZE];
        size_t start = 0;
        memset(seen, 0, sizeof(seen));
        out = nv_arr_val_cap(32);
        if (sepLen == 1) {
            unsigned char sc = (unsigned char)sepText[0];
            for (;;) {
                const char *at = (const char *)memchr(text + start, sc, slen - start);
                if (!at) {
                    break;
                }
                nv_arr_push(out->a, nv_strn_cached(seen, text + start, (int)((size_t)(at - text) - start)));
                start = (size_t)(at - text) + 1;
            }
        } else {
            long long at;
            while ((at = nv_mem_find(text, slen, sepText, sepLen, start)) >= 0) {
                nv_arr_push(out->a, nv_strn_cached(seen, text + start, (int)((size_t)at - start)));
                start = (size_t)at + sepLen;
            }
        }
        nv_arr_push(out->a, nv_strn_cached(seen, text + start, (int)(slen - start)));
        return out;
    }
}

/* Splits on runs of ASCII whitespace with fast lookup table and short-token dedup. */
static nv nv_str_words(nv s) {
    const char *text = s->s;
    int length = s->slen;
    int i = 0, start;
    nv seen[NV_TOK_CACHE_SIZE];
    nv out = nv_arr_val_cap(length > 64 ? 32 : 8);
    memset(seen, 0, sizeof(seen));
    while (i < length) {
        while (i < length && nv_is_space((unsigned char)text[i])) {
            i++;
        }
        if (i >= length) {
            break;
        }
        start = i;
        while (i < length && !nv_is_space((unsigned char)text[i])) {
            i++;
        }
        nv_arr_push(out->a, nv_strn_cached(seen, text + start, i - start));
    }
    return out;
}

static nv nv_str_replace(nv s, nv from, nv to) {
    NvSb sb;
    size_t fromLen, toLen;
    const char *fromText = nv_arg_text(from, &fromLen);
    const char *toText = nv_arg_text(to, &toLen);
    long long start = 0;
    long long at;
    if (fromLen == 0) {
        return s;
    }
    at = nv_mem_find(s->s, (size_t)s->slen, fromText, fromLen, 0);
    if (at < 0) {
        return s;
    }
    nv_sb_init(&sb);
    while (at >= 0) {
        nv_sb_addn(&sb, s->s + start, (int)(at - start));
        nv_sb_addn(&sb, toText, (int)toLen);
        start = at + (long long)fromLen;
        at = nv_mem_find(s->s, (size_t)s->slen, fromText, fromLen, (size_t)start);
    }
    nv_sb_addn(&sb, s->s + start, (int)(s->slen - start));
    return nv_sb_finish_val(&sb);
}

static nv nv_str_trim(nv s) {
    int a = 0, b = s->slen;
    while (a < b && nv_is_space((unsigned char)s->s[a])) {
        a++;
    }
    while (b > a && nv_is_space((unsigned char)s->s[b - 1])) {
        b--;
    }
    if (a == 0 && b == s->slen) {
        return s;
    }
    return nv_strn(s->s + a, b - a);
}

static nv nv_str_case(nv s, int upper) {
    char *buf;
    nv v;
    int i, n = s->slen;
    if (n == 0) {
        return &nv_empty_str_val;
    }
    v = nv_str_alloc_fused(n, &buf);
    if (upper) {
        for (i = 0; i < n; i++) {
            unsigned char c = (unsigned char)s->s[i];
            buf[i] = (c >= 'a' && c <= 'z') ? (char)(c - 32) : (char)c;
        }
    } else {
        for (i = 0; i < n; i++) {
            unsigned char c = (unsigned char)s->s[i];
            buf[i] = (c >= 'A' && c <= 'Z') ? (char)(c + 32) : (char)c;
        }
    }
    return v;
}

/* Two-pass exact-size join when all elements are strings (common case):
 * allocates ONE single fused NV_GC_ATOMIC block, zero malloc/realloc/double-copy. */
static nv nv_arr_join(nv a, nv sep) {
    NvArr *arr = a->a;
    int len = arr->len;
    size_t sepLen;
    const char *sepText = nv_arg_text(sep, &sepLen);
    int i, allStr = 1;
    size_t total = 0;
    if (len == 0) {
        return &nv_empty_str_val;
    }
    if (len == 1 && nv_is_ptr(arr->items[0]) && arr->items[0]->type == NV_STR) {
        return arr->items[0];
    }
    for (i = 0; i < len; i++) {
        nv item = arr->items[i];
        if (NV_UNLIKELY(!nv_is_ptr(item) || item->type != NV_STR)) {
            allStr = 0;
            break;
        }
        total += (size_t)item->slen;
    }
    if (NV_LIKELY(allStr)) {
        char *out, *p;
        nv v;
        if (len > 1 && sepLen > 0) {
            size_t seps = (size_t)(len - 1);
            if (seps > (NV_SB_MAX_BYTES - 1) / sepLen) {
                nv_check_text_length(NV_SB_MAX_BYTES);
            }
            total += seps * sepLen;
        }
        nv_check_text_length(total);
        v = nv_str_alloc_fused((int)total, &out);
        p = out;
        for (i = 0; i < len; i++) {
            nv item = arr->items[i];
            if (i > 0 && sepLen > 0) {
                memcpy(p, sepText, sepLen);
                p += sepLen;
            }
            if (item->slen > 0) {
                memcpy(p, item->s, (size_t)item->slen);
                p += item->slen;
            }
        }
        return v;
    }
    {
        NvSb sb;
        nv_sb_init(&sb);
        for (i = 0; i < len; i++) {
            if (i > 0 && sepLen > 0) {
                nv_sb_addn(&sb, sepText, (int)sepLen);
            }
            nv_display_into(&sb, arr->items[i]);
        }
        return nv_sb_finish_val(&sb);
    }
}

static long long nv_arr_index_of(nv a, nv v) {
    int i;
    for (i = 0; i < a->a->len; i++) {
        if (nv_equals(a->a->items[i], v)) {
            return i;
        }
    }
    return -1;
}

/* Single-pass HTML entity escape for .nvh rendering (& < > " ').
 * Returns the input string directly (zero allocation) when no special
 * character is present; null becomes "". */
static nv nv_html_escape(nv value) {
    const char *s;
    int len;
    size_t extra = 0;
    int i;
    nv src = value;
    if (nv_type_of(value) == NV_NULL) {
        return &nv_empty_str_val;
    }
    if (nv_type_of(value) == NV_STR) {
        s = value->s;
        len = value->slen;
    } else {
        s = nv_display(value);
        len = (int)strlen(s);
        src = 0;
    }
    for (i = 0; i < len; i++) {
        switch (s[i]) {
            case '&': extra += 4; break;
            case '<': extra += 3; break;
            case '>': extra += 3; break;
            case '"': extra += 5; break;
            case '\'': extra += 4; break;
            default: break;
        }
    }
    if (extra == 0) {
        return src ? src : nv_strn(s, len);
    }
    {
        char *out, *p;
        size_t total = (size_t)len + extra;
        nv res;
        nv_check_text_length(total);
        res = nv_str_alloc_fused((int)total, &out);
        p = out;
        for (i = 0; i < len; i++) {
            char c = s[i];
            if (c == '&') { memcpy(p, "&amp;", 5); p += 5; }
            else if (c == '<') { memcpy(p, "&lt;", 4); p += 4; }
            else if (c == '>') { memcpy(p, "&gt;", 4); p += 4; }
            else if (c == '"') { memcpy(p, "&quot;", 6); p += 6; }
            else if (c == '\'') { memcpy(p, "&#39;", 5); p += 5; }
            else { *p++ = c; }
        }
        return res;
    }
}

#endif /* NV_STRINGS_H */
