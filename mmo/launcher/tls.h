/*
 * tls.h -- one TLS client session under the update fetch, on mbedTLS.
 *
 * fetch.c owns the socket, the stall deadline and the waiting; this owns the
 * handshake, the record layer and the trust decision, and reaches the wire
 * only through the two calls the fetch hands it. No socket header is included
 * here and nothing branches on the host, so the same object serves the three
 * toolchains and the seam (platform.h, sockets.h) stays where it is.
 *
 * What is trusted: the server's certificate must chain to a root compiled in
 * (tls_roots.gen.h, generated from third_party/cacert.pem, Mozilla's store as
 * curl publishes it) or to a certificate the operator names (`feed-ca` in
 * launcher.cfg), and it must carry the host the URL named. The feed's own
 * signature still stands behind every byte that arrives (feed.h); TLS adds
 * that nobody on the path reads the traffic, replays an old signed feed, or
 * holds an install at a revision the operator has moved past. mmo/docs/FEED.md.
 */

#ifndef PLATREVAMP_TLS_H
#define PLATREVAMP_TLS_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct mmo_tls mmo_tls;

/*
 * What a wire call, and what every call below, may answer besides a byte
 * count: the socket has to become readable or writable before anything more
 * can happen, or the attempt is over and `err` says why.
 */
#define MMO_TLS_ERR        (-1)
#define MMO_TLS_WANT_READ  (-2)
#define MMO_TLS_WANT_WRITE (-3)

/* The fetch's two wire calls. Each moves what it can and returns the count,
 * 0 for the peer's orderly close (recv only), or one of the three above. */
typedef long (*mmo_tls_send_fn)(void *ud, const void *buf, size_t n);
typedef long (*mmo_tls_recv_fn)(void *ud, void *buf, size_t n);

/*
 * A client session for `host` -- the name sent as SNI and the one the
 * certificate must carry -- over the caller's wire. `ca`, when not NULL or
 * empty, is a PEM file of certificates trusted beside the compiled-in roots.
 * No bytes move here. NULL with the reason in `err` when the session cannot
 * be set up at all.
 */
mmo_tls *mmo_tls_open(const char *host, const char *ca,
                      mmo_tls_send_fn send, mmo_tls_recv_fn recv, void *ud,
                      char *err, size_t errcap);

/* Drive the handshake. 0 once the session is up and the certificate has
 * passed; MMO_TLS_WANT_READ / _WRITE to be called again once the socket is
 * ready; MMO_TLS_ERR with the one line a player or operator is shown. */
int mmo_tls_handshake(mmo_tls *t, char *err, size_t errcap);

/* Application bytes, after the handshake. >0 moved (send may move fewer than
 * asked), 0 for the peer's orderly close (recv), or one of the three. */
long mmo_tls_send(mmo_tls *t, const void *data, size_t n,
                  char *err, size_t errcap);
long mmo_tls_recv(mmo_tls *t, void *buf, size_t cap, char *err, size_t errcap);

/* A best-effort close_notify, then everything freed. NULL is fine. */
void mmo_tls_close(mmo_tls *t);

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_TLS_H */
