/* nv_invoke.h - method calls on any value, inline caches and iteration. Part of the Novus runtime; included by novus_rt.h. */
#ifndef NV_INVOKE_H
#define NV_INVOKE_H

/* ------------------------------------------------------------------ */
/* Method calls on any value                                           */
/* ------------------------------------------------------------------ */

#define NV_MCACHE 2048
typedef struct NvMember {
    NvClass *cls;
    const char *name;
    int arity;
    int slot;          /* >= 0: field slot, -1: method */
    const char *ftype; /* declared field type, for setter coercion */
    signed char kind;  /* nv_type_kind of ftype */
    NvMethodFn fn;
} NvMember;
static NV_TLS NvMember *nv_mcache = 0;

static void nv_mcache_tls_cleanup(void) {
    free(nv_mcache);
    nv_mcache = 0;
}

static NvMember *nv_resolve_member(NvClass *c, const char *name, int arity) {
    size_t h;
    NvMember *e;
    NvMethod *m;
    int at;
    if (NV_UNLIKELY(!nv_mcache)) {
        static int nv_mcache_cleanup_reg = 0;
        nv_mcache = (NvMember *)calloc(NV_MCACHE, sizeof(NvMember));
        if (!nv_mcache) {
            nv_error("out of memory");
        }
        if (!NV_ATOMIC_LOAD(&nv_mcache_cleanup_reg)) {
            nv_gc_register_tls_cleanup(nv_mcache_tls_cleanup);
            NV_ATOMIC_STORE(&nv_mcache_cleanup_reg, 1);
        }
    }
    h = (((size_t)(uintptr_t)c >> 4) ^ ((size_t)(uintptr_t)name >> 2)
         ^ (size_t)(arity * 31)) & (size_t)(NV_MCACHE - 1);
    e = &nv_mcache[h];
    if (e->cls == c && e->name == name && e->arity == arity) {
        return e;
    }
    at = nv_field_index(c, name);
    if (at >= 0) {
        const char *ftype = 0;
        nv_field_name_at(c, at, &ftype);
        e->cls = c;
        e->name = name;
        e->arity = arity;
        e->slot = at;
        e->ftype = ftype;
        e->kind = ftype ? nv_type_kind(ftype) : 0;
        e->fn = 0;
        return e;
    }
    m = nv_class_find_method(c, name, arity);
    if (!m) {
        return 0;
    }
    e->cls = c;
    e->name = name;
    e->arity = arity;
    e->slot = -1;
    e->ftype = 0;
    e->fn = m->fn;
    return e;
}

static inline nv nv_str_char_at(nv t, long long i) {
    if (NV_UNLIKELY((unsigned long long)i >= (unsigned long long)t->slen)) {
        nv_error("charAt index %lld out of bounds (length %d)", i, t->slen);
    }
    return nv_strn(t->s + i, 1);
}

static NV_NOINLINE NV_COLD nv nv_str_unknown_method(nv t, const char *name) {
    nv_error("unknown method '%s()' on '%s'", name, nv_type_name(t));
    return nv_nil;
}

static nv nv_str_m_length(nv t, nv *args, int n) {
    (void)args;
    (void)n;
    return nv_int(t->slen);
}

static nv nv_str_m_char_at(nv t, nv *args, int n) {
    return nv_str_char_at(t, n > 0 ? nv_as_int(args[0]) : 0);
}

static nv nv_str_m_contains(nv t, nv *args, int n) {
    return nv_bool(n > 0 && nv_str_index_of(t, args[0], 0) >= 0);
}

static nv nv_str_m_substring(nv t, nv *args, int n) {
    long long start = n > 0 ? nv_as_int(args[0]) : 0;
    long long end = n > 1 ? nv_as_int(args[1]) : t->slen;
    return nv_substr(t, start, end);
}

static nv nv_str_m_starts_with(nv t, nv *args, int n) {
    size_t prefixLen = 0;
    const char *prefix = "";
    if (n > 0) {
        prefix = nv_arg_text(args[0], &prefixLen);
    }
    return nv_bool(prefixLen <= (size_t)t->slen && memcmp(t->s, prefix, prefixLen) == 0);
}

static nv nv_str_m_ends_with(nv t, nv *args, int n) {
    size_t suffixLen = 0;
    const char *suffix = "";
    if (n > 0) {
        suffix = nv_arg_text(args[0], &suffixLen);
    }
    return nv_bool(suffixLen <= (size_t)t->slen && memcmp(t->s + t->slen - suffixLen, suffix, suffixLen) == 0);
}

static nv nv_str_m_split(nv t, nv *args, int n) {
    return nv_str_split(t, n > 0 ? args[0] : &nv_empty_str_val);
}

static nv nv_str_m_index_of(nv t, nv *args, int n) {
    return nv_int(n > 0 ? nv_str_index_of(t, args[0], n > 1 ? nv_as_int(args[1]) : 0) : -1);
}

static nv nv_str_m_replace(nv t, nv *args, int n) {
    if (n != 2) {
        return nv_str_unknown_method(t, "replace");
    }
    return nv_str_replace(t, args[0], args[1]);
}

static nv nv_str_m_trim(nv t, nv *args, int n) {
    (void)args;
    (void)n;
    return nv_str_trim(t);
}

static nv nv_str_m_to_upper(nv t, nv *args, int n) {
    (void)args;
    (void)n;
    return nv_str_case(t, 1);
}

static nv nv_str_m_to_lower(nv t, nv *args, int n) {
    (void)args;
    (void)n;
    return nv_str_case(t, 0);
}

typedef nv (*NvStrMethod)(nv t, nv *args, int n);

typedef struct NvStrEntry {
    const char *name;
    NvStrMethod fn;
} NvStrEntry;

static const NvStrEntry nv_str_methods[] = {
    {"length", nv_str_m_length},
    {"charAt", nv_str_m_char_at},
    {"contains", nv_str_m_contains},
    {"substring", nv_str_m_substring},
    {"startsWith", nv_str_m_starts_with},
    {"split", nv_str_m_split},
    {"indexOf", nv_str_m_index_of},
    {"endsWith", nv_str_m_ends_with},
    {"replace", nv_str_m_replace},
    {"trim", nv_str_m_trim},
    {"toUpper", nv_str_m_to_upper},
    {"toLower", nv_str_m_to_lower},
};

static nv nv_str_invoke(nv t, const char *name, nv *args, int n) {
    size_t i;
    for (i = 0; i < sizeof(nv_str_methods) / sizeof(nv_str_methods[0]); i++) {
        if (nv_str_methods[i].name[0] == name[0] && strcmp(nv_str_methods[i].name, name) == 0) {
            return nv_str_methods[i].fn(t, args, n);
        }
    }
    return nv_str_unknown_method(t, name);
}

static nv nv_invoke_args(nv t, const char *name, nv *args, int n) {
    int tt = nv_type_of(t);
    if (tt == NV_OBJ) {
        NvMember *e = nv_resolve_member(t->cls, name, n);
        if (e) {
            if (e->slot < 0) {
                return e->fn(t, args, n);
            }
            if (n == 0) {
                return nv_obj_fields(t)[e->slot];
            }
            nv_obj_fields(t)[e->slot] = nv_coerce_kind(args[0], e->kind, e->ftype);
            return nv_nil;
        }
        nv_error("unknown member '%s' on %s", name, t->cls->name);
    }
    if (tt == NV_STR) {
        return nv_str_invoke(t, name, args, n);
    }
    if (name[0] == 'l' && strcmp(name, "length") == 0) {
        if (tt == NV_ARR) {
            return nv_int(t->a->len);
        }
        if (nv_type_of(t) == NV_MAP) {
            return nv_int(t->m->len);
        }
        nv_error("'%s' has no length", nv_type_name(t));
    }
    if (tt == NV_ARR) {
        if (strcmp(name, "append") == 0 || strcmp(name, "push") == 0) {
            int i;
            for (i = 0; i < n; i++) {
                nv_arr_push(t->a, args[i]);
            }
            return nv_nil;
        }
        if (strcmp(name, "pop") == 0) {
            nv popped;
            if (t->a->len == 0) {
                nv_error("pop() on empty array");
            }
            popped = t->a->items[--t->a->len];
            t->a->items[t->a->len] = 0;
            return popped;
        }
        if (strcmp(name, "contains") == 0) {
            return nv_bool(n > 0 && nv_arr_index_of(t, args[0]) >= 0);
        }
        if (strcmp(name, "indexOf") == 0) {
            return nv_int(n > 0 ? nv_arr_index_of(t, args[0]) : -1);
        }
        if (strcmp(name, "join") == 0) {
            return nv_arr_join(t, n > 0 ? args[0] : &nv_empty_str_val);
        }
        if (strcmp(name, "clear") == 0) {
            if (t->a->len > 0 && t->a->items) {
                memset(t->a->items, 0, sizeof(nv) * (size_t)t->a->len);
            }
            t->a->len = 0;
            return nv_nil;
        }
        if (strcmp(name, "insert") == 0 && n == 2) {
            long long at = nv_as_int(args[0]);
            if (at < 0 || at > t->a->len) {
                nv_error("insert index %lld out of bounds (size %d)", at, t->a->len);
            }
            nv_arr_push(t->a, nv_nil);
            if (t->a->len - 1 > at) {
                memmove(t->a->items + at + 1, t->a->items + at, sizeof(nv) * (size_t)(t->a->len - 1 - at));
            }
            t->a->items[at] = args[1];
            return nv_nil;
        }
        if (strcmp(name, "remove") == 0 && n == 1) {
            long long at = nv_as_int(args[0]);
            if (at < 0 || at >= t->a->len) {
                nv_error("remove index %lld out of bounds (size %d)", at, t->a->len);
            }
            if (at < t->a->len - 1) {
                memmove(t->a->items + at, t->a->items + at + 1, sizeof(nv) * (size_t)(t->a->len - 1 - at));
            }
            t->a->len--;
            t->a->items[t->a->len] = 0;
            return nv_nil;
        }
    }
    if (nv_type_of(t) == NV_MAP) {
        if (strcmp(name, "has") == 0) {
            return nv_bool(n > 0 && nv_map_has_val(t->m, args[0]));
        }
        if (strcmp(name, "keys") == 0) {
            int i, len;
            nv out;
            nv_map_order(t->m);
            len = t->m->len;
            out = nv_arr_val_cap(len);
            for (i = 0; i < len; i++) {
                out->a->items[i] = nv_map_key_view(nv_map_nth(t->m, i)->key);
            }
            out->a->len = len;
            return out;
        }
        if (strcmp(name, "values") == 0) {
            int i, len;
            nv out;
            nv_map_order(t->m);
            len = t->m->len;
            out = nv_arr_val_cap(len);
            for (i = 0; i < len; i++) {
                out->a->items[i] = nv_map_nth(t->m, i)->val;
            }
            out->a->len = len;
            return out;
        }
        if (strcmp(name, "remove") == 0) {
            if (n > 0) {
                nv_map_remove(t->m, nv_display(args[0]));
            }
            return nv_nil;
        }
        if (strcmp(name, "get") == 0 && n == 2) {
            nv v = (nv_is_ptr(args[0]) && args[0]->type == NV_STR)
                       ? nv_map_get_str(t->m, args[0])
                       : nv_map_get(t->m, nv_display(args[0]));
            return v ? v : args[1];
        }
    }
    nv_error("unknown method '%s()' on '%s'", name, nv_type_name(t));
    return nv_nil;
}

static inline nv nv_invoke0(nv t, const char *name) {
    if (nv_is_ptr(t) && t->type == NV_OBJ) {
        NvMember *e = nv_resolve_member(t->cls, name, 0);
        if (e) {
            return e->slot >= 0 ? nv_obj_fields(t)[e->slot] : e->fn(t, 0, 0);
        }
    }
    return nv_invoke_args(t, name, 0, 0);
}

static inline nv nv_invoke1(nv t, const char *name, nv a) {
    nv args[1];
    if (nv_is_ptr(t) && t->type == NV_STR) {
        if (name[0] == 'c' && strcmp(name, "charAt") == 0) {
            return nv_str_char_at(t, nv_as_int(a));
        }
        if (name[0] == 's' && strcmp(name, "split") == 0) {
            return nv_str_split(t, a);
        }
    }
    args[0] = a;
    return nv_invoke_args(t, name, args, 1);
}

static inline nv nv_invoke2(nv t, const char *name, nv a, nv b) {
    nv args[2];
    if (nv_is_ptr(t) && t->type == NV_STR && name[0] == 's' && strcmp(name, "substring") == 0) {
        return nv_substr(t, nv_as_int(a), nv_as_int(b));
    }
    args[0] = a;
    args[1] = b;
    return nv_invoke_args(t, name, args, 2);
}

static inline nv nv_invoke3(nv t, const char *name, nv a, nv b, nv c) {
    nv args[3];
    args[0] = a;
    args[1] = b;
    args[2] = c;
    return nv_invoke_args(t, name, args, 3);
}

/* ------------------------------------------------------------------ */
/* Inline caches                                                       */
/* ------------------------------------------------------------------ */

typedef struct NvIc {
    NvClass *cls;
    int slot;          /* >= 0: field slot, -1: method */
    signed char kind;  /* nv_type_kind of ftype */
    const char *ftype;
    NvMethodFn fn;
} NvIc;

static NV_NOINLINE int nv_ic_fill(NvIc *ic, nv t, const char *name, int n) {
    NvMember *e;
    /* nv_ics lives in shared .bss (zero TLS overhead at process/thread start):
     * once a second thread exists, avoid mutating shared IC slots and let the
     * caller fall back to thread-local nv_mcache via nv_invoke*. */
    if (NV_UNLIKELY(nv_gc_signals_ready)) {
        return 0;
    }
    e = nv_resolve_member(t->cls, name, n);
    if (!e) {
        return 0;
    }
    ic->slot = e->slot;
    ic->kind = e->kind;
    ic->ftype = e->ftype;
    ic->fn = e->fn;
    NV_ATOMIC_STORE(&ic->cls, t->cls);
    return 1;
}

static inline int nv_is_object(nv t) { return nv_is_ptr(t) && t->type == NV_OBJ; }

static inline nv nv_ic0(NvIc *ic, nv t, const char *name) {
    if (NV_LIKELY(nv_is_object(t) && (NV_ATOMIC_LOAD(&ic->cls) == t->cls || nv_ic_fill(ic, t, name, 0)))) {
        return ic->slot >= 0 ? nv_obj_fields(t)[ic->slot] : ic->fn(t, 0, 0);
    }
    return nv_invoke_args(t, name, 0, 0);
}

static inline nv nv_ic1(NvIc *ic, nv t, const char *name, nv a) {
    nv args[1];
    if (NV_LIKELY(nv_is_object(t) && (NV_ATOMIC_LOAD(&ic->cls) == t->cls || nv_ic_fill(ic, t, name, 1)))) {
        if (ic->slot >= 0) {
            nv_obj_fields(t)[ic->slot] = nv_coerce_kind(a, ic->kind, ic->ftype);
            return nv_nil;
        }
        args[0] = a;
        return ic->fn(t, args, 1);
    }
    return nv_invoke1(t, name, a);
}

static inline nv nv_ic2(NvIc *ic, nv t, const char *name, nv a, nv b) {
    nv args[2];
    if (nv_is_object(t) && (NV_ATOMIC_LOAD(&ic->cls) == t->cls || nv_ic_fill(ic, t, name, 2)) && ic->slot < 0) {
        args[0] = a;
        args[1] = b;
        return ic->fn(t, args, 2);
    }
    return nv_invoke2(t, name, a, b);
}

static inline nv nv_ic3(NvIc *ic, nv t, const char *name, nv a, nv b, nv c) {
    nv args[3];
    if (nv_is_object(t) && (NV_ATOMIC_LOAD(&ic->cls) == t->cls || nv_ic_fill(ic, t, name, 3)) && ic->slot < 0) {
        args[0] = a;
        args[1] = b;
        args[2] = c;
        return ic->fn(t, args, 3);
    }
    return nv_invoke3(t, name, a, b, c);
}

static inline long long nv_length_int(nv t, const char *name) {
    if (NV_LIKELY(nv_is_ptr(t))) {
        if (t->type == NV_ARR) {
            return t->a->len;
        }
        if (t->type == NV_STR) {
            return t->slen;
        }
        if (t->type == NV_MAP) {
            return t->m->len;
        }
    }
    return nv_as_int(nv_invoke0(t, name));
}

static inline nv nv_length_of(nv t, const char *name) {
    if (NV_LIKELY(nv_is_ptr(t))) {
        if (t->type == NV_ARR) {
            return nv_int(t->a->len);
        }
        if (t->type == NV_STR) {
            return nv_int(t->slen);
        }
        if (t->type == NV_MAP) {
            return nv_int(t->m->len);
        }
    }
    return nv_invoke0(t, name);
}

static inline nv nv_has_key(nv t, const char *name, nv key) {
    if (NV_LIKELY(nv_is_ptr(t) && t->type == NV_MAP)) {
        return nv_bool(nv_map_has_val(t->m, key));
    }
    return nv_invoke1(t, name, key);
}

static inline nv nv_append(nv t, const char *name, nv v) {
    if (NV_LIKELY(nv_is_ptr(t) && t->type == NV_ARR)) {
        nv_arr_push(t->a, v);
        return nv_nil;
    }
    return nv_invoke1(t, name, v);
}

static nv nv_invoke(nv t, const char *name, int n, ...) {
    nv args[64];
    va_list ap;
    int i;
    if (n > 64) {
        nv_error("too many arguments (max 64)");
    }
    va_start(ap, n);
    for (i = 0; i < n; i++) {
        args[i] = va_arg(ap, nv);
    }
    va_end(ap);
    return nv_invoke_args(t, name, args, i);
}

/* ------------------------------------------------------------------ */
/* Iteration                                                           */
/* ------------------------------------------------------------------ */

static inline NvArr *nv_arr_with_capacity(int cap) { return nv_arr_new_cap(cap); }

static NvArr *nv_iter(nv v);

static inline NvArr *nv_iter_live(nv v) {
    if (NV_LIKELY(nv_is_ptr(v) && v->type == NV_ARR)) {
        return v->a;
    }
    return nv_iter(v);
}

static NvArr *nv_iter(nv v) {
    NvArr *out;
    int i, tt = nv_type_of(v);
    if (tt == NV_ARR) {
        int len = v->a->len;
        out = nv_arr_with_capacity(len);
        if (len > 0) {
            memcpy(out->items, v->a->items, sizeof(nv) * (size_t)len);
            out->len = len;
        }
        return out;
    }
    if (tt == NV_MAP) {
        int len;
        nv_map_order(v->m);
        len = v->m->len;
        out = nv_arr_with_capacity(len);
        for (i = 0; i < len; i++) {
            out->items[i] = nv_map_key_view(nv_map_nth(v->m, i)->key);
        }
        out->len = len;
        return out;
    }
    if (tt == NV_STR) {
        int len = v->slen;
        out = nv_arr_with_capacity(len);
        for (i = 0; i < len; i++) {
            out->items[i] = nv_strn(v->s + i, 1);
        }
        out->len = len;
        return out;
    }
    nv_error("cannot iterate over a value of type %s", nv_type_name(v));
    return nv_arr_new();
}

typedef struct NvIterPairs {
    NvArr *keys;
    NvArr *vals;
} NvIterPairs;

static NvIterPairs nv_iter_pairs(nv v) {
    NvIterPairs out = {0, 0};
    int i, tt = nv_type_of(v);
    if (tt == NV_ARR) {
        int len = v->a->len;
        NvArr *vals = nv_arr_with_capacity(len);
        if (len > 0) {
            memcpy(vals->items, v->a->items, sizeof(nv) * (size_t)len);
            vals->len = len;
        }
        out.vals = vals;
        return out;
    }
    if (tt == NV_MAP) {
        int len;
        nv_map_order(v->m);
        len = v->m->len;
        NvArr *keys = nv_arr_with_capacity(len);
        NvArr *vals = nv_arr_with_capacity(len);
        for (i = 0; i < len; i++) {
            NvEntry *e = nv_map_nth(v->m, i);
            keys->items[i] = nv_map_key_view(e->key);
            vals->items[i] = e->val;
        }
        keys->len = len;
        vals->len = len;
        out.keys = keys;
        out.vals = vals;
        return out;
    }
    if (tt == NV_STR) {
        out.vals = nv_iter(v);
        return out;
    }
    nv_error("cannot iterate over a value of type %s", nv_type_name(v));
    out.vals = nv_arr_new();
    return out;
}

static NV_NOINLINE NV_COLD NV_NORETURN void nv_throw(nv val) {
    if (nv_trap) {
        const char *msg = nv_type_of(val) == NV_STR ? val->s : nv_display(val);
        snprintf(nv_trap_message, sizeof(nv_trap_message), "%s", msg);
        nv_trap_value_set(val);
        nv_trap_has_value = 1;
        longjmp(*nv_trap, 1);
    }
    nv_error("%s", nv_display(val));
}

static nv nv_catch_value(void) {
    if (nv_trap_has_value) {
        nv v = nv_trap_value_get();
        nv_trap_value_set(0);
        nv_trap_has_value = 0;
        return v;
    }
    return nv_str(nv_trap_message);
}

static NV_NOINLINE NV_COLD NV_NORETURN void nv_rethrow(void) {
    if (nv_trap) {
        longjmp(*nv_trap, 1);
    }
    nv_error("%s", nv_trap_message);
}

static nv nv_try_run(nv task) {
    jmp_buf here;
    jmp_buf *outer = nv_trap;
    nv volatile result = nv_nil;
    int visiting = nv_visit_depth;
    int syncDepth = nv_sync_depth_get();
    int traceDepth = nv_trace_depth_get();
    nv_trap_failed = 0;
    nv_trap = &here;
    if (nv_setjmp(here) == 0) {
        result = nv_invoke0(task, "run");
        nv_trap_failed = 0;
    } else {
        nv_trap_failed = 1;
        nv_visit_depth = visiting;
        nv_sync_unwind_to(syncDepth);
        nv_trace_unwind_to(traceDepth);
        result = nv_nil;
    }
    nv_trap = outer;
    return result;
}

static nv nv_try_failed(void) { return nv_bool(nv_trap_failed); }
static nv nv_try_error(void) { return nv_str(nv_trap_failed ? nv_trap_message : ""); }

static nv nv_try_raise(nv message) {
    nv_error("%s", nv_display(message));
    return nv_nil;
}

#endif /* NV_INVOKE_H */
