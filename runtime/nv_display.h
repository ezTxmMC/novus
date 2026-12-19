/* nv_display.h - type names, display, numeric coercion and truthiness. Part of the Novus runtime; included by novus_rt.h. */
#ifndef NV_DISPLAY_H
#define NV_DISPLAY_H

/* ------------------------------------------------------------------ */
/* Type names, display                                                 */
/* ------------------------------------------------------------------ */

static const char *nv_type_name(nv v) {
    switch (nv_type_of(v)) {
    case NV_INT:
        return "integer";
    case NV_FLOAT:
        return "float";
    case NV_BOOL:
        return "bool";
    case NV_STR:
        return "string";
    case NV_ARR:
        return "array";
    case NV_MAP:
        return "map";
    case NV_OBJ:
        return v->cls->name;
    default:
        return "unknown";
    }
}

/* Digits back to front into a stack buffer, then one heap copy. sprintf()
 * showed up in every profile of code that puts numbers into strings. */
static const char *nv_fmt_int(long long i) {
    char buf[24];
    size_t len;
    char *p = nv_fmt_int_buf(i, buf, &len);
    char *out = (char *)nv_alloc_atomic(len + 1);
    memcpy(out, p, len + 1);
    return out;
}

static const char *nv_fmt_float(double f) {
    char buf[512];
    int n = snprintf(buf, sizeof(buf), "%f", f);
    if (n < 0) {
        return nv_strndup("", 0);
    }
    if ((size_t)n >= sizeof(buf)) {
        char *out = (char *)nv_alloc_atomic((size_t)n + 1);
        snprintf(out, (size_t)n + 1, "%f", f);
        return out;
    }
    return nv_strndup(buf, (size_t)n);
}

/* Containers currently being printed/serialized, to cut reference cycles.
 * The first levels live in a fixed array; deeper nesting spills into a
 * table that grows, so no depth is ever left untracked. */
#define NV_VISIT_INLINE 256
static NV_TLS const void *nv_visit_inline[NV_VISIT_INLINE];
static NV_TLS const void **nv_visit_extra = 0;
static NV_TLS int nv_visit_extra_cap = 0;
static NV_TLS int nv_visit_depth = 0;

static const void **nv_visit_slot(int depth) {
    if (depth < NV_VISIT_INLINE) {
        return &nv_visit_inline[depth];
    }
    return &nv_visit_extra[depth - NV_VISIT_INLINE];
}

static void nv_visit_tls_cleanup(void) {
    free((void *)nv_visit_extra);
    nv_visit_extra = 0;
    nv_visit_extra_cap = 0;
    nv_visit_depth = 0;
}

static void nv_visit_reserve(int depth) {
    int needed = depth - NV_VISIT_INLINE + 1;
    int cap = nv_visit_extra_cap ? nv_visit_extra_cap : NV_VISIT_INLINE;
    const void **grown;
    static int nv_visit_cleanup_reg = 0;
    if (needed <= nv_visit_extra_cap) {
        return;
    }
    while (cap < needed) {
        cap *= 2;
    }
    grown = (const void **)realloc((void *)nv_visit_extra, sizeof(void *) * (size_t)cap);
    if (!grown) {
        nv_error("out of memory");
    }
    nv_visit_extra = grown;
    nv_visit_extra_cap = cap;
    if (!NV_ATOMIC_LOAD(&nv_visit_cleanup_reg)) {
        nv_gc_register_tls_cleanup(nv_visit_tls_cleanup);
        NV_ATOMIC_STORE(&nv_visit_cleanup_reg, 1);
    }
}

static int nv_visit_enter(const void *container) {
    int i;
    for (i = 0; i < nv_visit_depth; i++) {
        if (*nv_visit_slot(i) == container) {
            return 0;
        }
    }
    nv_visit_reserve(nv_visit_depth);
    *nv_visit_slot(nv_visit_depth) = container;
    nv_visit_depth++;
    return 1;
}

static void nv_visit_leave(void) { nv_visit_depth--; }

static const void *nv_container_id(nv v) {
    if (nv_type_of(v) == NV_ARR) {
        return v->a;
    }
    if (nv_type_of(v) == NV_MAP) {
        return v->m;
    }
    if (nv_type_of(v) == NV_OBJ) {
        return v;
    }
    return 0;
}

static void nv_display_into(NvSb *sb, nv v) {
    int i;
    const void *id = nv_container_id(v);
    if (id && !nv_visit_enter(id)) {
        nv_sb_add(sb, "...");
        return;
    }
    switch (nv_type_of(v)) {
    case NV_INT: {
        char ibuf[24];
        size_t ilen;
        char *ip = nv_fmt_int_buf(nv_ival(v), ibuf, &ilen);
        nv_sb_addn(sb, ip, (int)ilen);
        break;
    }
    case NV_FLOAT: {
        char fbuf[512];
        int flen = snprintf(fbuf, sizeof(fbuf), "%f", nv_fval(v));
        if (flen > 0) {
            if ((size_t)flen < sizeof(fbuf)) {
                nv_sb_addn(sb, fbuf, flen);
            } else {
                const char *s = nv_fmt_float(nv_fval(v));
                nv_sb_addn(sb, s, flen);
            }
        }
        break;
    }
    case NV_BOOL:
        nv_sb_add(sb, nv_ival(v) ? "true" : "false");
        break;
    case NV_STR:
        nv_sb_addn(sb, v->s, v->slen);
        break;
    case NV_ARR:
        nv_sb_addc(sb, '[');
        for (i = 0; i < v->a->len; i++) {
            if (i > 0) {
                nv_sb_add(sb, ", ");
            }
            nv_display_into(sb, v->a->items[i]);
        }
        nv_sb_addc(sb, ']');
        break;
    case NV_MAP:
        nv_map_order(v->m);
        nv_sb_addc(sb, '{');
        for (i = 0; i < v->m->len; i++) {
            if (i > 0) {
                nv_sb_add(sb, ", ");
            }
            nv_sb_add(sb, nv_map_nth(v->m, i)->key);
            nv_sb_add(sb, ": ");
            nv_display_into(sb, nv_map_nth(v->m, i)->val);
        }
        nv_sb_addc(sb, '}');
        break;
    case NV_OBJ: {
        const char *constName = nv_obj_name(v);
        if (constName) {
            nv_sb_add(sb, constName);
            break;
        }
        nv_sb_add(sb, v->cls->name);
        nv_sb_addc(sb, '{');
        {
            int count = nv_class_field_count(v->cls);
            int *order = nv_field_order(v->cls, count);
            for (i = 0; i < count; i++) {
                if (i > 0) {
                    nv_sb_add(sb, ", ");
                }
                nv_sb_add(sb, nv_field_name_at(v->cls, order[i], 0));
                nv_sb_add(sb, ": ");
                nv_display_into(sb, nv_obj_fields(v)[order[i]]);
            }
        }
        nv_sb_addc(sb, '}');
        break;
    }
    default:
        break;
    }
    if (id) {
        nv_visit_leave();
    }
}

static const char *nv_display(nv v) {
    NvSb sb;
    if (nv_type_of(v) == NV_STR) {
        return nv_cstr(v);
    }
    if (nv_type_of(v) == NV_BOOL) {
        return nv_ival(v) ? "true" : "false";
    }
    if (nv_type_of(v) == NV_INT) {
        return nv_fmt_int(nv_ival(v));
    }
    if (nv_type_of(v) == NV_FLOAT) {
        return nv_fmt_float(nv_fval(v));
    }
    nv_sb_init(&sb);
    nv_display_into(&sb, v);
    return nv_sb_finish(&sb);
}

/* The "data" of a value: what the interpreter compared strings against. */
static const char *nv_data(nv v) {
    switch (nv_type_of(v)) {
    case NV_INT:
    case NV_FLOAT:
    case NV_BOOL:
    case NV_STR:
        return nv_display(v);
    case NV_OBJ: {
        const char *constName = nv_obj_name(v);
        return constName ? constName : "";
    }
    default:
        return "";
    }
}

/* The bytes of a value with their length, for code that has to work on the
 * whole string and not on a C string: a string is used where it lies - no
 * terminator needed, so a view is never copied and NUL bytes count. Anything
 * else is its display text (nv_arg_text) or its data (nv_data_text). */
static const char *nv_arg_text(nv v, size_t *len) {
    const char *text;
    if (nv_type_of(v) == NV_STR) {
        *len = (size_t)v->slen;
        return v->s;
    }
    text = nv_display(v);
    *len = strlen(text);
    return text;
}

static const char *nv_data_text(nv v, size_t *len) {
    const char *text;
    if (nv_type_of(v) == NV_STR) {
        *len = (size_t)v->slen;
        return v->s;
    }
    text = nv_data(v);
    *len = strlen(text);
    return text;
}

static nv nv_to_str(nv v) { return nv_type_of(v) == NV_STR ? v : nv_str(nv_display(v)); }

/* ------------------------------------------------------------------ */
/* Numbers, coercion, truthiness                                       */
/* ------------------------------------------------------------------ */

static int nv_is_num(nv v) { return nv_type_of(v) == NV_INT || nv_type_of(v) == NV_FLOAT; }

static double nv_as_double(nv v) {
    if (nv_type_of(v) == NV_FLOAT) {
        return nv_fval(v);
    }
    if (nv_type_of(v) == NV_INT || nv_type_of(v) == NV_BOOL) {
        return (double)nv_ival(v);
    }
    if (nv_type_of(v) == NV_STR) {
        return atof(nv_cstr(v));
    }
    return 0.0;
}

static long long nv_as_int(nv v) {
    if (nv_type_of(v) == NV_INT || nv_type_of(v) == NV_BOOL) {
        return nv_ival(v);
    }
    if (nv_type_of(v) == NV_FLOAT) {
        return nv_d2i(nv_fval(v));
    }
    if (nv_type_of(v) == NV_STR) {
        return atoll(nv_cstr(v));
    }
    return 0;
}

static int nv_truthy(nv v) { return v == &nv_true_val; }

static const char *nv_normalize_type(const char *t) {
    if (strcmp(t, "str") == 0) {
        return "string";
    }
    if (strcmp(t, "int") == 0) {
        return "integer";
    }
    if (strcmp(t, "boolean") == 0) {
        return "bool";
    }
    if (strncmp(t, "array", 5) == 0) {
        return "array";
    }
    if (strncmp(t, "map", 3) == 0) {
        return "map";
    }
    return t;
}

static int nv_type_is(nv v, const char *t) {
    t = nv_normalize_type(t);
    return strcmp(nv_type_name(v), t) == 0;
}

/* Implicit conversions applied to parameters, fields and return values. */
static nv nv_coerce(nv v, const char *t) {
    t = nv_normalize_type(t);
    if (strcmp(t, "integer") == 0) {
        if (nv_type_of(v) == NV_FLOAT) {
            return nv_int(nv_d2i(nv_fval(v)));
        }
        return v;
    }
    if (strcmp(t, "float") == 0) {
        if (nv_type_of(v) == NV_INT) {
            return nv_float((double)nv_ival(v));
        }
        return v;
    }
    if (strcmp(t, "string") == 0) {
        if (nv_type_of(v) != NV_STR && nv_type_of(v) != NV_NULL) {
            return nv_str(nv_data(v));
        }
        return v;
    }
    return v;
}

static inline nv nv_coerce_int(nv v) { return nv_type_of(v) == NV_FLOAT ? nv_int(nv_d2i(nv_fval(v))) : v; }

static inline nv nv_coerce_float(nv v) { return nv_is_tagged(v) || nv_type_of(v) == NV_INT ? nv_float((double)nv_ival(v)) : v; }

static inline nv nv_coerce_string(nv v) {
    int t = nv_type_of(v);
    return t == NV_STR || t == NV_NULL ? v : nv_str(nv_data(v));
}

static nv nv_default(const char *t) {
    t = nv_normalize_type(t);
    if (strcmp(t, "integer") == 0) {
        return nv_int(0);
    }
    if (strcmp(t, "float") == 0) {
        return nv_float(0.0);
    }
    if (strcmp(t, "string") == 0) {
        return &nv_empty_str_val;
    }
    if (strcmp(t, "bool") == 0) {
        return nv_bool(0);
    }
    return nv_nil;
}


/* Novus strings carry an explicit length (slen) and charAt/substring work on
 * bytes, so a string is also the natural byte buffer: it survives NUL bytes
 * and every value in 0..255. Only the NUL terminated views (nv_cstr,
 * nv_display) would truncate, so binary helpers go through nv_bin(). */
static const char *nv_bin(nv v, int *len) {
    if (nv_type_of(v) == NV_STR) {
        *len = v->slen;
        return v->s;
    }
    {
        const char *s = nv_display(v);
        *len = (int)strlen(s);
        return s;
    }
}

#endif /* NV_DISPLAY_H */
