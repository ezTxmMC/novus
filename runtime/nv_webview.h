/* nv_webview.h - cross-platform native WebView window & IPC runtime.
 * Supports Linux (GTK3 + WebKit2GTK via dlopen), Windows (Win32 + WebView2 COM),
 * macOS (Cocoa + WKWebView via ObjC runtime), iOS (UIKit + WKWebView), and
 * Android (JNI WebView bridge) on x86_64 and arm64 with zero compile-time SDK deps.
 * Part of the Novus runtime; included by novus_rt.h. */
#ifndef NV_WEBVIEW_H
#define NV_WEBVIEW_H

#ifndef _WIN32
#include <dlfcn.h>
#include <locale.h>
#endif

static char nv_wv_err[256] = "";
static int nv_wv_open = 0;
static nv nv_wv_handler = 0;
static int nv_wv_handler_rooted = 0;

static void nv_wv_set_err(const char *msg) {
    snprintf(nv_wv_err, sizeof(nv_wv_err), "%s", msg ? msg : "");
}

static void nv_wv_set_handler(nv h) {
    if (!nv_wv_handler_rooted) {
        nv_gc_add_root(&nv_wv_handler, sizeof(nv_wv_handler));
        nv_wv_handler_rooted = 1;
    }
    nv_wv_handler = h;
}

/* Safely delivers an incoming JSON message from the WebView to handler.onMessage(msg). */
static void nv_wv_deliver_message(const char *msg) {
    jmp_buf here;
    jmp_buf *outer;
    int visiting;
    int syncDepth;
    int traceDepth;
    if (!nv_wv_handler || !msg) {
        return;
    }
    outer = nv_trap;
    visiting = nv_visit_depth;
    syncDepth = nv_sync_depth_get();
    traceDepth = nv_trace_depth_get();
    nv_trap_failed = 0;
    nv_trap = &here;
    if (nv_setjmp(here) == 0) {
        nv_invoke1(nv_wv_handler, "onMessage", nv_str(msg));
        nv_trap_failed = 0;
    } else {
        nv_trap_failed = 1;
        nv_visit_depth = visiting;
        nv_sync_unwind_to(syncDepth);
        nv_trace_unwind_to(traceDepth);
        fprintf(stderr, "novus webview: handler error: %s\n", nv_trap_message);
    }
    nv_trap = outer;
}

/* Safely calls handler.onTick() on the UI thread (ticks + background bridge wakes). */
static void nv_wv_deliver_tick(void) {
    jmp_buf here;
    jmp_buf *outer;
    int visiting;
    int syncDepth;
    int traceDepth;
    if (!nv_wv_handler) {
        return;
    }
    outer = nv_trap;
    visiting = nv_visit_depth;
    syncDepth = nv_sync_depth_get();
    traceDepth = nv_trace_depth_get();
    nv_trap_failed = 0;
    nv_trap = &here;
    if (nv_setjmp(here) == 0) {
        nv_invoke0(nv_wv_handler, "onTick");
        nv_trap_failed = 0;
    } else {
        nv_trap_failed = 1;
        nv_visit_depth = visiting;
        nv_sync_unwind_to(syncDepth);
        nv_trace_unwind_to(traceDepth);
        fprintf(stderr, "novus webview: tick error: %s\n", nv_trap_message);
    }
    nv_trap = outer;
}

/* ================================================================== */
/* LINUX: GTK3 + WebKit2GTK (dynamic via dlopen, x86_64 & arm64)       */
/* ================================================================== */
#if defined(__linux__) && !defined(__ANDROID__)

typedef int (*nv_gtk_init_check_fn)(int *, char ***);
typedef void *(*nv_gtk_window_new_fn)(int);
typedef void (*nv_gtk_window_set_title_fn)(void *, const char *);
typedef void (*nv_gtk_window_set_default_size_fn)(void *, int, int);
typedef void (*nv_gtk_window_set_resizable_fn)(void *, int);
typedef void (*nv_gtk_window_fullscreen_fn)(void *);
typedef void (*nv_gtk_window_unfullscreen_fn)(void *);
typedef void (*nv_gtk_window_maximize_fn)(void *);
typedef void (*nv_gtk_window_iconify_fn)(void *);
typedef int (*nv_gtk_window_set_icon_from_file_fn)(void *, const char *, void **);
typedef void (*nv_gtk_window_set_icon_fn)(void *, void *);
typedef void *(*nv_gdk_pixbuf_loader_new_fn)(void);
typedef int (*nv_gdk_pixbuf_loader_write_fn)(void *, const unsigned char *, size_t, void **);
typedef int (*nv_gdk_pixbuf_loader_close_fn)(void *, void **);
typedef void *(*nv_gdk_pixbuf_loader_get_pixbuf_fn)(void *);
typedef void (*nv_g_object_unref_fn)(void *);
typedef void (*nv_g_error_free_fn)(void *);
typedef void (*nv_gtk_container_add_fn)(void *, void *);
typedef void (*nv_gtk_widget_show_all_fn)(void *);
typedef void (*nv_gtk_widget_destroy_fn)(void *);
typedef void (*nv_gtk_main_fn)(void);
typedef void (*nv_gtk_main_quit_fn)(void);
typedef unsigned long (*nv_g_signal_connect_data_fn)(void *, const char *, void (*)(void), void *, void *, int);
typedef unsigned int (*nv_g_idle_add_fn)(int (*)(void *), void *);
typedef unsigned int (*nv_g_timeout_add_fn)(unsigned int, int (*)(void *), void *);
typedef void (*nv_g_free_fn)(void *);
typedef void *(*nv_wk_ucm_new_fn)(void);
typedef int (*nv_wk_ucm_reg_fn)(void *, const char *);
typedef void *(*nv_wk_view_new_ucm_fn)(void *);
typedef void (*nv_wk_load_html_fn)(void *, const char *, const char *);
typedef void (*nv_wk_load_uri_fn)(void *, const char *);
typedef void (*nv_wk_eval_js_fn)(void *, const char *, long, const char *, const char *, void *, void *, void *);
typedef void (*nv_wk_run_js_fn)(void *, const char *, void *, void *, void *);
typedef void *(*nv_wk_get_settings_fn)(void *);
typedef void (*nv_wk_set_devtools_fn)(void *, int);
typedef void *(*nv_wk_js_res_val_fn)(void *);
typedef char *(*nv_jsc_val_to_str_fn)(void *);

static struct {
    int loaded;
    int ok;
    void *gtk_lib;
    void *wk_lib;
    void *pixbuf_lib;
    nv_gtk_init_check_fn gtk_init_check;
    nv_gtk_window_new_fn gtk_window_new;
    nv_gtk_window_set_title_fn gtk_window_set_title;
    nv_gtk_window_set_default_size_fn gtk_window_set_default_size;
    nv_gtk_window_set_resizable_fn gtk_window_set_resizable;
    nv_gtk_window_fullscreen_fn gtk_window_fullscreen;
    nv_gtk_window_unfullscreen_fn gtk_window_unfullscreen;
    nv_gtk_window_maximize_fn gtk_window_maximize;
    nv_gtk_window_iconify_fn gtk_window_iconify;
    nv_gtk_window_set_icon_from_file_fn gtk_window_set_icon_from_file;
    nv_gtk_window_set_icon_fn gtk_window_set_icon;
    nv_gdk_pixbuf_loader_new_fn pixbuf_loader_new;
    nv_gdk_pixbuf_loader_write_fn pixbuf_loader_write;
    nv_gdk_pixbuf_loader_close_fn pixbuf_loader_close;
    nv_gdk_pixbuf_loader_get_pixbuf_fn pixbuf_loader_get_pixbuf;
    nv_g_object_unref_fn g_object_unref;
    nv_g_error_free_fn g_error_free;
    nv_gtk_container_add_fn gtk_container_add;
    nv_gtk_widget_show_all_fn gtk_widget_show_all;
    nv_gtk_widget_destroy_fn gtk_widget_destroy;
    nv_gtk_main_fn gtk_main;
    nv_gtk_main_quit_fn gtk_main_quit;
    nv_g_signal_connect_data_fn g_signal_connect_data;
    nv_g_idle_add_fn g_idle_add;
    nv_g_timeout_add_fn g_timeout_add;
    nv_g_free_fn g_free;
    nv_wk_ucm_new_fn wk_ucm_new;
    nv_wk_ucm_reg_fn wk_ucm_reg;
    nv_wk_view_new_ucm_fn wk_view_new_ucm;
    nv_wk_load_html_fn wk_load_html;
    nv_wk_load_uri_fn wk_load_uri;
    nv_wk_eval_js_fn wk_eval_js;
    nv_wk_run_js_fn wk_run_js;
    nv_wk_get_settings_fn wk_get_settings;
    nv_wk_set_devtools_fn wk_set_devtools;
    nv_wk_js_res_val_fn wk_js_res_val;
    nv_jsc_val_to_str_fn jsc_val_to_str;
    void *window;
    void *webview;
    void *ucm;
} nv_gtk;

static int nv_gtk_load(void) {
    if (nv_gtk.loaded) {
        return nv_gtk.ok;
    }
    nv_gtk.loaded = 1;
    nv_gtk.ok = 0;
    nv_gtk.gtk_lib = dlopen("libgtk-3.so.0", RTLD_LAZY | RTLD_GLOBAL);
    if (!nv_gtk.gtk_lib) {
        nv_wv_set_err("libgtk-3.so.0 not found (install gtk3 and webkit2gtk)");
        return 0;
    }
    nv_gtk.wk_lib = dlopen("libwebkit2gtk-4.1.so.0", RTLD_LAZY | RTLD_GLOBAL);
    if (!nv_gtk.wk_lib) {
        nv_gtk.wk_lib = dlopen("libwebkit2gtk-4.0.so.37", RTLD_LAZY | RTLD_GLOBAL);
    }
    if (!nv_gtk.wk_lib) {
        nv_wv_set_err("libwebkit2gtk-4.1.so.0 / 4.0 not found");
        return 0;
    }
#define NV_GSYM(lib, field, sym) do { void *_nv_sym = dlsym((lib), (sym)); memcpy(&nv_gtk.field, &_nv_sym, sizeof(_nv_sym)); } while (0)
    NV_GSYM(nv_gtk.gtk_lib, gtk_init_check, "gtk_init_check");
    NV_GSYM(nv_gtk.gtk_lib, gtk_window_new, "gtk_window_new");
    NV_GSYM(nv_gtk.gtk_lib, gtk_window_set_title, "gtk_window_set_title");
    NV_GSYM(nv_gtk.gtk_lib, gtk_window_set_default_size, "gtk_window_set_default_size");
    NV_GSYM(nv_gtk.gtk_lib, gtk_window_set_resizable, "gtk_window_set_resizable");
    NV_GSYM(nv_gtk.gtk_lib, gtk_window_fullscreen, "gtk_window_fullscreen");
    NV_GSYM(nv_gtk.gtk_lib, gtk_window_unfullscreen, "gtk_window_unfullscreen");
    NV_GSYM(nv_gtk.gtk_lib, gtk_window_maximize, "gtk_window_maximize");
    NV_GSYM(nv_gtk.gtk_lib, gtk_window_iconify, "gtk_window_iconify");
    NV_GSYM(nv_gtk.gtk_lib, gtk_window_set_icon_from_file, "gtk_window_set_icon_from_file");
    NV_GSYM(nv_gtk.gtk_lib, gtk_window_set_icon, "gtk_window_set_icon");
    NV_GSYM(nv_gtk.gtk_lib, g_object_unref, "g_object_unref");
    NV_GSYM(nv_gtk.gtk_lib, g_error_free, "g_error_free");
    nv_gtk.pixbuf_lib = dlopen("libgdk_pixbuf-2.0.so.0", RTLD_LAZY | RTLD_GLOBAL);
    NV_GSYM(nv_gtk.pixbuf_lib ? nv_gtk.pixbuf_lib : nv_gtk.gtk_lib, pixbuf_loader_new, "gdk_pixbuf_loader_new");
    NV_GSYM(nv_gtk.pixbuf_lib ? nv_gtk.pixbuf_lib : nv_gtk.gtk_lib, pixbuf_loader_write, "gdk_pixbuf_loader_write");
    NV_GSYM(nv_gtk.pixbuf_lib ? nv_gtk.pixbuf_lib : nv_gtk.gtk_lib, pixbuf_loader_close, "gdk_pixbuf_loader_close");
    NV_GSYM(nv_gtk.pixbuf_lib ? nv_gtk.pixbuf_lib : nv_gtk.gtk_lib, pixbuf_loader_get_pixbuf, "gdk_pixbuf_loader_get_pixbuf");
    NV_GSYM(nv_gtk.gtk_lib, gtk_container_add, "gtk_container_add");
    NV_GSYM(nv_gtk.gtk_lib, gtk_widget_show_all, "gtk_widget_show_all");
    NV_GSYM(nv_gtk.gtk_lib, gtk_widget_destroy, "gtk_widget_destroy");
    NV_GSYM(nv_gtk.gtk_lib, gtk_main, "gtk_main");
    NV_GSYM(nv_gtk.gtk_lib, gtk_main_quit, "gtk_main_quit");
    NV_GSYM(nv_gtk.gtk_lib, g_signal_connect_data, "g_signal_connect_data");
    NV_GSYM(nv_gtk.gtk_lib, g_idle_add, "g_idle_add");
    NV_GSYM(nv_gtk.gtk_lib, g_timeout_add, "g_timeout_add");
    NV_GSYM(nv_gtk.gtk_lib, g_free, "g_free");
    NV_GSYM(nv_gtk.wk_lib, wk_ucm_new, "webkit_user_content_manager_new");
    NV_GSYM(nv_gtk.wk_lib, wk_ucm_reg, "webkit_user_content_manager_register_script_message_handler");
    NV_GSYM(nv_gtk.wk_lib, wk_view_new_ucm, "webkit_web_view_new_with_user_content_manager");
    NV_GSYM(nv_gtk.wk_lib, wk_load_html, "webkit_web_view_load_html");
    NV_GSYM(nv_gtk.wk_lib, wk_load_uri, "webkit_web_view_load_uri");
    NV_GSYM(nv_gtk.wk_lib, wk_eval_js, "webkit_web_view_evaluate_javascript");
    NV_GSYM(nv_gtk.wk_lib, wk_run_js, "webkit_web_view_run_javascript");
    NV_GSYM(nv_gtk.wk_lib, wk_get_settings, "webkit_web_view_get_settings");
    NV_GSYM(nv_gtk.wk_lib, wk_set_devtools, "webkit_settings_set_enable_developer_extras");
    NV_GSYM(nv_gtk.wk_lib, wk_js_res_val, "webkit_javascript_result_get_js_value");
    NV_GSYM(nv_gtk.wk_lib, jsc_val_to_str, "jsc_value_to_string");
#undef NV_GSYM
    if (!nv_gtk.gtk_init_check || !nv_gtk.gtk_window_new || !nv_gtk.wk_ucm_new ||
        !nv_gtk.wk_view_new_ucm || !nv_gtk.wk_load_html || !nv_gtk.g_signal_connect_data) {
        nv_wv_set_err("incomplete GTK3/WebKit2GTK symbols");
        return 0;
    }
    nv_gtk.ok = 1;
    return 1;
}

static void nv_gtk_on_destroy(void *widget, void *data) {
    (void)widget;
    (void)data;
    nv_wv_open = 0;
    nv_bridge_set_wake(0);
    if (nv_gtk.gtk_main_quit) {
        nv_gtk.gtk_main_quit();
    }
}

static void nv_gtk_on_script_msg(void *ucm, void *js_result, void *data) {
    void *js_val;
    char *str;
    (void)ucm;
    (void)data;
    if (!js_result || !nv_gtk.wk_js_res_val || !nv_gtk.jsc_val_to_str) {
        return;
    }
    js_val = nv_gtk.wk_js_res_val(js_result);
    if (!js_val) {
        return;
    }
    str = nv_gtk.jsc_val_to_str(js_val);
    if (str) {
        nv_wv_deliver_message(str);
        if (nv_gtk.g_free) {
            nv_gtk.g_free(str);
        }
    }
}

static int nv_gtk_idle_eval(void *data) {
    char *js = (char *)data;
    if (nv_wv_open && nv_gtk.webview && js) {
        if (nv_gtk.wk_eval_js) {
            nv_gtk.wk_eval_js(nv_gtk.webview, js, -1, 0, 0, 0, 0, 0);
        } else if (nv_gtk.wk_run_js) {
            nv_gtk.wk_run_js(nv_gtk.webview, js, 0, 0, 0);
        }
    }
    free(js);
    return 0; /* G_SOURCE_REMOVE */
}

static int nv_gtk_idle_tick(void *data) {
    (void)data;
    if (nv_wv_open) {
        nv_wv_deliver_tick();
    }
    return 0;
}

static int nv_gtk_timer_tick(void *data) {
    (void)data;
    if (!nv_wv_open) {
        return 0;
    }
    nv_wv_deliver_tick();
    return 1; /* G_SOURCE_CONTINUE */
}

static void nv_gtk_wake(void) {
    if (nv_wv_open && nv_gtk.g_idle_add) {
        nv_gtk.g_idle_add(nv_gtk_idle_tick, 0);
    }
}

static nv nv_webview_available(void) {
    const char *disp = getenv("DISPLAY");
    const char *wdisp = getenv("WAYLAND_DISPLAY");
    if ((!disp || !disp[0]) && (!wdisp || !wdisp[0])) {
        return nv_bool(0);
    }
    return nv_bool(nv_gtk_load());
}

static nv nv_webview_backend(void) {
    return nv_str(nv_gtk_load() ? "webkitgtk" : "none");
}

static nv nv_webview_create(nv titleVal, nv widthVal, nv heightVal, nv resizableVal, nv devtoolsVal) {
    int argc = 0;
    char **argv = 0;
    if (!nv_gtk_load()) {
        return nv_bool(0);
    }
    if (!nv_gtk.gtk_init_check(&argc, &argv)) {
        nv_wv_set_err("gtk_init_check failed (no DISPLAY / WAYLAND_DISPLAY)");
        return nv_bool(0);
    }
    /* GTK initializes LC_ALL from the user's locale; restore C numeric formatting
     * so printf/strtod in JSON and floats always use '.' instead of ','. */
    setlocale(LC_NUMERIC, "C");
    nv_gtk.window = nv_gtk.gtk_window_new(0); /* GTK_WINDOW_TOPLEVEL */
    if (!nv_gtk.window) {
        nv_wv_set_err("failed to create GTK window");
        return nv_bool(0);
    }
    nv_gtk.gtk_window_set_title(nv_gtk.window, nv_display(titleVal));
    nv_gtk.gtk_window_set_default_size(nv_gtk.window, (int)nv_as_int(widthVal), (int)nv_as_int(heightVal));
    if (nv_gtk.gtk_window_set_resizable) {
        nv_gtk.gtk_window_set_resizable(nv_gtk.window, nv_truthy(resizableVal) ? 1 : 0);
    }
    nv_gtk.ucm = nv_gtk.wk_ucm_new();
    nv_gtk.g_signal_connect_data(nv_gtk.ucm, "script-message-received::novus",
                                 (void (*)(void))nv_gtk_on_script_msg, 0, 0, 0);
    nv_gtk.wk_ucm_reg(nv_gtk.ucm, "novus");
    nv_gtk.webview = nv_gtk.wk_view_new_ucm(nv_gtk.ucm);
    if (nv_truthy(devtoolsVal) && nv_gtk.wk_get_settings && nv_gtk.wk_set_devtools) {
        void *settings = nv_gtk.wk_get_settings(nv_gtk.webview);
        if (settings) {
            nv_gtk.wk_set_devtools(settings, 1);
        }
    }
    nv_gtk.gtk_container_add(nv_gtk.window, nv_gtk.webview);
    nv_gtk.g_signal_connect_data(nv_gtk.window, "destroy", (void (*)(void))nv_gtk_on_destroy, 0, 0, 0);
    nv_gtk.gtk_widget_show_all(nv_gtk.window);
    nv_wv_open = 1;
    nv_bridge_set_wake(nv_gtk_wake);
    return nv_bool(1);
}

static nv nv_webview_set_html(nv htmlVal) {
    if (!nv_wv_open || !nv_gtk.webview) return nv_bool(0);
    nv_gtk.wk_load_html(nv_gtk.webview, nv_display(htmlVal), "http://localhost/");
    return nv_bool(1);
}

static nv nv_webview_navigate(nv urlVal) {
    if (!nv_wv_open || !nv_gtk.webview || !nv_gtk.wk_load_uri) return nv_bool(0);
    nv_gtk.wk_load_uri(nv_gtk.webview, nv_display(urlVal));
    return nv_bool(1);
}

static nv nv_webview_eval(nv jsVal) {
    int len = 0;
    const char *src = nv_bin(jsVal, &len);
    char *copy;
    if (!nv_wv_open || !nv_gtk.webview || !nv_gtk.g_idle_add) return nv_bool(0);
    copy = (char *)malloc((size_t)len + 1);
    if (!copy) return nv_bool(0);
    memcpy(copy, src, (size_t)len);
    copy[len] = 0;
    nv_gtk.g_idle_add(nv_gtk_idle_eval, copy);
    return nv_bool(1);
}

static nv nv_webview_set_title(nv titleVal) {
    if (!nv_wv_open || !nv_gtk.window) return nv_bool(0);
    nv_gtk.gtk_window_set_title(nv_gtk.window, nv_display(titleVal));
    return nv_bool(1);
}

static nv nv_webview_set_icon(nv pathVal) {
    void *gerr = 0;
    int ok;
    if (!nv_wv_open || !nv_gtk.window || !nv_gtk.gtk_window_set_icon_from_file) return nv_bool(0);
    ok = nv_gtk.gtk_window_set_icon_from_file(nv_gtk.window, nv_display(pathVal), &gerr);
    if (gerr && nv_gtk.g_error_free) {
        nv_gtk.g_error_free(gerr);
    }
    if (!ok) {
        nv_wv_set_err("failed to load window icon from file");
        return nv_bool(0);
    }
    return nv_bool(1);
}

static nv nv_webview_set_icon_bytes(nv dataVal) {
    int len = 0;
    const char *raw = nv_bin(dataVal, &len);
    void *loader;
    void *pixbuf = 0;
    void *gerr = 0;
    int wrote, closed;
    if (!nv_wv_open || !nv_gtk.window || !raw || len <= 0) return nv_bool(0);
    if (!nv_gtk.gtk_window_set_icon || !nv_gtk.pixbuf_loader_new || !nv_gtk.pixbuf_loader_write ||
        !nv_gtk.pixbuf_loader_close || !nv_gtk.pixbuf_loader_get_pixbuf) {
        nv_wv_set_err("gdk-pixbuf loader unavailable");
        return nv_bool(0);
    }
    loader = nv_gtk.pixbuf_loader_new();
    if (!loader) return nv_bool(0);
    wrote = nv_gtk.pixbuf_loader_write(loader, (const unsigned char *)raw, (size_t)len, &gerr);
    if (gerr && nv_gtk.g_error_free) {
        nv_gtk.g_error_free(gerr);
        gerr = 0;
    }
    closed = nv_gtk.pixbuf_loader_close(loader, &gerr);
    if (gerr && nv_gtk.g_error_free) {
        nv_gtk.g_error_free(gerr);
    }
    if (wrote && closed) {
        pixbuf = nv_gtk.pixbuf_loader_get_pixbuf(loader);
    }
    if (pixbuf) {
        nv_gtk.gtk_window_set_icon(nv_gtk.window, pixbuf);
    }
    if (nv_gtk.g_object_unref) {
        nv_gtk.g_object_unref(loader);
    }
    if (!pixbuf) {
        nv_wv_set_err("failed to decode window icon bytes");
        return nv_bool(0);
    }
    return nv_bool(1);
}

static nv nv_webview_set_size(nv wVal, nv hVal) {
    if (!nv_wv_open || !nv_gtk.window) return nv_bool(0);
    nv_gtk.gtk_window_set_default_size(nv_gtk.window, (int)nv_as_int(wVal), (int)nv_as_int(hVal));
    return nv_bool(1);
}

static nv nv_webview_set_fullscreen(nv onVal) {
    if (!nv_wv_open || !nv_gtk.window) return nv_bool(0);
    if (nv_truthy(onVal)) {
        if (nv_gtk.gtk_window_fullscreen) nv_gtk.gtk_window_fullscreen(nv_gtk.window);
    } else {
        if (nv_gtk.gtk_window_unfullscreen) nv_gtk.gtk_window_unfullscreen(nv_gtk.window);
    }
    return nv_bool(1);
}

static nv nv_webview_minimize(void) {
    if (!nv_wv_open || !nv_gtk.window || !nv_gtk.gtk_window_iconify) return nv_bool(0);
    nv_gtk.gtk_window_iconify(nv_gtk.window);
    return nv_bool(1);
}

static nv nv_webview_maximize(void) {
    if (!nv_wv_open || !nv_gtk.window || !nv_gtk.gtk_window_maximize) return nv_bool(0);
    nv_gtk.gtk_window_maximize(nv_gtk.window);
    return nv_bool(1);
}

static nv nv_webview_close(void) {
    if (!nv_wv_open || !nv_gtk.window) return nv_bool(0);
    nv_gtk.gtk_widget_destroy(nv_gtk.window);
    return nv_bool(1);
}

static nv nv_webview_run(nv handlerObj, nv tickMsVal) {
    long long tick_ms = nv_as_int(tickMsVal);
    if (!nv_wv_open) return nv_bool(0);
    nv_wv_set_handler(handlerObj);
    if (tick_ms > 0 && nv_gtk.g_timeout_add) {
        nv_gtk.g_timeout_add((unsigned int)tick_ms, nv_gtk_timer_tick, 0);
    }
    nv_gtk.gtk_main();
    nv_wv_open = 0;
    nv_bridge_set_wake(0);
    return nv_bool(1);
}

/* ================================================================== */
/* WINDOWS: Win32 + WebView2 COM (dynamic WebView2Loader.dll, x64/arm64) */
/* ================================================================== */
#elif defined(_WIN32)

#include <objbase.h>

#define NV_WM_EVAL (WM_APP + 1)
#define NV_WM_WAKE (WM_APP + 2)
#define NV_TIMER_TICK 1

/* Minimal pure-C WebView2 COM vtables (matches official WebView2 ABI). */
typedef struct NvWV2Settings NvWV2Settings;
typedef struct NvWV2Core NvWV2Core;
typedef struct NvWV2Ctrl NvWV2Ctrl;
typedef struct NvWV2Env NvWV2Env;
typedef struct NvWV2MsgArgs NvWV2MsgArgs;

typedef struct NvWV2SettingsVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(NvWV2Settings *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *AddRef)(NvWV2Settings *);
    ULONG (STDMETHODCALLTYPE *Release)(NvWV2Settings *);
    HRESULT (STDMETHODCALLTYPE *get_IsScriptEnabled)(NvWV2Settings *, BOOL *);
    HRESULT (STDMETHODCALLTYPE *put_IsScriptEnabled)(NvWV2Settings *, BOOL);
    HRESULT (STDMETHODCALLTYPE *get_IsWebMessageEnabled)(NvWV2Settings *, BOOL *);
    HRESULT (STDMETHODCALLTYPE *put_IsWebMessageEnabled)(NvWV2Settings *, BOOL);
    HRESULT (STDMETHODCALLTYPE *get_AreDefaultScriptDialogsEnabled)(NvWV2Settings *, BOOL *);
    HRESULT (STDMETHODCALLTYPE *put_AreDefaultScriptDialogsEnabled)(NvWV2Settings *, BOOL);
    HRESULT (STDMETHODCALLTYPE *get_IsStatusBarEnabled)(NvWV2Settings *, BOOL *);
    HRESULT (STDMETHODCALLTYPE *put_IsStatusBarEnabled)(NvWV2Settings *, BOOL);
    HRESULT (STDMETHODCALLTYPE *get_AreDevToolsEnabled)(NvWV2Settings *, BOOL *);
    HRESULT (STDMETHODCALLTYPE *put_AreDevToolsEnabled)(NvWV2Settings *, BOOL);
} NvWV2SettingsVtbl;
struct NvWV2Settings { NvWV2SettingsVtbl *lpVtbl; };

typedef struct NvWV2MsgArgsVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(NvWV2MsgArgs *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *AddRef)(NvWV2MsgArgs *);
    ULONG (STDMETHODCALLTYPE *Release)(NvWV2MsgArgs *);
    HRESULT (STDMETHODCALLTYPE *get_Source)(NvWV2MsgArgs *, LPWSTR *);
    HRESULT (STDMETHODCALLTYPE *get_WebMessageAsJson)(NvWV2MsgArgs *, LPWSTR *);
    HRESULT (STDMETHODCALLTYPE *TryGetWebMessageAsString)(NvWV2MsgArgs *, LPWSTR *);
} NvWV2MsgArgsVtbl;
struct NvWV2MsgArgs { NvWV2MsgArgsVtbl *lpVtbl; };

typedef struct NvWV2CoreVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(NvWV2Core *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *AddRef)(NvWV2Core *);
    ULONG (STDMETHODCALLTYPE *Release)(NvWV2Core *);
    HRESULT (STDMETHODCALLTYPE *get_Settings)(NvWV2Core *, NvWV2Settings **);
    HRESULT (STDMETHODCALLTYPE *get_Source)(NvWV2Core *, LPWSTR *);
    HRESULT (STDMETHODCALLTYPE *Navigate)(NvWV2Core *, LPCWSTR);
    HRESULT (STDMETHODCALLTYPE *NavigateToString)(NvWV2Core *, LPCWSTR);
    void *pad[22];
    HRESULT (STDMETHODCALLTYPE *ExecuteScript)(NvWV2Core *, LPCWSTR, void *);
    void *pad2[4];
    HRESULT (STDMETHODCALLTYPE *add_WebMessageReceived)(NvWV2Core *, void *, int64_t *);
} NvWV2CoreVtbl;
struct NvWV2Core { NvWV2CoreVtbl *lpVtbl; };

typedef struct NvWV2CtrlVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(NvWV2Ctrl *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *AddRef)(NvWV2Ctrl *);
    ULONG (STDMETHODCALLTYPE *Release)(NvWV2Ctrl *);
    HRESULT (STDMETHODCALLTYPE *get_IsVisible)(NvWV2Ctrl *, BOOL *);
    HRESULT (STDMETHODCALLTYPE *put_IsVisible)(NvWV2Ctrl *, BOOL);
    HRESULT (STDMETHODCALLTYPE *get_Bounds)(NvWV2Ctrl *, RECT *);
    HRESULT (STDMETHODCALLTYPE *put_Bounds)(NvWV2Ctrl *, RECT);
    void *pad[18];
    HRESULT (STDMETHODCALLTYPE *get_CoreWebView2)(NvWV2Ctrl *, NvWV2Core **);
} NvWV2CtrlVtbl;
struct NvWV2Ctrl { NvWV2CtrlVtbl *lpVtbl; };

typedef struct NvWV2EnvVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(NvWV2Env *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *AddRef)(NvWV2Env *);
    ULONG (STDMETHODCALLTYPE *Release)(NvWV2Env *);
    HRESULT (STDMETHODCALLTYPE *CreateCoreWebView2Controller)(NvWV2Env *, HWND, void *);
} NvWV2EnvVtbl;
struct NvWV2Env { NvWV2EnvVtbl *lpVtbl; };

typedef struct NvComHandler {
    void *lpVtbl;
} NvComHandler;

typedef HRESULT (STDAPICALLTYPE *nv_wv2_create_env_fn)(LPCWSTR, LPCWSTR, void *, void *);

typedef HRESULT (WINAPI *nv_co_init_fn)(LPVOID, DWORD);
typedef void (WINAPI *nv_co_free_fn)(LPVOID);

static struct {
    HMODULE loader;
    HMODULE ole32;
    nv_wv2_create_env_fn create_env;
    nv_co_init_fn co_init;
    nv_co_free_fn co_free;
    HWND hwnd;
    HICON icon_big;
    HICON icon_small;
    NvWV2Ctrl *ctrl;
    NvWV2Core *core;
    int devtools;
    int ready;
    wchar_t *pending_html;
    wchar_t *pending_url;
} nv_win;

static wchar_t *nv_win_utf8_to_wide(const char *s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, 0, 0);
    wchar_t *w = (wchar_t *)malloc((size_t)(n > 0 ? n : 1) * sizeof(wchar_t));
    if (!w) return 0;
    MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n);
    return w;
}

static char *nv_win_wide_to_utf8(const wchar_t *w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, 0, 0, 0, 0);
    char *s = (char *)malloc((size_t)(n > 0 ? n : 1));
    if (!s) return 0;
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s, n, 0, 0);
    return s;
}

static HRESULT STDMETHODCALLTYPE nv_com_qi(void *self, REFIID riid, void **ppv) {
    (void)riid;
    *ppv = self;
    return S_OK;
}
static ULONG STDMETHODCALLTYPE nv_com_addref(void *self) { (void)self; return 1; }
static ULONG STDMETHODCALLTYPE nv_com_release(void *self) { (void)self; return 1; }

static HRESULT STDMETHODCALLTYPE nv_wv2_on_msg(void *self, NvWV2Core *sender, NvWV2MsgArgs *args) {
    LPWSTR wmsg = 0;
    (void)self;
    (void)sender;
    if (args && SUCCEEDED(args->lpVtbl->TryGetWebMessageAsString(args, &wmsg)) && wmsg) {
        char *utf8 = nv_win_wide_to_utf8(wmsg);
        if (nv_win.co_free) nv_win.co_free(wmsg);
        if (utf8) {
            nv_wv_deliver_message(utf8);
            free(utf8);
        }
    }
    return S_OK;
}

static struct {
    HRESULT (STDMETHODCALLTYPE *QI)(void *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *AR)(void *);
    ULONG (STDMETHODCALLTYPE *RL)(void *);
    HRESULT (STDMETHODCALLTYPE *Invoke)(void *, NvWV2Core *, NvWV2MsgArgs *);
} nv_wv2_msg_vtbl = { nv_com_qi, nv_com_addref, nv_com_release, nv_wv2_on_msg };
static NvComHandler nv_wv2_msg_handler = { &nv_wv2_msg_vtbl };

static HRESULT STDMETHODCALLTYPE nv_wv2_on_ctrl(void *self, HRESULT res, NvWV2Ctrl *ctrl) {
    RECT rc;
    int64_t tok = 0;
    (void)self;
    if (FAILED(res) || !ctrl) {
        return S_OK;
    }
    nv_win.ctrl = ctrl;
    ctrl->lpVtbl->AddRef(ctrl);
    ctrl->lpVtbl->get_CoreWebView2(ctrl, &nv_win.core);
    if (nv_win.core) {
        NvWV2Settings *st = 0;
        nv_win.core->lpVtbl->AddRef(nv_win.core);
        if (SUCCEEDED(nv_win.core->lpVtbl->get_Settings(nv_win.core, &st)) && st) {
            st->lpVtbl->put_IsScriptEnabled(st, TRUE);
            st->lpVtbl->put_IsWebMessageEnabled(st, TRUE);
            st->lpVtbl->put_AreDevToolsEnabled(st, nv_win.devtools ? TRUE : FALSE);
            st->lpVtbl->Release(st);
        }
        nv_win.core->lpVtbl->add_WebMessageReceived(nv_win.core, &nv_wv2_msg_handler, &tok);
    }
    GetClientRect(nv_win.hwnd, &rc);
    ctrl->lpVtbl->put_Bounds(ctrl, rc);
    ctrl->lpVtbl->put_IsVisible(ctrl, TRUE);
    nv_win.ready = 1;
    if (nv_win.pending_html && nv_win.core) {
        nv_win.core->lpVtbl->NavigateToString(nv_win.core, nv_win.pending_html);
        free(nv_win.pending_html);
        nv_win.pending_html = 0;
    } else if (nv_win.pending_url && nv_win.core) {
        nv_win.core->lpVtbl->Navigate(nv_win.core, nv_win.pending_url);
        free(nv_win.pending_url);
        nv_win.pending_url = 0;
    }
    return S_OK;
}

static struct {
    HRESULT (STDMETHODCALLTYPE *QI)(void *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *AR)(void *);
    ULONG (STDMETHODCALLTYPE *RL)(void *);
    HRESULT (STDMETHODCALLTYPE *Invoke)(void *, HRESULT, NvWV2Ctrl *);
} nv_wv2_ctrl_vtbl = { nv_com_qi, nv_com_addref, nv_com_release, nv_wv2_on_ctrl };
static NvComHandler nv_wv2_ctrl_handler = { &nv_wv2_ctrl_vtbl };

static HRESULT STDMETHODCALLTYPE nv_wv2_on_env(void *self, HRESULT res, NvWV2Env *env) {
    (void)self;
    if (SUCCEEDED(res) && env) {
        env->lpVtbl->CreateCoreWebView2Controller(env, nv_win.hwnd, &nv_wv2_ctrl_handler);
    }
    return S_OK;
}

static struct {
    HRESULT (STDMETHODCALLTYPE *QI)(void *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *AR)(void *);
    ULONG (STDMETHODCALLTYPE *RL)(void *);
    HRESULT (STDMETHODCALLTYPE *Invoke)(void *, HRESULT, NvWV2Env *);
} nv_wv2_env_vtbl = { nv_com_qi, nv_com_addref, nv_com_release, nv_wv2_on_env };
static NvComHandler nv_wv2_env_handler = { &nv_wv2_env_vtbl };

static LRESULT CALLBACK nv_win_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_SIZE:
        if (nv_win.ctrl) {
            RECT rc;
            GetClientRect(hwnd, &rc);
            nv_win.ctrl->lpVtbl->put_Bounds(nv_win.ctrl, rc);
        }
        return 0;
    case NV_WM_EVAL: {
        wchar_t *wjs = (wchar_t *)lp;
        if (nv_win.core && wjs) {
            nv_win.core->lpVtbl->ExecuteScript(nv_win.core, wjs, 0);
        }
        free(wjs);
        return 0;
    }
    case NV_WM_WAKE:
        nv_wv_deliver_tick();
        return 0;
    case WM_TIMER:
        if (wp == NV_TIMER_TICK) {
            nv_wv_deliver_tick();
        }
        return 0;
    case WM_DESTROY:
        if (nv_win.icon_big) {
            DestroyIcon(nv_win.icon_big);
            if (nv_win.icon_small && nv_win.icon_small != nv_win.icon_big) {
                DestroyIcon(nv_win.icon_small);
            }
            nv_win.icon_big = 0;
            nv_win.icon_small = 0;
        }
        nv_wv_open = 0;
        nv_bridge_set_wake(0);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void nv_win_wake(void) {
    if (nv_wv_open && nv_win.hwnd) {
        PostMessageW(nv_win.hwnd, NV_WM_WAKE, 0, 0);
    }
}

static int nv_win_load(void) {
    if (nv_win.loader) return nv_win.create_env != 0;
    nv_win.ole32 = LoadLibraryA("ole32.dll");
    if (nv_win.ole32) {
        nv_win.co_init = (nv_co_init_fn)GetProcAddress(nv_win.ole32, "CoInitializeEx");
        nv_win.co_free = (nv_co_free_fn)GetProcAddress(nv_win.ole32, "CoTaskMemFree");
    }
    nv_win.loader = LoadLibraryW(L"WebView2Loader.dll");
    if (!nv_win.loader) {
        nv_wv_set_err("WebView2Loader.dll not found");
        return 0;
    }
    nv_win.create_env = (nv_wv2_create_env_fn)GetProcAddress(nv_win.loader, "CreateCoreWebView2EnvironmentWithOptions");
    return nv_win.create_env != 0;
}

static nv nv_webview_available(void) { return nv_bool(nv_win_load()); }
static nv nv_webview_backend(void) { return nv_str(nv_win_load() ? "webview2" : "none"); }

static nv nv_webview_create(nv titleVal, nv widthVal, nv heightVal, nv resizableVal, nv devtoolsVal) {
    WNDCLASSEXW wc;
    DWORD style = WS_OVERLAPPEDWINDOW;
    wchar_t *wtitle;
    if (!nv_win_load()) return nv_bool(0);
    if (nv_win.co_init) nv_win.co_init(0, COINIT_APARTMENTTHREADED);
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = nv_win_wndproc;
    wc.hInstance = GetModuleHandleW(0);
    wc.hIcon = (HICON)LoadImageW(wc.hInstance, MAKEINTRESOURCEW(1), IMAGE_ICON, 0, 0, LR_DEFAULTSIZE | LR_SHARED);
    wc.hIconSm = (HICON)LoadImageW(wc.hInstance, MAKEINTRESOURCEW(1), IMAGE_ICON, 16, 16, LR_SHARED);
    wc.lpszClassName = L"NovusWebViewWindow";
    RegisterClassExW(&wc);
    if (!nv_truthy(resizableVal)) {
        style &= (DWORD)~(WS_THICKFRAME | WS_MAXIMIZEBOX);
    }
    wtitle = nv_win_utf8_to_wide(nv_display(titleVal));
    nv_win.hwnd = CreateWindowExW(0, L"NovusWebViewWindow", wtitle ? wtitle : L"Novus", style,
                                  CW_USEDEFAULT, CW_USEDEFAULT, (int)nv_as_int(widthVal), (int)nv_as_int(heightVal),
                                  0, 0, wc.hInstance, 0);
    free(wtitle);
    if (!nv_win.hwnd) {
        nv_wv_set_err("CreateWindowExW failed");
        return nv_bool(0);
    }
    nv_win.devtools = nv_truthy(devtoolsVal);
    ShowWindow(nv_win.hwnd, SW_SHOW);
    UpdateWindow(nv_win.hwnd);
    nv_win.create_env(0, 0, 0, &nv_wv2_env_handler);
    nv_wv_open = 1;
    nv_bridge_set_wake(nv_win_wake);
    return nv_bool(1);
}

static nv nv_webview_set_html(nv htmlVal) {
    wchar_t *w = nv_win_utf8_to_wide(nv_display(htmlVal));
    if (!nv_wv_open || !w) { free(w); return nv_bool(0); }
    if (nv_win.ready && nv_win.core) {
        nv_win.core->lpVtbl->NavigateToString(nv_win.core, w);
        free(w);
    } else {
        free(nv_win.pending_html);
        nv_win.pending_html = w;
    }
    return nv_bool(1);
}

static nv nv_webview_navigate(nv urlVal) {
    wchar_t *w = nv_win_utf8_to_wide(nv_display(urlVal));
    if (!nv_wv_open || !w) { free(w); return nv_bool(0); }
    if (nv_win.ready && nv_win.core) {
        nv_win.core->lpVtbl->Navigate(nv_win.core, w);
        free(w);
    } else {
        free(nv_win.pending_url);
        nv_win.pending_url = w;
    }
    return nv_bool(1);
}

static nv nv_webview_eval(nv jsVal) {
    wchar_t *w = nv_win_utf8_to_wide(nv_display(jsVal));
    if (!nv_wv_open || !nv_win.hwnd || !w) { free(w); return nv_bool(0); }
    PostMessageW(nv_win.hwnd, NV_WM_EVAL, 0, (LPARAM)w);
    return nv_bool(1);
}

static nv nv_webview_set_title(nv titleVal) {
    wchar_t *w = nv_win_utf8_to_wide(nv_display(titleVal));
    if (!nv_wv_open || !nv_win.hwnd || !w) { free(w); return nv_bool(0); }
    SetWindowTextW(nv_win.hwnd, w);
    free(w);
    return nv_bool(1);
}

static HICON nv_win_hicon_from_bytes(const unsigned char *buf, int len, int desired) {
    if (!buf || len < 8) return 0;
    if (buf[0] == 0x89 && buf[1] == 'P' && buf[2] == 'N' && buf[3] == 'G') {
        return CreateIconFromResourceEx((PBYTE)buf, (DWORD)len, TRUE, 0x00030000, desired, desired, LR_DEFAULTCOLOR);
    }
    if (len >= 22 && buf[0] == 0 && buf[1] == 0 && buf[2] == 1 && buf[3] == 0) {
        int count = (int)buf[4] | ((int)buf[5] << 8);
        int bestOff = -1;
        int bestSize = 0;
        int bestScore = -1;
        int i;
        for (i = 0; i < count && 6 + (i + 1) * 16 <= len; i++) {
            const unsigned char *ent = buf + 6 + i * 16;
            int w = ent[0] == 0 ? 256 : (int)ent[0];
            unsigned int sz = (unsigned int)ent[8] | ((unsigned int)ent[9] << 8) | ((unsigned int)ent[10] << 16) | ((unsigned int)ent[11] << 24);
            unsigned int off = (unsigned int)ent[12] | ((unsigned int)ent[13] << 8) | ((unsigned int)ent[14] << 16) | ((unsigned int)ent[15] << 24);
            int score;
            if (off > (unsigned int)len || sz == 0 || sz > (unsigned int)len - off) continue;
            score = desired > 0 ? (1000 - (w >= desired ? w - desired : (desired - w) * 4)) : w;
            if (score > bestScore) {
                bestScore = score;
                bestOff = (int)off;
                bestSize = (int)sz;
            }
        }
        if (bestOff >= 0 && bestSize > 0) {
            return CreateIconFromResourceEx((PBYTE)(buf + bestOff), (DWORD)bestSize, TRUE, 0x00030000, desired, desired, LR_DEFAULTCOLOR);
        }
    }
    return 0;
}

static int nv_win_apply_icons(HICON bigIcon, HICON smallIcon) {
    HICON oldBig = nv_win.icon_big;
    HICON oldSmall = nv_win.icon_small;
    if (!bigIcon && !smallIcon) return 0;
    if (!bigIcon) bigIcon = smallIcon;
    if (!smallIcon) smallIcon = bigIcon;
    SendMessageW(nv_win.hwnd, WM_SETICON, ICON_BIG, (LPARAM)bigIcon);
    SendMessageW(nv_win.hwnd, WM_SETICON, ICON_SMALL, (LPARAM)smallIcon);
    nv_win.icon_big = bigIcon;
    nv_win.icon_small = smallIcon;
    if (oldBig) DestroyIcon(oldBig);
    if (oldSmall && oldSmall != oldBig) DestroyIcon(oldSmall);
    return 1;
}

static nv nv_webview_set_icon_bytes(nv dataVal) {
    int len = 0;
    const char *raw = nv_bin(dataVal, &len);
    HICON bigIcon, smallIcon;
    if (!nv_wv_open || !nv_win.hwnd || !raw || len <= 0) return nv_bool(0);
    bigIcon = nv_win_hicon_from_bytes((const unsigned char *)raw, len, 0);
    smallIcon = nv_win_hicon_from_bytes((const unsigned char *)raw, len, 16);
    if (!nv_win_apply_icons(bigIcon, smallIcon)) {
        nv_wv_set_err("failed to decode Windows window icon (expected PNG or ICO)");
        return nv_bool(0);
    }
    return nv_bool(1);
}

static nv nv_webview_set_icon(nv pathVal) {
    wchar_t *wpath;
    FILE *fp;
    long fsize;
    unsigned char *buf;
    HICON bigIcon = 0, smallIcon = 0;
    if (!nv_wv_open || !nv_win.hwnd) return nv_bool(0);
    wpath = nv_win_utf8_to_wide(nv_display(pathVal));
    if (!wpath) return nv_bool(0);
    fp = _wfopen(wpath, L"rb");
    if (fp) {
        if (fseek(fp, 0, SEEK_END) == 0) {
            fsize = ftell(fp);
            if (fsize > 0 && fsize <= 8 * 1024 * 1024 && fseek(fp, 0, SEEK_SET) == 0) {
                buf = (unsigned char *)malloc((size_t)fsize);
                if (buf) {
                    if ((long)fread(buf, 1, (size_t)fsize, fp) == fsize) {
                        bigIcon = nv_win_hicon_from_bytes(buf, (int)fsize, 0);
                        smallIcon = nv_win_hicon_from_bytes(buf, (int)fsize, 16);
                    }
                    free(buf);
                }
            }
        }
        fclose(fp);
    }
    if (!bigIcon && !smallIcon) {
        bigIcon = (HICON)LoadImageW(0, wpath, IMAGE_ICON, 0, 0, LR_LOADFROMFILE | LR_DEFAULTSIZE);
        smallIcon = (HICON)LoadImageW(0, wpath, IMAGE_ICON, 16, 16, LR_LOADFROMFILE);
    }
    free(wpath);
    if (!nv_win_apply_icons(bigIcon, smallIcon)) {
        nv_wv_set_err("failed to load Windows window icon from file");
        return nv_bool(0);
    }
    return nv_bool(1);
}

static nv nv_webview_set_size(nv wVal, nv hVal) {
    if (!nv_wv_open || !nv_win.hwnd) return nv_bool(0);
    SetWindowPos(nv_win.hwnd, 0, 0, 0, (int)nv_as_int(wVal), (int)nv_as_int(hVal), SWP_NOMOVE | SWP_NOZORDER);
    return nv_bool(1);
}

static nv nv_webview_set_fullscreen(nv onVal) {
    if (!nv_wv_open || !nv_win.hwnd) return nv_bool(0);
    ShowWindow(nv_win.hwnd, nv_truthy(onVal) ? SW_MAXIMIZE : SW_RESTORE);
    return nv_bool(1);
}

static nv nv_webview_minimize(void) {
    if (!nv_wv_open || !nv_win.hwnd) return nv_bool(0);
    ShowWindow(nv_win.hwnd, SW_MINIMIZE);
    return nv_bool(1);
}

static nv nv_webview_maximize(void) {
    if (!nv_wv_open || !nv_win.hwnd) return nv_bool(0);
    ShowWindow(nv_win.hwnd, SW_MAXIMIZE);
    return nv_bool(1);
}

static nv nv_webview_close(void) {
    if (!nv_wv_open || !nv_win.hwnd) return nv_bool(0);
    PostMessageW(nv_win.hwnd, WM_CLOSE, 0, 0);
    return nv_bool(1);
}

static nv nv_webview_run(nv handlerObj, nv tickMsVal) {
    MSG msg;
    long long tick_ms = nv_as_int(tickMsVal);
    if (!nv_wv_open) return nv_bool(0);
    nv_wv_set_handler(handlerObj);
    if (tick_ms > 0) {
        SetTimer(nv_win.hwnd, NV_TIMER_TICK, (UINT)tick_ms, 0);
    }
    while (GetMessageW(&msg, 0, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    nv_wv_open = 0;
    nv_bridge_set_wake(0);
    return nv_bool(1);
}

/* ================================================================== */
/* macOS & iOS: Cocoa/UIKit + WKWebView via ObjC runtime (arm64/x64)   */
/* ================================================================== */
#elif defined(__APPLE__)

typedef void *nv_id;
typedef void *nv_sel;
typedef void *nv_cls;
typedef struct NvCgPoint { double x; double y; } NvCgPoint;
typedef struct NvCgSize { double w; double h; } NvCgSize;
typedef struct NvCgRect { NvCgPoint origin; NvCgSize size; } NvCgRect;

typedef nv_cls (*nv_objc_get_class_fn)(const char *);
typedef nv_sel (*nv_sel_reg_fn)(const char *);
typedef nv_cls (*nv_objc_alloc_pair_fn)(nv_cls, const char *, size_t);
typedef int (*nv_class_add_method_fn)(nv_cls, nv_sel, void (*)(void), const char *);
typedef void (*nv_objc_reg_pair_fn)(nv_cls);
typedef void (*nv_dispatch_async_f_fn)(void *, void *, void (*)(void *));

static struct {
    int loaded;
    int ok;
    void *objc_lib;
    void *ui_lib;
    void *wk_lib;
    nv_objc_get_class_fn get_class;
    nv_sel_reg_fn sel_reg;
    nv_objc_alloc_pair_fn alloc_pair;
    nv_class_add_method_fn add_method;
    nv_objc_reg_pair_fn reg_pair;
    void *msg_send;
    nv_dispatch_async_f_fn dispatch_async_f;
    void *main_queue;
    nv_id app;
    nv_id window;
    nv_id webview;
} nv_mac;

#define NV_MSG0(obj, sel) ((nv_id (*)(nv_id, nv_sel))nv_mac.msg_send)((obj), nv_mac.sel_reg(sel))
#define NV_MSG1(obj, sel, T1, a1) ((nv_id (*)(nv_id, nv_sel, T1))nv_mac.msg_send)((obj), nv_mac.sel_reg(sel), (a1))
#define NV_MSG2(obj, sel, T1, a1, T2, a2) ((nv_id (*)(nv_id, nv_sel, T1, T2))nv_mac.msg_send)((obj), nv_mac.sel_reg(sel), (a1), (a2))
#define NV_MSG4(obj, sel, T1, a1, T2, a2, T3, a3, T4, a4) ((nv_id (*)(nv_id, nv_sel, T1, T2, T3, T4))nv_mac.msg_send)((obj), nv_mac.sel_reg(sel), (a1), (a2), (a3), (a4))

static nv_id nv_mac_nsstr(const char *s) {
    nv_cls cls = nv_mac.get_class("NSString");
    return NV_MSG1(cls, "stringWithUTF8String:", const char *, s ? s : "");
}

static int nv_mac_load(void) {
    if (nv_mac.loaded) return nv_mac.ok;
    nv_mac.loaded = 1;
    nv_mac.objc_lib = dlopen("/usr/lib/libobjc.A.dylib", RTLD_LAZY | RTLD_GLOBAL);
#if defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE
    nv_mac.ui_lib = dlopen("/System/Library/Frameworks/UIKit.framework/UIKit", RTLD_LAZY | RTLD_GLOBAL);
#else
    nv_mac.ui_lib = dlopen("/System/Library/Frameworks/Cocoa.framework/Cocoa", RTLD_LAZY | RTLD_GLOBAL);
#endif
    nv_mac.wk_lib = dlopen("/System/Library/Frameworks/WebKit.framework/WebKit", RTLD_LAZY | RTLD_GLOBAL);
    if (!nv_mac.objc_lib || !nv_mac.wk_lib) {
        nv_wv_set_err("ObjC/WebKit framework unavailable");
        return 0;
    }
    nv_mac.get_class = (nv_objc_get_class_fn)dlsym(nv_mac.objc_lib, "objc_getClass");
    nv_mac.sel_reg = (nv_sel_reg_fn)dlsym(nv_mac.objc_lib, "sel_registerName");
    nv_mac.alloc_pair = (nv_objc_alloc_pair_fn)dlsym(nv_mac.objc_lib, "objc_allocateClassPair");
    nv_mac.add_method = (nv_class_add_method_fn)dlsym(nv_mac.objc_lib, "class_addMethod");
    nv_mac.reg_pair = (nv_objc_reg_pair_fn)dlsym(nv_mac.objc_lib, "objc_registerClassPair");
    nv_mac.msg_send = dlsym(nv_mac.objc_lib, "objc_msgSend");
    nv_mac.dispatch_async_f = (nv_dispatch_async_f_fn)dlsym(RTLD_DEFAULT, "dispatch_async_f");
    nv_mac.main_queue = dlsym(RTLD_DEFAULT, "_dispatch_main_q");
    nv_mac.ok = (nv_mac.get_class && nv_mac.sel_reg && nv_mac.msg_send) ? 1 : 0;
    return nv_mac.ok;
}

static void nv_mac_on_script_msg(nv_id self, nv_sel _cmd, nv_id ucc, nv_id msg) {
    nv_id body;
    const char *cstr;
    (void)self;
    (void)_cmd;
    (void)ucc;
    body = NV_MSG0(msg, "body");
    if (!body) return;
    cstr = ((const char *(*)(nv_id, nv_sel))nv_mac.msg_send)(body, nv_mac.sel_reg("UTF8String"));
    if (cstr) {
        nv_wv_deliver_message(cstr);
    }
}

static void nv_mac_on_close(nv_id self, nv_sel _cmd, nv_id notif) {
    (void)self;
    (void)_cmd;
    (void)notif;
    nv_wv_open = 0;
    nv_bridge_set_wake(0);
#if !(defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE)
    if (nv_mac.app) {
        NV_MSG1(nv_mac.app, "terminate:", nv_id, 0);
    }
#endif
}

static void nv_mac_on_timer(nv_id self, nv_sel _cmd, nv_id timer) {
    (void)self;
    (void)_cmd;
    (void)timer;
    if (nv_wv_open) {
        nv_wv_deliver_tick();
    }
}

static void nv_mac_eval_on_main(void *ctx) {
    char *js = (char *)ctx;
    if (nv_wv_open && nv_mac.webview && js) {
        NV_MSG2(nv_mac.webview, "evaluateJavaScript:completionHandler:", nv_id, nv_mac_nsstr(js), nv_id, 0);
    }
    free(js);
}

static void nv_mac_tick_on_main(void *ctx) {
    (void)ctx;
    if (nv_wv_open) {
        nv_wv_deliver_tick();
    }
}

static void nv_mac_wake(void) {
    if (nv_wv_open && nv_mac.dispatch_async_f && nv_mac.main_queue) {
        nv_mac.dispatch_async_f(nv_mac.main_queue, 0, nv_mac_tick_on_main);
    }
}

/* iOS embedding hooks so an Xcode/SwiftUI host shell can attach a WKWebView. */
void novus_ios_attach_webview(void *wkwebview) {
    if (nv_mac_load()) {
        nv_mac.webview = wkwebview;
        nv_wv_open = (wkwebview != 0);
        nv_bridge_set_wake(nv_mac_wake);
    }
}
void novus_ios_dispatch_message(const char *json) { nv_wv_deliver_message(json); }
void novus_ios_tick(void) { nv_wv_deliver_tick(); }

static nv nv_webview_available(void) { return nv_bool(nv_mac_load()); }
static nv nv_webview_backend(void) {
#if defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE
    return nv_str(nv_mac_load() ? "wkwebview-ios" : "none");
#else
    return nv_str(nv_mac_load() ? "wkwebview-macos" : "none");
#endif
}

static nv nv_webview_create(nv titleVal, nv widthVal, nv heightVal, nv resizableVal, nv devtoolsVal) {
    nv_id cfg, ucc, handler;
    nv_cls hcls;
    NvCgRect rect;
    (void)devtoolsVal;
    if (!nv_mac_load()) return nv_bool(0);
    rect.origin.x = 0.0;
    rect.origin.y = 0.0;
    rect.size.w = (double)nv_as_int(widthVal);
    rect.size.h = (double)nv_as_int(heightVal);

    hcls = nv_mac.get_class("NovusScriptHandler");
    if (!hcls) {
        hcls = nv_mac.alloc_pair(nv_mac.get_class("NSObject"), "NovusScriptHandler", 0);
        nv_mac.add_method(hcls, nv_mac.sel_reg("userContentController:didReceiveScriptMessage:"), (void (*)(void))nv_mac_on_script_msg, "v@:@@");
        nv_mac.add_method(hcls, nv_mac.sel_reg("windowWillClose:"), (void (*)(void))nv_mac_on_close, "v@:@");
        nv_mac.add_method(hcls, nv_mac.sel_reg("nvTick:"), (void (*)(void))nv_mac_on_timer, "v@:@");
        nv_mac.reg_pair(hcls);
    }
    handler = NV_MSG0(NV_MSG0(hcls, "alloc"), "init");
    cfg = NV_MSG0(NV_MSG0(nv_mac.get_class("WKWebViewConfiguration"), "alloc"), "init");
    ucc = NV_MSG0(cfg, "userContentController");
    NV_MSG2(ucc, "addScriptMessageHandler:name:", nv_id, handler, nv_id, nv_mac_nsstr("novus"));

#if defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE
    (void)titleVal;
    (void)resizableVal;
    nv_mac.webview = NV_MSG2(NV_MSG0(nv_mac.get_class("WKWebView"), "alloc"), "initWithFrame:configuration:", NvCgRect, rect, nv_id, cfg);
#else
    {
        unsigned long style = 1 | 2 | 4 | (nv_truthy(resizableVal) ? 8 : 0); /* Titled|Closable|Miniaturizable|Resizable */
        nv_mac.app = NV_MSG0(nv_mac.get_class("NSApplication"), "sharedApplication");
        NV_MSG1(nv_mac.app, "setActivationPolicy:", long, 0);
        nv_mac.window = NV_MSG4(NV_MSG0(nv_mac.get_class("NSWindow"), "alloc"),
                                "initWithContentRect:styleMask:backing:defer:",
                                NvCgRect, rect, unsigned long, style, unsigned long, 2, signed char, 0);
        NV_MSG1(nv_mac.window, "setTitle:", nv_id, nv_mac_nsstr(nv_display(titleVal)));
        NV_MSG1(nv_mac.window, "setDelegate:", nv_id, handler);
        nv_mac.webview = NV_MSG2(NV_MSG0(nv_mac.get_class("WKWebView"), "alloc"),
                                 "initWithFrame:configuration:", NvCgRect, rect, nv_id, cfg);
        NV_MSG1(nv_mac.window, "setContentView:", nv_id, nv_mac.webview);
        NV_MSG0(nv_mac.window, "center");
        NV_MSG1(nv_mac.window, "makeKeyAndOrderFront:", nv_id, 0);
        NV_MSG1(nv_mac.app, "activateIgnoringOtherApps:", signed char, 1);
    }
#endif
    nv_wv_open = 1;
    nv_bridge_set_wake(nv_mac_wake);
    return nv_bool(1);
}

static nv nv_webview_set_html(nv htmlVal) {
    if (!nv_wv_open || !nv_mac.webview) return nv_bool(0);
    NV_MSG2(nv_mac.webview, "loadHTMLString:baseURL:", nv_id, nv_mac_nsstr(nv_display(htmlVal)), nv_id, 0);
    return nv_bool(1);
}

static nv nv_webview_navigate(nv urlVal) {
    nv_id url, req;
    if (!nv_wv_open || !nv_mac.webview) return nv_bool(0);
    url = NV_MSG1(nv_mac.get_class("NSURL"), "URLWithString:", nv_id, nv_mac_nsstr(nv_display(urlVal)));
    req = NV_MSG1(nv_mac.get_class("NSURLRequest"), "requestWithURL:", nv_id, url);
    NV_MSG1(nv_mac.webview, "loadRequest:", nv_id, req);
    return nv_bool(1);
}

static nv nv_webview_eval(nv jsVal) {
    int len = 0;
    const char *src = nv_bin(jsVal, &len);
    char *copy;
    if (!nv_wv_open || !nv_mac.webview) return nv_bool(0);
    copy = (char *)malloc((size_t)len + 1);
    if (!copy) return nv_bool(0);
    memcpy(copy, src, (size_t)len);
    copy[len] = 0;
    if (nv_mac.dispatch_async_f && nv_mac.main_queue) {
        nv_mac.dispatch_async_f(nv_mac.main_queue, copy, nv_mac_eval_on_main);
    } else {
        nv_mac_eval_on_main(copy);
    }
    return nv_bool(1);
}

static nv nv_webview_set_title(nv titleVal) {
    if (!nv_wv_open || !nv_mac.window) return nv_bool(0);
    NV_MSG1(nv_mac.window, "setTitle:", nv_id, nv_mac_nsstr(nv_display(titleVal)));
    return nv_bool(1);
}

static nv nv_webview_set_icon(nv pathVal) {
#if defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE
    (void)pathVal;
    return nv_bool(0);
#else
    nv_id img;
    if (!nv_wv_open || !nv_mac.app) return nv_bool(0);
    img = NV_MSG1(NV_MSG0(nv_mac.get_class("NSImage"), "alloc"), "initWithContentsOfFile:", nv_id, nv_mac_nsstr(nv_display(pathVal)));
    if (!img) {
        nv_wv_set_err("failed to load macOS app icon from file");
        return nv_bool(0);
    }
    NV_MSG1(nv_mac.app, "setApplicationIconImage:", nv_id, img);
    NV_MSG0(img, "release");
    return nv_bool(1);
#endif
}

static nv nv_webview_set_icon_bytes(nv dataVal) {
#if defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE
    (void)dataVal;
    return nv_bool(0);
#else
    int len = 0;
    const char *raw = nv_bin(dataVal, &len);
    nv_id data, img;
    if (!nv_wv_open || !nv_mac.app || !raw || len <= 0) return nv_bool(0);
    data = NV_MSG2(nv_mac.get_class("NSData"), "dataWithBytes:length:", const void *, raw, unsigned long, (unsigned long)len);
    img = data ? NV_MSG1(NV_MSG0(nv_mac.get_class("NSImage"), "alloc"), "initWithData:", nv_id, data) : 0;
    if (!img) {
        nv_wv_set_err("failed to decode macOS app icon bytes");
        return nv_bool(0);
    }
    NV_MSG1(nv_mac.app, "setApplicationIconImage:", nv_id, img);
    NV_MSG0(img, "release");
    return nv_bool(1);
#endif
}

static nv nv_webview_set_size(nv wVal, nv hVal) {
    NvCgSize sz;
    if (!nv_wv_open || !nv_mac.window) return nv_bool(0);
    sz.w = (double)nv_as_int(wVal);
    sz.h = (double)nv_as_int(hVal);
    NV_MSG1(nv_mac.window, "setContentSize:", NvCgSize, sz);
    return nv_bool(1);
}

static nv nv_webview_set_fullscreen(nv onVal) {
    (void)onVal;
    if (!nv_wv_open || !nv_mac.window) return nv_bool(0);
    NV_MSG1(nv_mac.window, "toggleFullScreen:", nv_id, 0);
    return nv_bool(1);
}

static nv nv_webview_minimize(void) {
    if (!nv_wv_open || !nv_mac.window) return nv_bool(0);
    NV_MSG1(nv_mac.window, "miniaturize:", nv_id, 0);
    return nv_bool(1);
}

static nv nv_webview_maximize(void) {
    if (!nv_wv_open || !nv_mac.window) return nv_bool(0);
    NV_MSG1(nv_mac.window, "zoom:", nv_id, 0);
    return nv_bool(1);
}

static nv nv_webview_close(void) {
    if (!nv_wv_open || !nv_mac.window) return nv_bool(0);
    NV_MSG0(nv_mac.window, "close");
    return nv_bool(1);
}

static nv nv_webview_run(nv handlerObj, nv tickMsVal) {
    long long tick_ms = nv_as_int(tickMsVal);
    if (!nv_wv_open) return nv_bool(0);
    nv_wv_set_handler(handlerObj);
#if !(defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE)
    if (tick_ms > 0) {
        nv_id target = NV_MSG0(NV_MSG0(nv_mac.get_class("NovusScriptHandler"), "alloc"), "init");
        ((nv_id (*)(nv_id, nv_sel, double, nv_id, nv_sel, nv_id, signed char))nv_mac.msg_send)(
            nv_mac.get_class("NSTimer"),
            nv_mac.sel_reg("scheduledTimerWithTimeInterval:target:selector:userInfo:repeats:"),
            (double)tick_ms / 1000.0, target, nv_mac.sel_reg("nvTick:"), 0, 1);
    }
    if (nv_mac.app) {
        NV_MSG0(nv_mac.app, "run");
    }
#else
    (void)tick_ms;
#endif
    nv_wv_open = 0;
    nv_bridge_set_wake(0);
    return nv_bool(1);
}

/* ================================================================== */
/* ANDROID: JNI WebView bridge (aarch64 & x86_64)                      */
/* ================================================================== */
#elif defined(__ANDROID__)

typedef void (*nv_android_eval_cb)(const char *js);
typedef void (*nv_android_html_cb)(const char *html);
typedef void (*nv_android_url_cb)(const char *url);
typedef void (*nv_android_title_cb)(const char *title);

static struct {
    int attached;
    nv_android_eval_cb eval_cb;
    nv_android_html_cb html_cb;
    nv_android_url_cb url_cb;
    nv_android_title_cb title_cb;
} nv_and;

void novus_android_attach(nv_android_eval_cb eval_cb, nv_android_html_cb html_cb,
                          nv_android_url_cb url_cb, nv_android_title_cb title_cb) {
    nv_and.eval_cb = eval_cb;
    nv_and.html_cb = html_cb;
    nv_and.url_cb = url_cb;
    nv_and.title_cb = title_cb;
    nv_and.attached = 1;
    nv_wv_open = 1;
}

void novus_android_post_message(const char *json) { nv_wv_deliver_message(json); }
void novus_android_tick(void) { nv_wv_deliver_tick(); }
void novus_android_shutdown(void) { nv_wv_open = 0; nv_and.attached = 0; }

static nv nv_webview_available(void) { return nv_bool(nv_and.attached); }
static nv nv_webview_backend(void) { return nv_str("android-webview"); }

static nv nv_webview_create(nv titleVal, nv widthVal, nv heightVal, nv resizableVal, nv devtoolsVal) {
    (void)widthVal; (void)heightVal; (void)resizableVal; (void)devtoolsVal;
    if (!nv_and.attached) {
        nv_wv_set_err("Android WebView host not attached (call novus_android_attach from JNI Activity)");
        return nv_bool(0);
    }
    if (nv_and.title_cb) nv_and.title_cb(nv_display(titleVal));
    nv_wv_open = 1;
    return nv_bool(1);
}

static nv nv_webview_set_html(nv htmlVal) {
    if (!nv_and.html_cb) return nv_bool(0);
    nv_and.html_cb(nv_display(htmlVal));
    return nv_bool(1);
}

static nv nv_webview_navigate(nv urlVal) {
    if (!nv_and.url_cb) return nv_bool(0);
    nv_and.url_cb(nv_display(urlVal));
    return nv_bool(1);
}

static nv nv_webview_eval(nv jsVal) {
    if (!nv_and.eval_cb) return nv_bool(0);
    nv_and.eval_cb(nv_display(jsVal));
    return nv_bool(1);
}

static nv nv_webview_set_title(nv titleVal) {
    if (!nv_and.title_cb) return nv_bool(0);
    nv_and.title_cb(nv_display(titleVal));
    return nv_bool(1);
}
static nv nv_webview_set_icon(nv pathVal) { (void)pathVal; return nv_bool(0); }
static nv nv_webview_set_icon_bytes(nv dataVal) { (void)dataVal; return nv_bool(0); }

static nv nv_webview_set_size(nv wVal, nv hVal) { (void)wVal; (void)hVal; return nv_bool(0); }
static nv nv_webview_set_fullscreen(nv onVal) { (void)onVal; return nv_bool(0); }
static nv nv_webview_minimize(void) { return nv_bool(0); }
static nv nv_webview_maximize(void) { return nv_bool(0); }
static nv nv_webview_close(void) { nv_wv_open = 0; return nv_bool(1); }
static nv nv_webview_run(nv handlerObj, nv tickMsVal) {
    (void)tickMsVal;
    nv_wv_set_handler(handlerObj);
    return nv_bool(nv_and.attached);
}

/* ================================================================== */
/* FALLBACK / OTHER UNIX                                               */
/* ================================================================== */
#else

static nv nv_webview_available(void) { return nv_bool(0); }
static nv nv_webview_backend(void) { return nv_str("none"); }
static nv nv_webview_create(nv a, nv b, nv c, nv d, nv e) {
    (void)a; (void)b; (void)c; (void)d; (void)e;
    nv_wv_set_err("native WebView is not supported on this platform");
    return nv_bool(0);
}
static nv nv_webview_set_html(nv a) { (void)a; return nv_bool(0); }
static nv nv_webview_navigate(nv a) { (void)a; return nv_bool(0); }
static nv nv_webview_eval(nv a) { (void)a; return nv_bool(0); }
static nv nv_webview_set_title(nv a) { (void)a; return nv_bool(0); }
static nv nv_webview_set_icon(nv a) { (void)a; return nv_bool(0); }
static nv nv_webview_set_icon_bytes(nv a) { (void)a; return nv_bool(0); }
static nv nv_webview_set_size(nv a, nv b) { (void)a; (void)b; return nv_bool(0); }
static nv nv_webview_set_fullscreen(nv a) { (void)a; return nv_bool(0); }
static nv nv_webview_minimize(void) { return nv_bool(0); }
static nv nv_webview_maximize(void) { return nv_bool(0); }
static nv nv_webview_close(void) { return nv_bool(0); }
static nv nv_webview_run(nv a, nv b) { (void)a; (void)b; return nv_bool(0); }

#endif

static nv nv_webview_is_open(void) { return nv_bool(nv_wv_open); }
static nv nv_webview_error(void) { return nv_str(nv_wv_err); }

#endif /* NV_WEBVIEW_H */
