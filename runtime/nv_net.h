/* nv_net.h - TCP sockets. Part of the Novus runtime; included by novus_rt.h. */
#ifndef NV_NET_H
#define NV_NET_H

/* ------------------------------------------------------------------ */
/* TCP sockets                                                         */
/* ------------------------------------------------------------------ */

/* Non-blocking sockets plus poll(): one thread drives every connection, which
 * is what a tick loop wants anyway. A socket is an integer handle in Novus;
 * net.status() reports what the last call did, because a Novus method cannot
 * return a value and an error at once. */
#ifdef _WIN32
typedef SOCKET nv_sock;
#define NV_BADSOCK INVALID_SOCKET
#define NV_SOCKERR(e) (WSAGetLastError() == (e))
#define NV_EWOULDBLOCK WSAEWOULDBLOCK
#else
typedef int nv_sock;
#define NV_BADSOCK (-1)
#define NV_SOCKERR(e) (errno == (e))
#define NV_EWOULDBLOCK EWOULDBLOCK
#endif

enum { NV_NET_OK = 0, NV_NET_AGAIN = 1, NV_NET_CLOSED = 2, NV_NET_ERROR = 3 };

static NV_TLS int nv_net_last = NV_NET_OK;
static NV_TLS char nv_net_message[256];

static void nv_net_fail(const char *what) {
    nv_net_last = NV_NET_ERROR;
#ifdef _WIN32
    snprintf(nv_net_message, sizeof(nv_net_message), "%s: winsock error %d", what, WSAGetLastError());
#else
    snprintf(nv_net_message, sizeof(nv_net_message), "%s: %s", what, strerror(errno));
#endif
}

#ifdef _WIN32
NV_STATIC_MUTEX(nv_net_start_lock);
#endif

static void nv_net_start(void) {
#ifdef _WIN32
    static int started = 0;
    if (!NV_ATOMIC_LOAD(&started)) {
        NV_STATIC_LOCK(nv_net_start_lock);
        if (!NV_ATOMIC_LOAD(&started)) {
            WSADATA data;
            WSAStartup(MAKEWORD(2, 2), &data);
            NV_ATOMIC_STORE(&started, 1);
        }
        NV_STATIC_UNLOCK(nv_net_start_lock);
    }
#endif
}

static void nv_net_nosigpipe(nv_sock s) {
#ifdef SO_NOSIGPIPE
    int on = 1;
    setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, (const char *)&on, sizeof(on));
#else
    (void)s;
#endif
}

static int nv_net_would_block(void) {
#ifdef _WIN32
    int e = WSAGetLastError();
    return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS;
#else
    return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR;
#endif
}

static void nv_net_nonblocking(nv_sock s) {
#ifdef _WIN32
    u_long on = 1;
    ioctlsocket(s, FIONBIO, &on);
#else
    int flags = fcntl(s, F_GETFL, 0);
    if (flags >= 0) {
        fcntl(s, F_SETFL, flags | O_NONBLOCK);
    }
#ifdef FD_CLOEXEC
    {
        int fdFlags = fcntl(s, F_GETFD, 0);
        if (fdFlags >= 0) {
            fcntl(s, F_SETFD, fdFlags | FD_CLOEXEC);
        }
    }
#endif
#endif
}

static void nv_net_shutclose(nv_sock s) {
#ifdef _WIN32
    closesocket(s);
#else
    close(s);
#endif
}

/* Resolves host:port. An empty or "0.0.0.0" host binds every interface. */
static struct addrinfo *nv_net_resolve(const char *host, int port, int passive) {
    struct addrinfo hints;
    struct addrinfo *result = 0;
    char service[16];
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    if (passive) {
        hints.ai_flags = AI_PASSIVE;
    }
    snprintf(service, sizeof(service), "%d", port);
    if (getaddrinfo((host && host[0]) ? host : 0, service, &hints, &result) != 0) {
        return 0;
    }
    return result;
}

/* Fast path for numeric IPv4 or empty wildcard host: fills `out` directly
 * without invoking getaddrinfo() (which reads /etc/nsswitch.conf etc.). */
static int nv_net_parse_ipv4(const char *host, int port, int passive, struct sockaddr_in *out) {
    if (port < 0 || port > 65535) {
        return 0;
    }
    memset(out, 0, sizeof(*out));
    out->sin_family = AF_INET;
    out->sin_port = htons((uint16_t)port);
    if (!host || !host[0]) {
        if (!passive) {
            return 0;
        }
        out->sin_addr.s_addr = htonl(INADDR_ANY);
        return 1;
    }
    if (strcmp(host, "0.0.0.0") == 0) {
        out->sin_addr.s_addr = htonl(INADDR_ANY);
        return 1;
    }
    if (strcmp(host, "127.0.0.1") == 0) {
        out->sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        return 1;
    }
    return inet_pton(AF_INET, host, &out->sin_addr) == 1;
}

static nv nv_net_listen(nv host, nv port) {
    const char *h = nv_cstr(host);
    int p = (int)nv_as_int(port);
    struct sockaddr_in direct;
    struct addrinfo *info = 0;
    const struct sockaddr *sa;
    int salen;
    int family = AF_INET, socktype = SOCK_STREAM, proto = IPPROTO_TCP;
    nv_sock s;
    int on = 1;
    nv_net_start();
    nv_net_last = NV_NET_OK;
    if (nv_net_parse_ipv4(h, p, 1, &direct)) {
        sa = (const struct sockaddr *)&direct;
        salen = (int)sizeof(direct);
    } else {
        info = nv_net_resolve(h, p, 1);
        if (!info) {
            nv_net_last = NV_NET_ERROR;
            snprintf(nv_net_message, sizeof(nv_net_message), "listen: cannot resolve host");
            return nv_int(-1);
        }
        family = info->ai_family;
        socktype = info->ai_socktype;
        proto = info->ai_protocol;
        sa = info->ai_addr;
        salen = (int)info->ai_addrlen;
    }
#if defined(__linux__) && defined(SOCK_NONBLOCK) && defined(SOCK_CLOEXEC)
    s = socket(family, socktype | SOCK_NONBLOCK | SOCK_CLOEXEC, proto);
#else
    s = socket(family, socktype, proto);
#endif
    if (s == NV_BADSOCK) {
        nv_net_fail("socket");
        if (info) {
            freeaddrinfo(info);
        }
        return nv_int(-1);
    }
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char *)&on, sizeof(on));
    if (bind(s, sa, salen) != 0) {
        nv_net_fail("bind");
        nv_net_shutclose(s);
        if (info) {
            freeaddrinfo(info);
        }
        return nv_int(-1);
    }
    if (info) {
        freeaddrinfo(info);
    }
    if (listen(s, 128) != 0) {
        nv_net_fail("listen");
        nv_net_shutclose(s);
        return nv_int(-1);
    }
#if !(defined(__linux__) && defined(SOCK_NONBLOCK) && defined(SOCK_CLOEXEC))
    nv_net_nonblocking(s);
#endif
    return nv_int((long long)s);
}

/* -1 and status AGAIN when no connection is waiting. */
static nv nv_net_accept(nv server) {
    nv_sock s = (nv_sock)nv_as_int(server);
    nv_sock c;
    int on = 1;
    nv_net_last = NV_NET_OK;
#if defined(__linux__) && defined(SOCK_NONBLOCK) && defined(SOCK_CLOEXEC)
    c = accept4(s, 0, 0, SOCK_NONBLOCK | SOCK_CLOEXEC);
#else
    c = accept(s, 0, 0);
#endif
    if (c == NV_BADSOCK) {
        nv_net_last = nv_net_would_block() ? NV_NET_AGAIN : NV_NET_ERROR;
        if (nv_net_last == NV_NET_ERROR) {
            nv_net_fail("accept");
        }
        return nv_int(-1);
    }
#if !(defined(__linux__) && defined(SOCK_NONBLOCK) && defined(SOCK_CLOEXEC))
    nv_net_nonblocking(c);
#endif
    nv_net_nosigpipe(c);
    setsockopt(c, IPPROTO_TCP, TCP_NODELAY, (const char *)&on, sizeof(on));
    return nv_int((long long)c);
}

static nv nv_net_connect_timeout(nv host, nv port, nv timeoutVal) {
    struct addrinfo *info;
    nv_sock s;
    int on = 1;
    int rc;
    long long timeoutMs = nv_as_int(timeoutVal);
    nv_net_start();
    nv_net_last = NV_NET_OK;
    info = nv_net_resolve(nv_cstr(host), (int)nv_as_int(port), 0);
    if (!info) {
        nv_net_last = NV_NET_ERROR;
        snprintf(nv_net_message, sizeof(nv_net_message), "connect: cannot resolve host");
        return nv_int(-1);
    }
#if defined(__linux__) && defined(SOCK_CLOEXEC)
    s = socket(info->ai_family, info->ai_socktype | SOCK_CLOEXEC, info->ai_protocol);
#else
    s = socket(info->ai_family, info->ai_socktype, info->ai_protocol);
#endif
    if (s == NV_BADSOCK) {
        nv_net_fail("socket");
        freeaddrinfo(info);
        return nv_int(-1);
    }
    nv_net_nonblocking(s);
    rc = connect(s, info->ai_addr, (int)info->ai_addrlen);
    if (rc != 0) {
#ifdef _WIN32
        int err = WSAGetLastError();
        int inProg = (err == WSAEWOULDBLOCK || err == WSAEINPROGRESS);
#else
        int inProg = (errno == EINPROGRESS || errno == EINTR);
#endif
        if (!inProg) {
            nv_net_fail("connect");
            nv_net_shutclose(s);
            freeaddrinfo(info);
            return nv_int(-1);
        }
        {
#ifdef _WIN32
            WSAPOLLFD pfd;
            int waitRes;
            pfd.fd = s; pfd.events = POLLOUT; pfd.revents = 0;
            waitRes = WSAPoll(&pfd, 1, (INT)(timeoutMs < 0 ? -1 : (timeoutMs > INT_MAX ? INT_MAX : timeoutMs)));
#else
            struct pollfd pfd;
            int waitRes;
            long long deadline = timeoutMs < 0 ? 0 : nv_now_ms() + timeoutMs;
            pfd.fd = s; pfd.events = POLLOUT; pfd.revents = 0;
            for (;;) {
                int ms = timeoutMs < 0 ? -1 : (timeoutMs > INT_MAX ? INT_MAX : (int)timeoutMs);
                waitRes = poll(&pfd, 1, ms);
                if (waitRes >= 0 || errno != EINTR) { break; }
                if (timeoutMs >= 0) {
                    long long left = deadline - nv_now_ms();
                    timeoutMs = left < 0 ? 0 : left;
                }
            }
#endif
            if (waitRes == 0) {
                nv_net_last = NV_NET_ERROR;
                snprintf(nv_net_message, sizeof(nv_net_message), "connect: timed out");
                nv_net_shutclose(s);
                freeaddrinfo(info);
                return nv_int(-1);
            }
            if (waitRes < 0) {
                nv_net_fail("connect");
                nv_net_shutclose(s);
                freeaddrinfo(info);
                return nv_int(-1);
            }
            {
                int soErr = 0;
#ifdef _WIN32
                int slen = (int)sizeof(soErr);
#else
                socklen_t slen = (socklen_t)sizeof(soErr);
#endif
                if (getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&soErr, &slen) != 0 || soErr != 0) {
                    nv_net_last = NV_NET_ERROR;
#ifdef _WIN32
                    snprintf(nv_net_message, sizeof(nv_net_message), "connect: winsock error %d", soErr);
#else
                    snprintf(nv_net_message, sizeof(nv_net_message), "connect: %s", strerror(soErr ? soErr : errno));
#endif
                    nv_net_shutclose(s);
                    freeaddrinfo(info);
                    return nv_int(-1);
                }
            }
        }
    }
    freeaddrinfo(info);
    nv_net_nosigpipe(s);
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char *)&on, sizeof(on));
    return nv_int((long long)s);
}

static nv nv_net_connect(nv host, nv port) {
    return nv_net_connect_timeout(host, port, nv_int(30000));
}

/* Up to `max` bytes. "" with status AGAIN means nothing was ready, "" with
 * status CLOSED means the peer hung up. Uses a stack buffer for small reads
 * to avoid allocating on EAGAIN/short reads. */
static nv nv_net_recv(nv sock, nv max) {
    nv_sock s = (nv_sock)nv_as_int(sock);
    long long want = nv_as_int(max);
    char sbuf[4096];
    char *buf;
    int onHeap = 0;
    long long got;
    nv_net_last = NV_NET_OK;
    if ((long long)s < 0) {
        nv_net_last = NV_NET_ERROR;
        snprintf(nv_net_message, sizeof(nv_net_message), "recv: invalid socket");
        return &nv_empty_str_val;
    }
    if (want <= 0) {
        return &nv_empty_str_val;
    }
    if (want > 1024 * 1024) {
        want = 1024 * 1024;
    }
    if (want <= (long long)sizeof(sbuf)) {
        buf = sbuf;
    } else {
        buf = (char *)nv_alloc_atomic((size_t)want + 1);
        onHeap = 1;
    }
    do {
        got = (long long)recv(s, buf, (int)want, 0);
    } while (got < 0
#ifndef _WIN32
             && errno == EINTR
#endif
    );
    if (got == 0) {
        if (onHeap) {
            nv_gc_free_large(buf);
        }
        nv_net_last = NV_NET_CLOSED;
        return &nv_empty_str_val;
    }
    if (got < 0) {
        if (onHeap) {
            nv_gc_free_large(buf);
        }
        nv_net_last = nv_net_would_block() ? NV_NET_AGAIN : NV_NET_ERROR;
        if (nv_net_last == NV_NET_ERROR) {
            nv_net_fail("recv");
        }
        return &nv_empty_str_val;
    }
    if (!onHeap) {
        return nv_strn(sbuf, (int)got);
    }
    if (got < want / 4) {
        nv exact = nv_strn(buf, (int)got);
        nv_gc_free_large(buf);
        return exact;
    }
    buf[got] = 0;
    return nv_str_own(buf, (int)got);
}

/* Bytes actually handed to the kernel; the caller keeps the remainder in its
 * own out-buffer and retries (status AGAIN when the socket is full). */
static nv nv_net_send(nv sock, nv data) {
    nv_sock s = (nv_sock)nv_as_int(sock);
    int len;
    const char *bytes = nv_bin(data, &len);
    long long sent;
    nv_net_last = NV_NET_OK;
    if ((long long)s < 0) {
        nv_net_last = NV_NET_ERROR;
        snprintf(nv_net_message, sizeof(nv_net_message), "send: invalid socket");
        return nv_int(0);
    }
    if (len == 0) {
        return nv_int(0);
    }
    do {
#ifdef MSG_NOSIGNAL
        sent = (long long)send(s, bytes, len, MSG_NOSIGNAL);
#else
        sent = (long long)send(s, bytes, len, 0);
#endif
    } while (sent < 0
#ifndef _WIN32
             && errno == EINTR
#endif
    );
    if (sent < 0) {
        nv_net_last = nv_net_would_block() ? NV_NET_AGAIN : NV_NET_ERROR;
        if (nv_net_last == NV_NET_ERROR) {
            nv_net_fail("send");
        }
        return nv_int(0);
    }
    return nv_int(sent);
}

static nv nv_net_close(nv sock) {
    nv_sock s = (nv_sock)nv_as_int(sock);
    if ((long long)s >= 0) {
        nv_net_shutclose(s);
    }
    return nv_nil;
}

/* poll() that sleeps on after a collection's signal interrupted it, for
 * whatever remains of the timeout (-1 blocks, 0 only looks). */
static int nv_net_clamp_timeout(long long timeoutMs) {
    if (timeoutMs < 0) {
        return -1;
    }
    if (timeoutMs > INT_MAX) {
        return INT_MAX;
    }
    return (int)timeoutMs;
}

#ifdef _WIN32
static int nv_net_poll_fds(WSAPOLLFD *fds, int n, long long timeoutMs) {
    return WSAPoll(fds, (ULONG)n, (INT)nv_net_clamp_timeout(timeoutMs));
}
#else
static int nv_net_poll_fds(struct pollfd *fds, int n, long long timeoutMs) {
    long long deadline = timeoutMs < 0 ? 0 : nv_now_ms() + timeoutMs;
    int count;
    for (;;) {
        count = poll(fds, (nfds_t)n, nv_net_clamp_timeout(timeoutMs));
        if (count >= 0 || errno != EINTR) {
            return count;
        }
        if (timeoutMs >= 0) {
            long long left = deadline - nv_now_ms();
            timeoutMs = left < 0 ? 0 : left;
        }
    }
}
#endif

static nv nv_net_poll_events(nv sockets, nv timeoutMs, short ev) {
    NvArr *a;
    nv out = nv_arr();
    int i;
    int count;
#ifdef _WIN32
    WSAPOLLFD stackFds[64];
    WSAPOLLFD *fds;
#else
    struct pollfd stackFds[64];
    struct pollfd *fds;
#endif
    nv_net_last = NV_NET_OK;
    if (nv_type_of(sockets) != NV_ARR) {
        return out;
    }
    a = sockets->a;
    if (a->len == 0) {
        return out;
    }
    if (a->len <= 64) {
        fds = stackFds;
    } else {
#ifdef _WIN32
        fds = (WSAPOLLFD *)nv_alloc_atomic(sizeof(WSAPOLLFD) * (size_t)a->len);
#else
        fds = (struct pollfd *)nv_alloc_atomic(sizeof(struct pollfd) * (size_t)a->len);
#endif
    }
    for (i = 0; i < a->len; i++) {
        fds[i].fd = (nv_sock)nv_as_int(a->items[i]);
        fds[i].events = ev;
        fds[i].revents = 0;
    }
    count = nv_net_poll_fds(fds, a->len, nv_as_int(timeoutMs));
    if (count < 0) {
        if (!nv_net_would_block()) {
            nv_net_fail("poll");
        }
        return out;
    }
    for (i = 0; i < a->len; i++) {
        if (fds[i].revents != 0) {
            nv_arr_push(out->a, a->items[i]);
        }
    }
    return out;
}

/* Waits until one of `sockets` is readable (or `timeoutMs` passes) and
 * returns those that are. A timeout of 0 polls, -1 blocks. */
static nv nv_net_poll(nv sockets, nv timeoutMs) {
    return nv_net_poll_events(sockets, timeoutMs, POLLIN);
}

/* Like poll(), but reports writability - used to drain a backed up send
 * buffer without spinning. */
static nv nv_net_poll_write(nv sockets, nv timeoutMs) {
    return nv_net_poll_events(sockets, timeoutMs, POLLOUT);
}

static nv nv_net_status(void) { return nv_int(nv_net_last); }
static nv nv_net_error(void) { return nv_str(nv_net_message); }

/* "1.2.3.4:56789" of the connected peer. */
static nv nv_net_peer(nv sock) {
    nv_sock s = (nv_sock)nv_as_int(sock);
    struct sockaddr_storage addr;
    char host[64];
    char out[96];
#ifdef _WIN32
    int len = (int)sizeof(addr);
#else
    socklen_t len = (socklen_t)sizeof(addr);
#endif
    if (getpeername(s, (struct sockaddr *)&addr, &len) != 0) {
        return nv_str("");
    }
    if (addr.ss_family == AF_INET) {
        struct sockaddr_in *v4 = (struct sockaddr_in *)&addr;
        if (!inet_ntop(AF_INET, &v4->sin_addr, host, sizeof(host))) {
            return nv_str("");
        }
        snprintf(out, sizeof(out), "%s:%d", host, (int)ntohs(v4->sin_port));
        return nv_str(out);
    }
    if (addr.ss_family == AF_INET6) {
        struct sockaddr_in6 *v6 = (struct sockaddr_in6 *)&addr;
        if (!inet_ntop(AF_INET6, &v6->sin6_addr, host, sizeof(host))) {
            return nv_str("");
        }
        snprintf(out, sizeof(out), "[%s]:%d", host, (int)ntohs(v6->sin6_port));
        return nv_str(out);
    }
    return nv_str("");
}


#endif /* NV_NET_H */
