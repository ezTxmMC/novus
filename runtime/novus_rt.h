#ifndef NOVUS_RT_H
#define NOVUS_RT_H

#include "nv_platform.h"   /* system headers, feature macros, platform shims */
#include "nv_values.h"     /* NvVal, arrays, maps, objects, classes */
#include "nv_memory.h"     /* allocator, garbage collector, roots, threads registry */
#include "nv_data.h"       /* string builder, errors, constructors, arrays, maps */
#include "nv_display.h"    /* type names, display, coercion */
#include "nv_ops.h"        /* operators, fast paths, indexing, members */
#include "nv_classes.h"    /* classes, objects, enums */
#include "nv_strings.h"    /* string helpers */
#if !defined(NV_MODULAR_RT) || defined(NV_USE_SEXP)
#include "nv_sexp.h"       /* s-expression navigation for the compiler */
#else
static void nv_sexp_release(void) {}
#endif
#include "nv_invoke.h"     /* method calls on any value, iteration */
#include "nv_typed.h"      /* unboxed numbers of typed code: declared fields, mixed operands */
#include "nv_io.h"         /* console I/O, files, builtins, program start */
#include "nv_path.h"       /* path module */
#include "nv_os.h"         /* os module (nv_shell.h, nv_os_stat.h, nv_os_fs.h, nv_os_proc.h) */
#include "nv_std.h"        /* std natives: math, time, random, fmt, hash, io */
#if !defined(NV_MODULAR_RT) || defined(NV_USE_STDIN)
#include "nv_stdin.h"      /* io.readBytes, io.eof */
#endif
#if !defined(NV_MODULAR_RT) || defined(NV_USE_HTTP)
#include "nv_http.h"       /* http module */
#endif
#if !defined(NV_MODULAR_RT) || defined(NV_USE_UTF8) || defined(NV_USE_UNICODE) || defined(NV_USE_JSON) || defined(NV_USE_HTTP)
#include "nv_utf8.h"       /* UTF-8 decoding and encoding */
#endif
#if !defined(NV_MODULAR_RT) || defined(NV_USE_UNICODE)
#include "nv_unicode.h"    /* UTF-8 code points and UTF-16 positions */
#endif
#if !defined(NV_MODULAR_RT) || defined(NV_USE_JSON) || defined(NV_USE_HTTP)
#include "nv_json.h"       /* json module (nv_json_*.h) */
#endif
#if !defined(NV_MODULAR_RT) || defined(NV_USE_BITS)
#include "nv_bits.h"       /* bitwise operations */
#endif
#if !defined(NV_MODULAR_RT) || defined(NV_USE_BYTES)
#include "nv_bytes.h"      /* binary buffers */
#endif
#if !defined(NV_MODULAR_RT) || defined(NV_USE_NET)
#include "nv_net.h"        /* TCP sockets */
#endif
#if !defined(NV_MODULAR_RT) || defined(NV_USE_ZLIB)
#include "nv_zlib.h"       /* zlib / deflate */
#endif
#if !defined(NV_MODULAR_RT) || defined(NV_USE_REGEX)
#include "nv_regex.h"      /* linear-time Thompson NFA / PikeVM regex */
#endif
#if !defined(NV_MODULAR_RT) || defined(NV_USE_CRYPTO) || defined(NV_USE_RSA)
#include "nv_crypto.h"     /* SHA-1, MD5, AES, random bytes */
#endif
#if !defined(NV_MODULAR_RT) || defined(NV_USE_RSA)
#include "nv_rsa.h"        /* RSA */
#endif
#if !defined(NV_MODULAR_RT) || defined(NV_USE_HARDWARE)
#include "nv_hardware.h"   /* native hardware: telemetry, peripherals, low-level I/O, desktop */
#endif
#if !defined(NV_MODULAR_RT) || defined(NV_USE_BRIDGE) || defined(NV_USE_WEBVIEW)
#include "nv_bridge.h"     /* nv <-> nvh native bridge & cross-thread UI queue */
#endif
#if !defined(NV_MODULAR_RT) || defined(NV_USE_WEBVIEW)
#include "nv_webview.h"    /* cross-platform native WebView window & IPC */
#endif
#if !defined(NV_MODULAR_RT) || defined(NV_USE_FFI)
#include "nv_ffi.h"        /* native C / C++ library interop, pointers and typed buffers */
#endif
#if !defined(NV_MODULAR_RT) || defined(NV_USE_TENSOR)
#include "nv_tensor.h"     /* SIMD + BLIS GEMM tensor & AI math engine */
#endif
#if !defined(NV_MODULAR_RT) || defined(NV_USE_THREADS)
#include "nv_threads.h"    /* threads, virtual threads, tasks, locks, channels */
#else
static int nv_gc_vt_bounds(void *vtp, char **lo, char **hi) {
    (void)vtp;
    (void)lo;
    (void)hi;
    return 0;
}
static void nv_gc_scan_fibers(void) {}
#endif

#endif /* NOVUS_RT_H */
