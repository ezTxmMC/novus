/* nv_regex.h - zero-dependency linear-time Thompson NFA / PikeVM regex engine.
 * Part of the Novus runtime; included by novus_rt.h when NV_USE_REGEX is set.
 * Supports: . ^ $ * + ? *? +? ?? {m,n} [...] [^...] | (...) (?:...) \d\D\w\W\s\S.
 * Worst-case time O(textLen * progLen): immune to catastrophic backtracking. */
#ifndef NV_REGEX_H
#define NV_REGEX_H

#define NV_RE_MAX_INST 4096
#define NV_RE_MAX_CLASSES 256
#define NV_RE_MAX_GROUPS 16
#define NV_RE_MAX_SLOTS (NV_RE_MAX_GROUPS * 2)
#define NV_RE_CACHE_SIZE 16

enum {
    NV_RE_CHAR = 1,
    NV_RE_ANY,
    NV_RE_CLASS,
    NV_RE_BOL,
    NV_RE_EOL,
    NV_RE_SPLIT,
    NV_RE_JMP,
    NV_RE_SAVE,
    NV_RE_MATCH
};

typedef struct NvReInst {
    unsigned char op;
    unsigned char ch;
    unsigned short x;
    unsigned short y;
} NvReInst;

typedef struct NvReProg {
    NvReInst *inst;
    int len;
    int cap;
    unsigned char (*classes)[32];
    int nclasses;
    int capclasses;
    int ngroups;
    int hasFirstLit;
    unsigned char firstLit;
} NvReProg;

typedef struct NvReParser {
    const char *pat;
    int pos;
    int len;
    NvReProg *prog;
    int error;
    int depth;
} NvReParser;

static void nv_re_prog_free(NvReProg *p) {
    if (!p) {
        return;
    }
    free(p->inst);
    free(p->classes);
    free(p);
}

static int nv_re_emit(NvReParser *ps, unsigned char op, unsigned char ch, int x, int y) {
    NvReProg *p = ps->prog;
    if (ps->error || p->len >= NV_RE_MAX_INST) {
        ps->error = 1;
        return 0;
    }
    if (p->len >= p->cap) {
        int ncap = p->cap ? p->cap * 2 : 64;
        NvReInst *ni = (NvReInst *)realloc(p->inst, (size_t)ncap * sizeof(NvReInst));
        if (!ni) {
            ps->error = 1;
            return 0;
        }
        p->inst = ni;
        p->cap = ncap;
    }
    p->inst[p->len].op = op;
    p->inst[p->len].ch = ch;
    p->inst[p->len].x = (unsigned short)x;
    p->inst[p->len].y = (unsigned short)y;
    return p->len++;
}

static int nv_re_alloc_class(NvReParser *ps) {
    NvReProg *p = ps->prog;
    if (ps->error || p->nclasses >= NV_RE_MAX_CLASSES) {
        ps->error = 1;
        return 0;
    }
    if (p->nclasses >= p->capclasses) {
        int ncap = p->capclasses ? p->capclasses * 2 : 16;
        unsigned char (*nc)[32] = (unsigned char (*)[32])realloc(p->classes, (size_t)ncap * 32);
        if (!nc) {
            ps->error = 1;
            return 0;
        }
        p->classes = nc;
        p->capclasses = ncap;
    }
    memset(p->classes[p->nclasses], 0, 32);
    return p->nclasses++;
}

static void nv_re_cls_set(unsigned char cls[32], unsigned char c) {
    cls[c >> 3] |= (unsigned char)(1u << (c & 7));
}

static int nv_re_cls_test(const unsigned char cls[32], unsigned char c) {
    return (cls[c >> 3] & (unsigned char)(1u << (c & 7))) != 0;
}

static void nv_re_cls_add_shorthand(unsigned char cls[32], char code) {
    int c;
    int neg = (code == 'D' || code == 'W' || code == 'S');
    char low = neg ? (char)(code - 'A' + 'a') : code;
    for (c = 0; c < 256; c++) {
        int hit = 0;
        if (low == 'd') {
            hit = (c >= '0' && c <= '9');
        } else if (low == 'w') {
            hit = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
        } else if (low == 's') {
            hit = (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v');
        }
        if (neg ? !hit : hit) {
            nv_re_cls_set(cls, (unsigned char)c);
        }
    }
}

static int nv_re_parse_escape_byte(NvReParser *ps, unsigned char *out) {
    char c;
    if (ps->pos >= ps->len) {
        ps->error = 1;
        return 0;
    }
    c = ps->pat[ps->pos++];
    if (c == 'n') { *out = '\n'; return 1; }
    if (c == 'r') { *out = '\r'; return 1; }
    if (c == 't') { *out = '\t'; return 1; }
    if (c == 'f') { *out = '\f'; return 1; }
    if (c == 'v') { *out = '\v'; return 1; }
    *out = (unsigned char)c;
    return 1;
}

static int nv_re_parse_class(NvReParser *ps) {
    int cid = nv_re_alloc_class(ps);
    unsigned char *cls;
    int neg = 0;
    int first = 1;
    if (ps->error) {
        return 0;
    }
    cls = ps->prog->classes[cid];
    if (ps->pos < ps->len && ps->pat[ps->pos] == '^') {
        neg = 1;
        ps->pos++;
    }
    while (ps->pos < ps->len) {
        unsigned char lo = 0;
        char c = ps->pat[ps->pos];
        if (c == ']' && !first) {
            ps->pos++;
            if (neg) {
                int i;
                for (i = 0; i < 32; i++) {
                    cls[i] = (unsigned char)(~cls[i]);
                }
            }
            return nv_re_emit(ps, NV_RE_CLASS, 0, cid, 0);
        }
        first = 0;
        ps->pos++;
        if (c == '\\') {
            if (ps->pos >= ps->len) {
                ps->error = 1;
                return 0;
            }
            {
                char esc = ps->pat[ps->pos];
                if (esc == 'd' || esc == 'D' || esc == 'w' || esc == 'W' || esc == 's' || esc == 'S') {
                    ps->pos++;
                    nv_re_cls_add_shorthand(cls, esc);
                    continue;
                }
            }
            nv_re_parse_escape_byte(ps, &lo);
        } else {
            lo = (unsigned char)c;
        }
        if (ps->pos + 1 < ps->len && ps->pat[ps->pos] == '-' && ps->pat[ps->pos + 1] != ']') {
            unsigned char hi = 0;
            int k;
            ps->pos++;
            if (ps->pat[ps->pos] == '\\') {
                ps->pos++;
                nv_re_parse_escape_byte(ps, &hi);
            } else {
                hi = (unsigned char)ps->pat[ps->pos++];
            }
            if (hi < lo) {
                ps->error = 1;
                return 0;
            }
            for (k = lo; k <= hi; k++) {
                nv_re_cls_set(cls, (unsigned char)k);
            }
        } else {
            nv_re_cls_set(cls, lo);
        }
    }
    ps->error = 1;
    return 0;
}

static void nv_re_parse_alt(NvReParser *ps);

static void nv_re_clone_range(NvReParser *ps, int from, int to) {
    int i;
    int delta = ps->prog->len - from;
    for (i = from; i < to; i++) {
        NvReInst ins = ps->prog->inst[i];
        int x = ins.x;
        int y = ins.y;
        if (ins.op == NV_RE_JMP) {
            x += delta;
        } else if (ins.op == NV_RE_SPLIT) {
            x += delta;
            y += delta;
        }
        nv_re_emit(ps, ins.op, ins.ch, x, y);
        if (ps->error) {
            return;
        }
    }
}

static void nv_re_insert_before(NvReParser *ps, int at, unsigned char op, int x, int y) {
    NvReProg *p = ps->prog;
    int i;
    nv_re_emit(ps, NV_RE_JMP, 0, 0, 0);
    if (ps->error) {
        return;
    }
    for (i = p->len - 1; i > at; i--) {
        NvReInst ins = p->inst[i - 1];
        if (ins.op == NV_RE_JMP) {
            if (ins.x >= at) {
                ins.x++;
            }
        } else if (ins.op == NV_RE_SPLIT) {
            if (ins.x >= at) {
                ins.x++;
            }
            if (ins.y >= at) {
                ins.y++;
            }
        }
        p->inst[i] = ins;
    }
    p->inst[at].op = op;
    p->inst[at].ch = 0;
    p->inst[at].x = (unsigned short)x;
    p->inst[at].y = (unsigned short)y;
}

static int nv_re_parse_atom(NvReParser *ps) {
    char c;
    if (ps->pos >= ps->len || ps->error) {
        return 0;
    }
    c = ps->pat[ps->pos];
    if (c == '|' || c == ')') {
        return 0;
    }
    if (c == '*' || c == '+' || c == '?') {
        ps->error = 1;
        return 0;
    }
    ps->pos++;
    if (c == '^') {
        nv_re_emit(ps, NV_RE_BOL, 0, 0, 0);
        return 1;
    }
    if (c == '$') {
        nv_re_emit(ps, NV_RE_EOL, 0, 0, 0);
        return 1;
    }
    if (c == '.') {
        nv_re_emit(ps, NV_RE_ANY, 0, 0, 0);
        return 1;
    }
    if (c == '[') {
        nv_re_parse_class(ps);
        return 1;
    }
    if (c == '(') {
        int capturing = 1;
        int grp = -1;
        if (ps->depth >= 128) {
            ps->error = 1;
            return 0;
        }
        ps->depth++;
        if (ps->pos + 1 < ps->len && ps->pat[ps->pos] == '?' && ps->pat[ps->pos + 1] == ':') {
            capturing = 0;
            ps->pos += 2;
        }
        if (capturing && ps->prog->ngroups < NV_RE_MAX_GROUPS) {
            grp = ps->prog->ngroups++;
            nv_re_emit(ps, NV_RE_SAVE, 0, grp * 2, 0);
        }
        nv_re_parse_alt(ps);
        ps->depth--;
        if (ps->pos >= ps->len || ps->pat[ps->pos] != ')') {
            ps->error = 1;
            return 0;
        }
        ps->pos++;
        if (grp >= 0) {
            nv_re_emit(ps, NV_RE_SAVE, 0, grp * 2 + 1, 0);
        }
        return 1;
    }
    if (c == '\\') {
        unsigned char b = 0;
        if (ps->pos >= ps->len) {
            ps->error = 1;
            return 0;
        }
        {
            char esc = ps->pat[ps->pos];
            if (esc == 'd' || esc == 'D' || esc == 'w' || esc == 'W' || esc == 's' || esc == 'S') {
                int cid = nv_re_alloc_class(ps);
                ps->pos++;
                if (!ps->error) {
                    nv_re_cls_add_shorthand(ps->prog->classes[cid], esc);
                    nv_re_emit(ps, NV_RE_CLASS, 0, cid, 0);
                }
                return 1;
            }
        }
        nv_re_parse_escape_byte(ps, &b);
        nv_re_emit(ps, NV_RE_CHAR, b, 0, 0);
        return 1;
    }
    nv_re_emit(ps, NV_RE_CHAR, (unsigned char)c, 0, 0);
    return 1;
}

static int nv_re_parse_brace_quant(NvReParser *ps, int *minOut, int *maxOut) {
    int save = ps->pos;
    int minV = 0, maxV = -1;
    int hasMin = 0, hasComma = 0, hasMax = 0;
    if (ps->pos >= ps->len || ps->pat[ps->pos] != '{') {
        return 0;
    }
    ps->pos++;
    while (ps->pos < ps->len && ps->pat[ps->pos] >= '0' && ps->pat[ps->pos] <= '9') {
        hasMin = 1;
        minV = minV * 10 + (ps->pat[ps->pos] - '0');
        if (minV > 256) {
            ps->error = 1;
            return 0;
        }
        ps->pos++;
    }
    if (!hasMin) {
        ps->pos = save;
        return 0;
    }
    if (ps->pos < ps->len && ps->pat[ps->pos] == ',') {
        hasComma = 1;
        ps->pos++;
        maxV = 0;
        while (ps->pos < ps->len && ps->pat[ps->pos] >= '0' && ps->pat[ps->pos] <= '9') {
            hasMax = 1;
            maxV = maxV * 10 + (ps->pat[ps->pos] - '0');
            if (maxV > 256) {
                ps->error = 1;
                return 0;
            }
            ps->pos++;
        }
        if (!hasMax) {
            maxV = -1;
        }
    } else {
        maxV = minV;
    }
    if (ps->pos >= ps->len || ps->pat[ps->pos] != '}') {
        ps->pos = save;
        return 0;
    }
    ps->pos++;
    if (hasComma && maxV >= 0 && maxV < minV) {
        ps->error = 1;
        return 0;
    }
    *minOut = minV;
    *maxOut = maxV;
    return 1;
}

static void nv_re_parse_piece(NvReParser *ps) {
    int atomStart = ps->prog->len;
    int atomEnd;
    if (!nv_re_parse_atom(ps) || ps->error) {
        return;
    }
    atomEnd = ps->prog->len;
    if (ps->pos >= ps->len) {
        return;
    }
    {
        char q = ps->pat[ps->pos];
        int lazy = 0;
        if (q == '*' || q == '+' || q == '?') {
            ps->pos++;
            if (ps->pos < ps->len && ps->pat[ps->pos] == '?') {
                lazy = 1;
                ps->pos++;
            }
            if (q == '?') {
                int after = atomEnd + 1;
                nv_re_insert_before(ps, atomStart, NV_RE_SPLIT, lazy ? after : atomStart + 1, lazy ? atomStart + 1 : after);
            } else if (q == '+') {
                int next = ps->prog->len + 1;
                nv_re_emit(ps, NV_RE_SPLIT, 0, lazy ? next : atomStart, lazy ? atomStart : next);
            } else {
                int after = atomEnd + 2;
                nv_re_insert_before(ps, atomStart, NV_RE_SPLIT, lazy ? after : atomStart + 1, lazy ? atomStart + 1 : after);
                nv_re_emit(ps, NV_RE_JMP, 0, atomStart, 0);
            }
            return;
        }
        if (q == '{') {
            int minV = 0, maxV = 0;
            if (nv_re_parse_brace_quant(ps, &minV, &maxV)) {
                int k;
                if (ps->pos < ps->len && ps->pat[ps->pos] == '?') {
                    lazy = 1;
                    ps->pos++;
                }
                if (minV == 0) {
                    /* drop original copy and re-emit via copies */
                    int savedLen = atomEnd - atomStart;
                    NvReInst *tmp = (NvReInst *)malloc((size_t)savedLen * sizeof(NvReInst));
                    if (!tmp) {
                        ps->error = 1;
                        return;
                    }
                    memcpy(tmp, ps->prog->inst + atomStart, (size_t)savedLen * sizeof(NvReInst));
                    ps->prog->len = atomStart;
                    if (maxV < 0) {
                        int sPos = ps->prog->len;
                        for (k = 0; k < savedLen; k++) {
                            NvReInst ins = tmp[k];
                            nv_re_emit(ps, ins.op, ins.ch, ins.x, ins.y);
                        }
                        {
                            int after = ps->prog->len + 2;
                            nv_re_insert_before(ps, sPos, NV_RE_SPLIT, lazy ? after : sPos + 1, lazy ? sPos + 1 : after);
                            nv_re_emit(ps, NV_RE_JMP, 0, sPos, 0);
                        }
                    } else {
                        for (k = 0; k < maxV; k++) {
                            int cStart = ps->prog->len;
                            int delta = cStart - atomStart;
                            int j;
                            for (j = 0; j < savedLen; j++) {
                                NvReInst ins = tmp[j];
                                int x = ins.x, y = ins.y;
                                if (ins.op == NV_RE_JMP) { x += delta; }
                                else if (ins.op == NV_RE_SPLIT) { x += delta; y += delta; }
                                nv_re_emit(ps, ins.op, ins.ch, x, y);
                            }
                            {
                                int after = ps->prog->len + 1;
                                nv_re_insert_before(ps, cStart, NV_RE_SPLIT, lazy ? after : cStart + 1, lazy ? cStart + 1 : after);
                            }
                        }
                    }
                    free(tmp);
                    return;
                }
                for (k = 1; k < minV; k++) {
                    nv_re_clone_range(ps, atomStart, atomEnd);
                }
                if (maxV < 0) {
                    int repStart = ps->prog->len;
                    nv_re_clone_range(ps, atomStart, atomEnd);
                    {
                        int after = ps->prog->len + 2;
                        nv_re_insert_before(ps, repStart, NV_RE_SPLIT, lazy ? after : repStart + 1, lazy ? repStart + 1 : after);
                        nv_re_emit(ps, NV_RE_JMP, 0, repStart, 0);
                    }
                } else {
                    for (k = minV; k < maxV; k++) {
                        int optStart = ps->prog->len;
                        nv_re_clone_range(ps, atomStart, atomEnd);
                        {
                            int after = ps->prog->len + 1;
                            nv_re_insert_before(ps, optStart, NV_RE_SPLIT, lazy ? after : optStart + 1, lazy ? optStart + 1 : after);
                        }
                    }
                }
            }
        }
    }
}

static void nv_re_parse_concat(NvReParser *ps) {
    while (ps->pos < ps->len && !ps->error) {
        char c = ps->pat[ps->pos];
        if (c == '|' || c == ')') {
            break;
        }
        nv_re_parse_piece(ps);
    }
}

static void nv_re_parse_alt(NvReParser *ps) {
    int branchStart = ps->prog->len;
    nv_re_parse_concat(ps);
    while (ps->pos < ps->len && ps->pat[ps->pos] == '|' && !ps->error) {
        int jmpIdx, rightStart;
        ps->pos++;
        nv_re_insert_before(ps, branchStart, NV_RE_SPLIT, branchStart + 1, 0);
        jmpIdx = nv_re_emit(ps, NV_RE_JMP, 0, 0, 0);
        rightStart = ps->prog->len;
        ps->prog->inst[branchStart].y = (unsigned short)rightStart;
        nv_re_parse_concat(ps);
        ps->prog->inst[jmpIdx].x = (unsigned short)ps->prog->len;
    }
}

static NvReProg *nv_re_compile(const char *pat, int patLen) {
    NvReProg *p = (NvReProg *)calloc(1, sizeof(NvReProg));
    NvReParser ps;
    if (!p) {
        return 0;
    }
    p->ngroups = 1;
    ps.pat = pat;
    ps.pos = 0;
    ps.len = patLen;
    ps.prog = p;
    ps.error = 0;
    ps.depth = 0;
    nv_re_emit(&ps, NV_RE_SAVE, 0, 0, 0);
    nv_re_parse_alt(&ps);
    if (!ps.error && ps.pos != ps.len) {
        ps.error = 1;
    }
    nv_re_emit(&ps, NV_RE_SAVE, 0, 1, 0);
    nv_re_emit(&ps, NV_RE_MATCH, 0, 0, 0);
    if (ps.error) {
        nv_re_prog_free(p);
        return 0;
    }
    /* Detect a leading literal byte (skipping initial SAVE ops) for memchr skip. */
    {
        int pc = 0;
        while (pc < p->len && p->inst[pc].op == NV_RE_SAVE) {
            pc++;
        }
        if (pc < p->len && p->inst[pc].op == NV_RE_CHAR) {
            p->hasFirstLit = 1;
            p->firstLit = p->inst[pc].ch;
        }
    }
    return p;
}

typedef struct NvReCacheEntry {
    char *pat;
    int len;
    NvReProg *prog;
} NvReCacheEntry;

typedef struct NvReThread {
    int pc;
    int saved[NV_RE_MAX_SLOTS];
} NvReThread;

typedef struct NvReList {
    NvReThread *t;
    int len;
    int *seen;
    int gen;
} NvReList;

static NV_TLS NvReCacheEntry nv_re_cache[NV_RE_CACHE_SIZE];
static NV_TLS int nv_re_cache_next = 0;
static NV_TLS NvReThread *nv_re_sc_ct = 0;
static NV_TLS NvReThread *nv_re_sc_nt = 0;
static NV_TLS int *nv_re_sc_cs = 0;
static NV_TLS int *nv_re_sc_ns = 0;
static NV_TLS int nv_re_sc_cap = 0;
static NV_TLS int nv_re_sc_gen = 1;

static void nv_re_tls_cleanup(void) {
    int i;
    for (i = 0; i < NV_RE_CACHE_SIZE; i++) {
        free(nv_re_cache[i].pat);
        nv_re_prog_free(nv_re_cache[i].prog);
        nv_re_cache[i].pat = 0;
        nv_re_cache[i].prog = 0;
        nv_re_cache[i].len = 0;
    }
    nv_re_cache_next = 0;
    free(nv_re_sc_ct); nv_re_sc_ct = 0;
    free(nv_re_sc_nt); nv_re_sc_nt = 0;
    free(nv_re_sc_cs); nv_re_sc_cs = 0;
    free(nv_re_sc_ns); nv_re_sc_ns = 0;
    nv_re_sc_cap = 0;
    nv_re_sc_gen = 1;
}

static int nv_re_ensure_scratch(int need) {
    if (NV_LIKELY(need <= nv_re_sc_cap)) {
        return 1;
    }
    {
        int cap = nv_re_sc_cap ? nv_re_sc_cap : 64;
        NvReThread *ct, *nt;
        int *cs, *ns;
        while (cap < need) { cap *= 2; }
        ct = (NvReThread *)malloc((size_t)cap * sizeof(NvReThread));
        nt = (NvReThread *)malloc((size_t)cap * sizeof(NvReThread));
        cs = (int *)calloc((size_t)cap, sizeof(int));
        ns = (int *)calloc((size_t)cap, sizeof(int));
        if (!ct || !nt || !cs || !ns) {
            free(ct); free(nt); free(cs); free(ns);
            return 0;
        }
        free(nv_re_sc_ct); free(nv_re_sc_nt); free(nv_re_sc_cs); free(nv_re_sc_ns);
        nv_re_sc_ct = ct; nv_re_sc_nt = nt;
        nv_re_sc_cs = cs; nv_re_sc_ns = ns;
        nv_re_sc_cap = cap;
        nv_re_sc_gen = 1;
        return 1;
    }
}

static NvReProg *nv_re_get(const char *pat, int patLen) {
    int i;
    static int nv_re_cleanup_reg = 0;
    for (i = 0; i < NV_RE_CACHE_SIZE; i++) {
        if (nv_re_cache[i].prog && nv_re_cache[i].len == patLen && memcmp(nv_re_cache[i].pat, pat, (size_t)patLen) == 0) {
            return nv_re_cache[i].prog;
        }
    }
    {
        NvReProg *p = nv_re_compile(pat, patLen);
        int slot;
        if (!p) {
            return 0;
        }
        if (!NV_ATOMIC_LOAD(&nv_re_cleanup_reg)) {
            nv_gc_register_tls_cleanup(nv_re_tls_cleanup);
            NV_ATOMIC_STORE(&nv_re_cleanup_reg, 1);
        }
        slot = nv_re_cache_next;
        nv_re_cache_next = (nv_re_cache_next + 1) % NV_RE_CACHE_SIZE;
        free(nv_re_cache[slot].pat);
        nv_re_prog_free(nv_re_cache[slot].prog);
        nv_re_cache[slot].pat = (char *)malloc((size_t)patLen + 1);
        if (nv_re_cache[slot].pat) {
            memcpy(nv_re_cache[slot].pat, pat, (size_t)patLen);
            nv_re_cache[slot].pat[patLen] = 0;
            nv_re_cache[slot].len = patLen;
            nv_re_cache[slot].prog = p;
            return p;
        }
        nv_re_cache[slot].prog = 0;
        nv_re_cache[slot].len = 0;
        return p;
    }
}

static void nv_re_add_thread(NvReProg *p, NvReList *list, int pc, const int *saved,
                             const char *text, int pos, int len, int nslots, int depth) {
    NvReInst *ins;
    if (pc < 0 || pc >= p->len || list->seen[pc] == list->gen || depth > 256) {
        return;
    }
    list->seen[pc] = list->gen;
    ins = &p->inst[pc];
    if (ins->op == NV_RE_JMP) {
        nv_re_add_thread(p, list, ins->x, saved, text, pos, len, nslots, depth + 1);
        return;
    }
    if (ins->op == NV_RE_SPLIT) {
        nv_re_add_thread(p, list, ins->x, saved, text, pos, len, nslots, depth + 1);
        nv_re_add_thread(p, list, ins->y, saved, text, pos, len, nslots, depth + 1);
        return;
    }
    if (ins->op == NV_RE_SAVE) {
        int nextSaved[NV_RE_MAX_SLOTS];
        memcpy(nextSaved, saved, (size_t)nslots * sizeof(int));
        if (ins->x < nslots) {
            nextSaved[ins->x] = pos;
        }
        nv_re_add_thread(p, list, pc + 1, nextSaved, text, pos, len, nslots, depth + 1);
        return;
    }
    if (ins->op == NV_RE_BOL) {
        if (pos == 0 || text[pos - 1] == '\n') {
            nv_re_add_thread(p, list, pc + 1, saved, text, pos, len, nslots, depth + 1);
        }
        return;
    }
    if (ins->op == NV_RE_EOL) {
        if (pos == len || text[pos] == '\n') {
            nv_re_add_thread(p, list, pc + 1, saved, text, pos, len, nslots, depth + 1);
        }
        return;
    }
    list->t[list->len].pc = pc;
    memcpy(list->t[list->len].saved, saved, (size_t)nslots * sizeof(int));
    list->len++;
}

/* Unanchored leftmost-first PikeVM search starting at `startPos`.
 * Reuses per-thread scratch buffers (zero per-match malloc) and skips directly
 * via memchr when the pattern starts with a literal byte. */
static int nv_re_exec(NvReProg *p, const char *text, int len, int startPos, int outSaved[NV_RE_MAX_SLOTS]) {
    int nslots = p->ngroups * 2;
    NvReList clist, nlist;
    int initSaved[NV_RE_MAX_SLOTS];
    int matched = 0;
    int pos, i;
    if (!nv_re_ensure_scratch(p->len)) {
        return 0;
    }
    if (nv_re_sc_gen > 1000000000) {
        memset(nv_re_sc_cs, 0, (size_t)nv_re_sc_cap * sizeof(int));
        memset(nv_re_sc_ns, 0, (size_t)nv_re_sc_cap * sizeof(int));
        nv_re_sc_gen = 1;
    }
    clist.t = nv_re_sc_ct; clist.seen = nv_re_sc_cs;
    nlist.t = nv_re_sc_nt; nlist.seen = nv_re_sc_ns;
    clist.len = 0; clist.gen = ++nv_re_sc_gen;
    nlist.len = 0; nlist.gen = ++nv_re_sc_gen;
    for (i = 0; i < nslots; i++) {
        initSaved[i] = -1;
        outSaved[i] = -1;
    }
    for (pos = startPos; pos <= len; pos++) {
        if (!matched) {
            if (clist.len == 0 && p->hasFirstLit) {
                if (pos >= len) {
                    break;
                }
                const char *hit = (const char *)memchr(text + pos, p->firstLit, (size_t)(len - pos));
                if (!hit) {
                    break;
                }
                pos = (int)(hit - text);
            }
            nv_re_add_thread(p, &clist, 0, initSaved, text, pos, len, nslots, 0);
        }
        if (clist.len == 0 && matched) {
            break;
        }
        nlist.len = 0;
        nlist.gen = ++nv_re_sc_gen;
        for (i = 0; i < clist.len; i++) {
            NvReThread *th = &clist.t[i];
            NvReInst *ins = &p->inst[th->pc];
            if (ins->op == NV_RE_MATCH) {
                memcpy(outSaved, th->saved, (size_t)nslots * sizeof(int));
                matched = 1;
                break; /* leftmost-first priority: stop lower-priority threads */
            }
            if (pos >= len) {
                continue;
            }
            {
                unsigned char ch = (unsigned char)text[pos];
                int ok = 0;
                if (ins->op == NV_RE_CHAR) {
                    ok = (ch == ins->ch);
                } else if (ins->op == NV_RE_ANY) {
                    ok = (ch != '\n');
                } else if (ins->op == NV_RE_CLASS) {
                    ok = nv_re_cls_test(p->classes[ins->x], ch);
                }
                if (ok) {
                    nv_re_add_thread(p, &nlist, th->pc + 1, th->saved, text, pos + 1, len, nslots, 0);
                }
            }
        }
        {
            NvReList tmp = clist;
            clist = nlist;
            nlist = tmp;
        }
    }
    return matched;
}

static NvReProg *nv_re_require(nv patVal) {
    int plen;
    const char *pat = nv_bin(patVal, &plen);
    NvReProg *p = nv_re_get(pat, plen);
    if (!p) {
        nv_error("regex: invalid pattern '%s'", nv_display(patVal));
    }
    return p;
}

static nv nv_regex_valid(nv patVal) {
    int plen;
    const char *pat = nv_bin(patVal, &plen);
    return nv_bool(nv_re_get(pat, plen) != 0);
}

static nv nv_regex_test(nv patVal, nv textVal) {
    NvReProg *p = nv_re_require(patVal);
    int len;
    const char *text = nv_bin(textVal, &len);
    int saved[NV_RE_MAX_SLOTS];
    return nv_bool(nv_re_exec(p, text, len, 0, saved));
}

static nv nv_regex_find(nv patVal, nv textVal) {
    NvReProg *p = nv_re_require(patVal);
    int len;
    const char *text = nv_bin(textVal, &len);
    int saved[NV_RE_MAX_SLOTS];
    if (!nv_re_exec(p, text, len, 0, saved)) {
        return &nv_empty_str_val;
    }
    return nv_strn(text + saved[0], saved[1] - saved[0]);
}

static nv nv_regex_groups(nv patVal, nv textVal) {
    NvReProg *p = nv_re_require(patVal);
    int len, i;
    const char *text = nv_bin(textVal, &len);
    int saved[NV_RE_MAX_SLOTS];
    nv out = nv_arr();
    if (!nv_re_exec(p, text, len, 0, saved)) {
        return out;
    }
    for (i = 0; i < p->ngroups; i++) {
        int s = saved[i * 2];
        int e = saved[i * 2 + 1];
        if (s >= 0 && e >= s) {
            nv_arr_push(out->a, nv_strn(text + s, e - s));
        } else {
            nv_arr_push(out->a, &nv_empty_str_val);
        }
    }
    return out;
}

static nv nv_regex_match(nv patVal, nv textVal) {
    NvReProg *p = nv_re_require(patVal);
    int len, i;
    const char *text = nv_bin(textVal, &len);
    int saved[NV_RE_MAX_SLOTS];
    nv res = nv_map_val_cap(5);
    nv groups = nv_arr();
    int hit = nv_re_exec(p, text, len, 0, saved);
    nv_map_set_static(res->m, "matched", nv_bool(hit));
    if (hit) {
        nv_map_set_static(res->m, "text", nv_strn(text + saved[0], saved[1] - saved[0]));
        nv_map_set_static(res->m, "start", nv_int(saved[0]));
        nv_map_set_static(res->m, "end", nv_int(saved[1]));
        for (i = 0; i < p->ngroups; i++) {
            int s = saved[i * 2];
            int e = saved[i * 2 + 1];
            if (s >= 0 && e >= s) {
                nv_arr_push(groups->a, nv_strn(text + s, e - s));
            } else {
                nv_arr_push(groups->a, &nv_empty_str_val);
            }
        }
    } else {
        nv_map_set_static(res->m, "text", &nv_empty_str_val);
        nv_map_set_static(res->m, "start", nv_int(-1));
        nv_map_set_static(res->m, "end", nv_int(-1));
    }
    nv_map_set_static(res->m, "groups", groups);
    return res;
}

static nv nv_regex_find_all(nv patVal, nv textVal) {
    NvReProg *p = nv_re_require(patVal);
    int len, pos = 0;
    const char *text = nv_bin(textVal, &len);
    int saved[NV_RE_MAX_SLOTS];
    nv out = nv_arr();
    while (pos <= len && nv_re_exec(p, text, len, pos, saved)) {
        nv_arr_push(out->a, nv_strn(text + saved[0], saved[1] - saved[0]));
        if (saved[1] > saved[0]) {
            pos = saved[1];
        } else {
            pos = saved[1] + 1;
        }
    }
    return out;
}

static void nv_re_append_repl(NvSb *sb, const char *repl, int rlen, const char *text, const int *saved, int ngroups) {
    int i = 0;
    while (i < rlen) {
        if (repl[i] == '$' && i + 1 < rlen) {
            char next = repl[i + 1];
            if (next == '$') {
                nv_sb_addc(sb, '$');
                i += 2;
                continue;
            }
            if (next >= '0' && next <= '9') {
                int g = next - '0';
                if (g < ngroups && saved[g * 2] >= 0 && saved[g * 2 + 1] >= saved[g * 2]) {
                    nv_sb_addn(sb, text + saved[g * 2], saved[g * 2 + 1] - saved[g * 2]);
                }
                i += 2;
                continue;
            }
        }
        nv_sb_addc(sb, repl[i]);
        i++;
    }
}

static nv nv_regex_replace_impl(nv patVal, nv textVal, nv replVal, int all) {
    NvReProg *p = nv_re_require(patVal);
    int len, rlen, pos = 0;
    const char *text = nv_bin(textVal, &len);
    const char *repl = nv_bin(replVal, &rlen);
    int saved[NV_RE_MAX_SLOTS];
    NvSb sb;
    nv_sb_init(&sb);
    while (pos <= len && nv_re_exec(p, text, len, pos, saved)) {
        if (saved[0] > pos) {
            nv_sb_addn(&sb, text + pos, saved[0] - pos);
        }
        nv_re_append_repl(&sb, repl, rlen, text, saved, p->ngroups);
        if (!all) {
            pos = saved[1];
            break;
        }
        if (saved[1] > saved[0]) {
            pos = saved[1];
        } else {
            if (saved[1] < len) {
                nv_sb_addc(&sb, text[saved[1]]);
            }
            pos = saved[1] + 1;
        }
    }
    if (pos < len) {
        nv_sb_addn(&sb, text + pos, len - pos);
    }
    return nv_sb_finish_val(&sb);
}

static nv nv_regex_replace(nv patVal, nv textVal, nv replVal) {
    return nv_regex_replace_impl(patVal, textVal, replVal, 0);
}

static nv nv_regex_replace_all(nv patVal, nv textVal, nv replVal) {
    return nv_regex_replace_impl(patVal, textVal, replVal, 1);
}

static nv nv_regex_split(nv patVal, nv textVal) {
    NvReProg *p = nv_re_require(patVal);
    int len, pos = 0;
    const char *text = nv_bin(textVal, &len);
    int saved[NV_RE_MAX_SLOTS];
    nv out = nv_arr();
    while (pos <= len && nv_re_exec(p, text, len, pos, saved)) {
        nv_arr_push(out->a, nv_strn(text + pos, saved[0] - pos));
        if (saved[1] > saved[0]) {
            pos = saved[1];
        } else {
            if (saved[1] >= len) {
                pos = len + 1;
                break;
            }
            pos = saved[1] + 1;
        }
    }
    if (pos <= len) {
        nv_arr_push(out->a, nv_strn(text + pos, len - pos));
    }
    return out;
}

#endif /* NV_REGEX_H */
