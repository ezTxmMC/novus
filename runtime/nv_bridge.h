/* nv_bridge.h - native bidirectional bridge runtime (dynamic invocation & thread-safe UI queue).
 * Part of the Novus runtime; included by novus_rt.h. */
#ifndef NV_BRIDGE_H
#define NV_BRIDGE_H

/* ------------------------------------------------------------------ */
/* Safe dynamic method invocation on Novus objects                     */
/* ------------------------------------------------------------------ */

/* Invokes method `name` (or field getter/setter) on `target` with `argsArr`,
 * catching any Novus runtime error via nv_trap and returning a map:
 *   { "ok": true, "result": value }   or   { "ok": false, "error": message }
 * Never poisons pointer-keyed nv_mcache with GC-allocated method name strings. */
static nv nv_bridge_invoke(nv target, nv nameVal, nv argsArr) {
    nv out = nv_map();
    const char *mname = nv_display(nameVal);
    int nargs = 0;
    nv *argp = 0;
    jmp_buf here;
    jmp_buf *outer = nv_trap;
    nv volatile res = nv_nil;
    int visiting = nv_visit_depth;
    int syncDepth = nv_sync_depth_get();
    int traceDepth = nv_trace_depth_get();
    int ok = 0;

    if (nv_type_of(argsArr) == NV_ARR) {
        nargs = argsArr->a->len;
        argp = argsArr->a->items;
    }

    if (!nv_is_ptr(target) || target->type != NV_OBJ) {
        nv_map_set_static(out->m, "ok", nv_bool(0));
        nv_map_set_static(out->m, "error", nv_str("bridge target is not an object"));
        return out;
    }

    nv_trap_failed = 0;
    nv_trap = &here;
    if (nv_setjmp(here) == 0) {
        NvClass *cls = target->cls;
        NvMethod *m = nv_class_find_method(cls, mname, nargs);
        if (m) {
            res = m->fn(target, argp, nargs);
            ok = 1;
        } else {
            int slot = nv_field_index(cls, mname);
            if (slot >= 0 && nargs == 0) {
                res = nv_obj_fields(target)[slot];
                ok = 1;
            } else if (slot >= 0 && nargs == 1) {
                const char *ftype = 0;
                nv_field_name_at(cls, slot, &ftype);
                nv_obj_fields(target)[slot] = ftype ? nv_coerce(argp[0], ftype) : argp[0];
                res = nv_nil;
                ok = 1;
            } else {
                /* Fallback: generic handle(name, args) method on service objects. */
                NvMethod *hm = nv_class_find_method(cls, "handle", 2);
                if (hm) {
                    nv hargs[2];
                    hargs[0] = nameVal;
                    hargs[1] = (nv_type_of(argsArr) == NV_ARR) ? argsArr : nv_arr();
                    res = hm->fn(target, hargs, 2);
                    ok = 1;
                } else {
                    nv_error("bridge: '%s' has no method '%s/%d'", cls->name, mname, nargs);
                }
            }
        }
        nv_trap_failed = 0;
    } else {
        nv_trap_failed = 1;
        nv_visit_depth = visiting;
        nv_sync_unwind_to(syncDepth);
        nv_trace_unwind_to(traceDepth);
        ok = 0;
    }
    nv_trap = outer;

    nv_map_set_static(out->m, "ok", nv_bool(ok));
    if (ok) {
        nv_map_set_static(out->m, "result", res);
    } else {
        nv_map_set_static(out->m, "error", nv_str(nv_trap_failed ? nv_trap_message : "bridge call failed"));
    }
    return out;
}

static nv nv_bridge_has_method(nv target, nv nameVal, nv arityVal) {
    const char *mname = nv_display(nameVal);
    int arity = (int)nv_as_int(arityVal);
    if (!nv_is_ptr(target) || target->type != NV_OBJ) {
        return nv_bool(0);
    }
    if (nv_class_find_method(target->cls, mname, arity) != 0) {
        return nv_bool(1);
    }
    if ((arity == 0 || arity == 1) && nv_field_index(target->cls, mname) >= 0) {
        return nv_bool(1);
    }
    return nv_bool(0);
}

static nv nv_bridge_methods(nv target) {
    nv list = nv_arr();
    NvClass *c;
    int guard = 0;
    if (!nv_is_ptr(target) || target->type != NV_OBJ) {
        return list;
    }
    c = target->cls;
    while (c && guard++ < 64) {
        int i;
        for (i = 0; i < c->nmethods; i++) {
            nv_arr_push(list->a, nv_str(c->methods[i].name));
        }
        c = nv_class_base(c);
    }
    return list;
}

/* ------------------------------------------------------------------ */
/* Thread-safe cross-thread message queue (.nv threads -> UI loop)     */
/* ------------------------------------------------------------------ */

typedef struct NvBridgeMsg {
    char *data;
    int len;
    struct NvBridgeMsg *next;
} NvBridgeMsg;

static NvBridgeMsg *nv_bridge_q_head = 0;
static NvBridgeMsg *nv_bridge_q_tail = 0;
NV_STATIC_MUTEX(nv_bridge_q_lock);

typedef void (*NvBridgeWakeFn)(void);
static volatile NvBridgeWakeFn nv_bridge_wake_cb = 0;

static void nv_bridge_set_wake(NvBridgeWakeFn fn) {
    nv_bridge_wake_cb = fn;
}

static void nv_bridge_enqueue_cstr(const char *s, int len) {
    NvBridgeMsg *node = (NvBridgeMsg *)malloc(sizeof(NvBridgeMsg));
    NvBridgeWakeFn wake;
    if (!node) {
        return;
    }
    node->data = (char *)malloc((size_t)len + 1);
    if (!node->data) {
        free(node);
        return;
    }
    if (len > 0) {
        memcpy(node->data, s, (size_t)len);
    }
    node->data[len] = 0;
    node->len = len;
    node->next = 0;

    NV_STATIC_LOCK(nv_bridge_q_lock);
    if (nv_bridge_q_tail) {
        nv_bridge_q_tail->next = node;
    } else {
        nv_bridge_q_head = node;
    }
    nv_bridge_q_tail = node;
    NV_STATIC_UNLOCK(nv_bridge_q_lock);

    wake = nv_bridge_wake_cb;
    if (wake) {
        wake();
    }
}

static nv nv_bridge_enqueue(nv msgVal) {
    int len = 0;
    const char *s = nv_bin(msgVal, &len);
    nv_bridge_enqueue_cstr(s, len);
    return nv_bool(1);
}

static nv nv_bridge_has_pending(void) {
    int any;
    NV_STATIC_LOCK(nv_bridge_q_lock);
    any = (nv_bridge_q_head != 0);
    NV_STATIC_UNLOCK(nv_bridge_q_lock);
    return nv_bool(any);
}

static nv nv_bridge_drain(void) {
    NvBridgeMsg *head;
    nv out = nv_arr();
    NV_STATIC_LOCK(nv_bridge_q_lock);
    head = nv_bridge_q_head;
    nv_bridge_q_head = 0;
    nv_bridge_q_tail = 0;
    NV_STATIC_UNLOCK(nv_bridge_q_lock);

    while (head) {
        NvBridgeMsg *next = head->next;
        nv_arr_push(out->a, nv_strn(head->data, head->len));
        free(head->data);
        free(head);
        head = next;
    }
    return out;
}

#endif /* NV_BRIDGE_H */
