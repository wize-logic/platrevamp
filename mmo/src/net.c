/* net.c — non-blocking TCP transport. See net.h for the contract.
 *
 * The socket is O_NONBLOCK from creation, so connect(), recv() and send() never
 * park the caller. pump() polls with a zero timeout and does a bounded amount of
 * I/O, so it fits inside a frame without stalling the render loop. */
#include "net.h"
#include "codec.h"

#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <sys/types.h>

/* Read chunk pulled per recv() call; pump loops until the socket drains. */
#define NET_READ_CHUNK 4096

/* Real glibc socket-family entry points, resolved by name from libc.so.6.
 *
 * When this file is linked into the fused engine+client binary, the engine's DS
 * wireless stack (NitroDWC/NitroWiFi) contributes *weak* definitions of the
 * POSIX socket family — socket/connect/recv/send/getsockopt/setsockopt — which
 * satisfy the single-namespace link so glibc's strong versions are never pulled
 * in. A plain socket() then dispatches into the uninitialised DS stack
 * (SOCLi_Alloc on a null config) and faults. poll/close/fcntl/getaddrinfo carry
 * no such shadow and already bind to glibc. Reaching the real functions through
 * libc's own handle sidesteps the shadow; in the standalone client (no engine in
 * the link) these are the very functions the linker would have bound directly. */
static int     (*libc_socket)(int, int, int);
static int     (*libc_connect)(int, const struct sockaddr *, socklen_t);
static ssize_t (*libc_recv)(int, void *, size_t, int);
static ssize_t (*libc_send)(int, const void *, size_t, int);
static int     (*libc_getsockopt)(int, int, int, void *, socklen_t *);
static int     (*libc_setsockopt)(int, int, int, const void *, socklen_t);

/* Resolve the pointers once. Returns 0 on success, -1 if libc's socket layer
 * cannot be reached — in which case the caller fails loudly rather than call
 * through a null pointer or fall back into the engine's dead DS stack. */
static int net_libc_ready(void)
{
    if (libc_socket != NULL)
        return 0;

    void *libc = dlopen("libc.so.6", RTLD_LAZY | RTLD_NOLOAD);
    if (libc == NULL)
        libc = dlopen("libc.so.6", RTLD_LAZY);
    if (libc == NULL)
        return -1;

    libc_socket     = dlsym(libc, "socket");
    libc_connect    = dlsym(libc, "connect");
    libc_recv       = dlsym(libc, "recv");
    libc_send       = dlsym(libc, "send");
    libc_getsockopt = dlsym(libc, "getsockopt");
    libc_setsockopt = dlsym(libc, "setsockopt");

    if (libc_socket == NULL || libc_connect == NULL || libc_recv == NULL ||
        libc_send == NULL || libc_getsockopt == NULL || libc_setsockopt == NULL) {
        libc_socket = NULL; /* all-or-nothing: force a clean retry next time */
        return -1;
    }
    return 0;
}

static void set_error(mmo_net *n, const char *what)
{
    /* Capture errno at the point of failure for a useful message. */
    int e = errno;
    snprintf(n->errmsg, sizeof n->errmsg, "%s: %s", what, strerror(e));
    if (n->fd >= 0) {
        close(n->fd);
        n->fd = -1;
    }
    n->state = MMO_NET_ERROR;
}

/* --- byte buffer ------------------------------------------------------- */

static void buf_free(mmo_buf *b)
{
    free(b->data);
    b->data = NULL;
    b->head = b->len = b->cap = 0;
}

/* Drop the consumed prefix so head-based reads do not grow the buffer forever. */
static void buf_compact(mmo_buf *b)
{
    if (b->head == 0)
        return;
    if (b->head == b->len) {
        b->head = b->len = 0;
        return;
    }
    memmove(b->data, b->data + b->head, b->len - b->head);
    b->len -= b->head;
    b->head = 0;
}

/* Ensure room for `extra` more bytes past len, compacting first if it helps. */
static int buf_reserve(mmo_buf *b, size_t extra)
{
    if (b->head > 0 && b->len + extra > b->cap)
        buf_compact(b);
    if (b->len + extra <= b->cap)
        return 0;
    size_t want = b->cap ? b->cap : 256;
    while (want < b->len + extra)
        want *= 2;
    u8 *p = realloc(b->data, want);
    if (!p)
        return -1;
    b->data = p;
    b->cap = want;
    return 0;
}

static int buf_append(mmo_buf *b, const void *data, size_t len)
{
    if (len == 0)
        return 0;
    if (buf_reserve(b, len) != 0)
        return -1;
    memcpy(b->data + b->len, data, len);
    b->len += len;
    return 0;
}

/* --- lifecycle --------------------------------------------------------- */

void mmo_net_init(mmo_net *n)
{
    n->fd = -1;
    n->state = MMO_NET_IDLE;
    memset(&n->tx, 0, sizeof n->tx);
    memset(&n->rx, 0, sizeof n->rx);
    n->errmsg[0] = '\0';
}

int mmo_net_connect(mmo_net *n, const char *host, u16 port)
{
    mmo_net_init(n);

    if (net_libc_ready() != 0) {
        snprintf(n->errmsg, sizeof n->errmsg,
                 "socket layer unavailable: could not resolve libc");
        n->state = MMO_NET_ERROR;
        return -1;
    }

    char portstr[16];
    snprintf(portstr, sizeof portstr, "%u", (unsigned)port);

    struct addrinfo hints, *res = NULL;
    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    int gai = getaddrinfo(host, portstr, &hints, &res);
    if (gai != 0) {
        snprintf(n->errmsg, sizeof n->errmsg, "resolve %s: %s", host,
                 gai_strerror(gai));
        n->state = MMO_NET_ERROR;
        return -1;
    }

    /* Try each resolved address; keep the first whose non-blocking connect
     * either completes or is safely in flight. */
    for (struct addrinfo *ai = res; ai; ai = ai->ai_next) {
        int fd = libc_socket(ai->ai_family, ai->ai_socktype | SOCK_NONBLOCK,
                             ai->ai_protocol);
        if (fd < 0)
            continue;

        int one = 1;
        libc_setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);

        int rc = libc_connect(fd, ai->ai_addr, ai->ai_addrlen);
        if (rc == 0) {
            n->fd = fd;
            n->state = MMO_NET_CONNECTED;
            freeaddrinfo(res);
            return 0;
        }
        if (errno == EINPROGRESS || errno == EINTR) {
            n->fd = fd;
            n->state = MMO_NET_CONNECTING;
            freeaddrinfo(res);
            return 0;
        }
        close(fd);
    }

    freeaddrinfo(res);
    snprintf(n->errmsg, sizeof n->errmsg, "connect %s:%u: %s", host,
             (unsigned)port, strerror(errno ? errno : ECONNREFUSED));
    n->state = MMO_NET_ERROR;
    return -1;
}

/* Resolve a pending non-blocking connect once the socket reports writable. */
static int finish_connect(mmo_net *n)
{
    int err = 0;
    socklen_t elen = sizeof err;
    if (libc_getsockopt(n->fd, SOL_SOCKET, SO_ERROR, &err, &elen) != 0) {
        set_error(n, "getsockopt(SO_ERROR)");
        return -1;
    }
    if (err != 0) {
        errno = err;
        set_error(n, "connect");
        return -1;
    }
    n->state = MMO_NET_CONNECTED;
    return 0;
}

/* Drain as much of the tx queue as the socket will take without blocking. */
static int flush_tx(mmo_net *n)
{
    while (n->tx.head < n->tx.len) {
        ssize_t w = libc_send(n->fd, n->tx.data + n->tx.head,
                              n->tx.len - n->tx.head, MSG_NOSIGNAL);
        if (w > 0) {
            n->tx.head += (size_t)w;
            continue;
        }
        if (w < 0 && errno == EINTR)
            continue;
        if (w < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
            break; /* kernel buffer full; try again next pump */
        set_error(n, "send");
        return -1;
    }
    buf_compact(&n->tx);
    return 0;
}

/* Read everything currently available into rx without blocking. */
static int fill_rx(mmo_net *n)
{
    for (;;) {
        if (buf_reserve(&n->rx, NET_READ_CHUNK) != 0) {
            errno = ENOMEM;
            set_error(n, "recv");
            return -1;
        }
        ssize_t r = libc_recv(n->fd, n->rx.data + n->rx.len, NET_READ_CHUNK, 0);
        if (r > 0) {
            n->rx.len += (size_t)r;
            continue;
        }
        if (r == 0) {
            /* Orderly shutdown by the peer. */
            close(n->fd);
            n->fd = -1;
            n->state = MMO_NET_CLOSED;
            return -1;
        }
        if (errno == EINTR)
            continue;
        if (errno == EAGAIN || errno == EWOULDBLOCK)
            break; /* nothing more right now */
        set_error(n, "recv");
        return -1;
    }
    return 0;
}

int mmo_net_pump(mmo_net *n)
{
    if (n->state != MMO_NET_CONNECTING && n->state != MMO_NET_CONNECTED)
        return -1;

    struct pollfd pfd;
    pfd.fd = n->fd;
    pfd.events = POLLIN;
    if (n->state == MMO_NET_CONNECTING || n->tx.head < n->tx.len)
        pfd.events |= POLLOUT;
    pfd.revents = 0;

    int pr = poll(&pfd, 1, 0); /* zero timeout: never blocks the frame */
    if (pr < 0) {
        if (errno == EINTR)
            return 0;
        set_error(n, "poll");
        return -1;
    }
    if (pr == 0)
        return 0; /* no readiness this frame */

    if (pfd.revents & (POLLERR | POLLNVAL)) {
        /* Surface the real error via SO_ERROR rather than a bare flag. */
        int err = 0;
        socklen_t elen = sizeof err;
        if (libc_getsockopt(n->fd, SOL_SOCKET, SO_ERROR, &err, &elen) != 0 || err == 0)
            err = ECONNRESET;
        errno = err;
        set_error(n, n->state == MMO_NET_CONNECTING ? "connect" : "poll");
        return -1;
    }

    if (n->state == MMO_NET_CONNECTING) {
        if (pfd.revents & (POLLOUT | POLLHUP)) {
            if (finish_connect(n) != 0)
                return -1;
        } else {
            return 0; /* still waiting */
        }
    }

    if (n->state == MMO_NET_CONNECTED) {
        if ((pfd.revents & POLLOUT) && flush_tx(n) != 0)
            return -1;
        if ((pfd.revents & (POLLIN | POLLHUP)) && fill_rx(n) != 0)
            return -1;
    }
    return 0;
}

int mmo_net_send(mmo_net *n, const void *data, size_t len)
{
    if (n->state != MMO_NET_CONNECTING && n->state != MMO_NET_CONNECTED)
        return -1;
    return buf_append(&n->tx, data, len);
}

size_t mmo_net_recv(mmo_net *n, void *out, size_t max)
{
    size_t have = n->rx.len - n->rx.head;
    size_t take = have < max ? have : max;
    if (take > 0) {
        memcpy(out, n->rx.data + n->rx.head, take);
        n->rx.head += take;
        buf_compact(&n->rx);
    }
    return take;
}

size_t mmo_net_available(const mmo_net *n)
{
    return n->rx.len - n->rx.head;
}

void mmo_net_close(mmo_net *n)
{
    if (n->fd >= 0)
        close(n->fd);
    buf_free(&n->tx);
    buf_free(&n->rx);
    n->fd = -1;
    n->state = MMO_NET_IDLE;
    n->errmsg[0] = '\0';
}

const char *mmo_net_state_name(mmo_net_state s)
{
    switch (s) {
    case MMO_NET_IDLE:       return "idle";
    case MMO_NET_CONNECTING: return "connecting";
    case MMO_NET_CONNECTED:  return "connected";
    case MMO_NET_CLOSED:     return "closed";
    case MMO_NET_ERROR:      return "error";
    }
    return "?";
}

void mmo_net_attach(mmo_net *n, int fd)
{
    mmo_net_init(n);
    if (net_libc_ready() != 0) {
        snprintf(n->errmsg, sizeof n->errmsg,
                 "socket layer unavailable: could not resolve libc");
        n->state = MMO_NET_ERROR;
        return;
    }
    int fl = fcntl(fd, F_GETFL, 0);
    if (fl >= 0)
        fcntl(fd, F_SETFL, fl | O_NONBLOCK);
    n->fd = fd;
    n->state = MMO_NET_CONNECTED;
}

/* --- one-frame read with an explicit outcome --------------------------- */

mmo_read_result mmo_net_read_frame(mmo_net *n, mmo_buf *acc,
                                   const u8 **body, size_t *blen,
                                   int max_frames, int frame_us)
{
    for (int f = 0; f < max_frames; f++) {
        /* Try to complete a frame from whatever is already buffered. */
        mmo_rbuf r;
        mmo_rbuf_init(&r, acc->data + acc->head, acc->len - acc->head);
        const u8 *p;
        size_t pn;
        mmo_frame_result fr = mmo_frame_get(&r, &p, &pn);
        if (fr == MMO_FRAME_OK) {
            acc->head += r.pos; /* consume the frame; body stays valid to caller */
            *body = p;
            *blen = pn;
            return MMO_READ_OK;
        }
        if (fr == MMO_FRAME_BAD)
            return MMO_READ_BAD;

        /* SHORT: pump for more, then drain whatever arrived into acc. */
        int pr = mmo_net_pump(n);
        size_t avail = mmo_net_available(n);
        if (avail > 0) {
            if (buf_reserve(acc, avail) != 0) {
                errno = ENOMEM;
                return MMO_READ_DROPPED;
            }
            acc->len += mmo_net_recv(n, acc->data + acc->len, avail);
            continue; /* retry the frame decode immediately with the new bytes */
        }
        if (pr != 0)
            return MMO_READ_DROPPED; /* link gone, nothing buffered to finish a frame */
        usleep(frame_us);
    }
    return MMO_READ_TIMEOUT;
}

void mmo_net_read_reset(mmo_buf *acc)
{
    buf_free(acc);
}
