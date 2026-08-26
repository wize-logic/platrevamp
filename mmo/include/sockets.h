/*
 * sockets.h — the socket layer, spelled once for both hosts.
 *
 * Only net.c and handoff.c include this, and NOTHING that the game half of
 * this client compiles does: on Windows it pulls in winsock2.h, and the
 * engine's DS wifi sources have their own SOCKET type that collides with it.
 * That is the same quarantine the port draws with PC_HIDE_WIN32, kept here by
 * keeping this header out of net.h and client.h.
 *
 * WHY THERE IS A SHIM AT ALL, and why only one half of it survives the port:
 *
 * On Linux the fused engine+client binary links the engine's DS wireless stack
 * (NitroDWC/NitroWiFi), which contributes WEAK definitions of socket, connect,
 * recv, send, getsockopt and setsockopt. Those satisfy the single-namespace
 * link, so glibc's strong versions are never pulled in and a plain socket()
 * dispatches into an uninitialised DS stack and faults. Those six are made as
 * syscalls instead, which nothing can shadow; sockets.c says why that is the
 * form rather than resolving them out of libc by name, and what the version
 * that did cost a static build.
 *
 * On Windows none of that applies, and not because PE has no weak symbols. It
 * is that i386 PE decorates a stdcall import: winsock's entry point is
 * _socket@12 and the DS stack's is plain _socket, so the two never meet in the
 * first place. The Windows half therefore calls the functions directly, which
 * is what the Linux standalone build (no engine in the link) effectively does
 * too.
 */
#ifndef MMO_SOCKETS_H
#define MMO_SOCKETS_H

#include <stddef.h>

#if defined(_WIN32)

#include <winsock2.h>
#include <ws2tcpip.h>

/* Winsock has no MSG_NOSIGNAL because it has no SIGPIPE to suppress. */
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

#define MMO_EAGAIN      WSAEWOULDBLOCK
#define MMO_EWOULDBLOCK WSAEWOULDBLOCK
#define MMO_EINPROGRESS WSAEWOULDBLOCK   /* a Winsock connect says WOULDBLOCK */
#define MMO_EINTR       WSAEINTR
#define MMO_ECONNRESET  WSAECONNRESET

#else /* !_WIN32 */

#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <unistd.h>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <sys/types.h>

#define MMO_EAGAIN      EAGAIN
#define MMO_EWOULDBLOCK EWOULDBLOCK
#define MMO_EINPROGRESS EINPROGRESS
#define MMO_EINTR       EINTR
#define MMO_ECONNRESET  ECONNRESET

#endif /* _WIN32 */

/*
 * The socket layer, as this client uses it. Descriptors travel as `int`
 * everywhere — including through net.h, which the game half does include — and
 * -1 is the one invalid value. That is exactly what a failed Winsock call
 * hands back too: INVALID_SOCKET is (SOCKET)~0, which is (int)-1 on the 32-bit
 * build both hosts use.
 */

/* Ready the layer. 0 when sockets can be used, -1 when they cannot; the
 * caller fails loudly rather than dispatching into something dead. */
int mmo_sock_ready(void);

/* A non-blocking stream socket, or -1. */
int mmo_sock_open(int family, int type, int protocol);

int  mmo_sock_connect(int fd, const struct sockaddr *sa, unsigned salen);
long mmo_sock_recv(int fd, void *buf, size_t len, int flags);
long mmo_sock_send(int fd, const void *buf, size_t len, int flags);
int  mmo_sock_error(int fd);          /* SO_ERROR, or -1 if it cannot be read */
void mmo_sock_nodelay(int fd);
int  mmo_sock_nonblock(int fd);       /* for a descriptor from somewhere else */
void mmo_sock_close(int fd);

/* Readiness for one socket, with a zero timeout: never blocks the frame.
 * `want_write` asks about writability as well. The answer is the same bit set
 * on both hosts. */
#define MMO_POLL_IN   0x01
#define MMO_POLL_OUT  0x02
#define MMO_POLL_ERR  0x04
#define MMO_POLL_HUP  0x08
int mmo_sock_poll(int fd, int want_write, int *revents);

/* The last socket error, and what to call it. Windows keeps this somewhere
 * other than errno, which is the whole reason these exist. */
int         mmo_sock_errno(void);
const char *mmo_sock_strerror(int err);

/*
 * Name resolution and address text, through the same door as everything else.
 *
 * These forward to getaddrinfo / inet_pton / inet_ntop and would be pointless
 * on POSIX alone. They exist because on Windows every one of those lives in
 * ws2_32.dll, and an IMPORT of that library is loaded before main() -- which
 * is before the engine has claimed the console's identity-mapped addresses,
 * and the loader's work for that DLL lands 8 MB thread stacks in the middle of
 * them. Reaching the library by hand, later, is what keeps the guest map free;
 * sockets.c carries the measurement. So this is the one file that names
 * ws2_32, and the rest of the client asks it.
 */
int         mmo_sock_resolve(const char *host, const char *port,
                             struct addrinfo **out);
void        mmo_sock_free_resolved(struct addrinfo *ai);
const char *mmo_sock_resolve_error(int err);
int         mmo_sock_pton(int family, const char *text, void *addr);
const char *mmo_sock_ntop(int family, const void *addr, char *out, size_t cap);

#endif /* MMO_SOCKETS_H */
