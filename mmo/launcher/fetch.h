/*
 * fetch.h — one HTTP GET, for the update the feed vouches for.
 *
 * This client speaks plain http on purpose. The trust in an update is the
 * operator's RSA signature over the feed and the sha256 the signed feed holds
 * for every file (feed.h); a transport that also promised authenticity would
 * add a TLS stack to the launcher while adding nothing to what is checked.
 * What the transport can do is fail — so every failure here is a one-line
 * reason a player or an operator can act on, and a redirect names where the
 * server pointed, because "the proxy forces https" is the usual cause and the
 * fix is a proxy rule, not a client change. See mmo/FEED.md.
 */

#ifndef PLATREVAMP_FETCH_H
#define PLATREVAMP_FETCH_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MMO_FETCH_HOST 256
#define MMO_FETCH_PATH 512
#define MMO_FETCH_ERR  256

/*
 * Split `http://host[:port][/base]` into its parts. `base` keeps a leading
 * slash and loses a trailing one; an empty path is "". Anything that is not
 * an http URL — https included — is refused by name. Returns 0, or -1 with
 * the reason in `err`.
 */
int mmo_fetch_split(const char *url, char *host, size_t hostcap,
                    char *port, size_t portcap, char *base, size_t basecap,
                    char *err, size_t errcap);

/*
 * GET http://host:port/path into `buf`. Only a 200 with a body no larger than
 * `cap` succeeds; a redirect reports where the server pointed. The transfer
 * fails after 30 seconds with no bytes moving. Returns the body's length, or
 * -1 with the reason in `err`.
 */
long mmo_fetch_buf(const char *host, const char *port, const char *path,
                   void *buf, size_t cap, char *err, size_t errcap);

/*
 * The same GET, streamed into the file at `dest`, which is truncated first.
 * `cap` bounds the body. `tick`, when given, hears every arrival as (bytes
 * so far, expected total) — it is for a progress line, so a caller throttles
 * its own drawing, not this. Returns the body's length, or -1 with the
 * reason in `err` and the file removed.
 */
long mmo_fetch_file(const char *host, const char *port, const char *path,
                    const char *dest, long cap,
                    void (*tick)(void *ud, long got, long total), void *tickud,
                    char *err, size_t errcap);

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_FETCH_H */
