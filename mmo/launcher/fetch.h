/*
 * fetch.h -- one HTTP GET, plain or under TLS, for the update the feed
 * vouches for.
 *
 * The trust in an update is the operator's RSA signature over the feed and
 * the sha256 the signed feed holds for every file (feed.h): nothing this
 * fetch brings back is used before that check. What https adds on top is a
 * transport nobody on the path can read, replay or hold back -- the
 * operator's certificate, verified against the roots compiled in (tls.h) --
 * and a channel that can live behind any proxy that insists on it. Plain
 * http still works, for a tester's server on a laptop. Every failure here is
 * a one-line reason a player or an operator can act on. See mmo/docs/FEED.md.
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
 * Where a channel is served: the parts of `http://host[:port][/base]` or
 * `https://host[:port][/base]`. `base` keeps a leading slash and loses a
 * trailing one; an empty path is "". `ca` is not part of the URL: it names
 * an optional PEM file of certificates trusted beside the compiled-in roots
 * (launcher.cfg's `feed-ca`), and mmo_fetch_split leaves it NULL.
 */
typedef struct {
    int  tls;                      /* 1 for https://, 0 for http:// */
    char host[MMO_FETCH_HOST];
    char port[16];                 /* the URL's, else 443 or 80 */
    char base[MMO_FETCH_PATH];
    const char *ca;
} mmo_fetch_origin;

/* Split a URL into `o`. Anything but http:// or https:// is refused by name.
 * Returns 0, or -1 with the reason in `err`. */
int mmo_fetch_split(const char *url, mmo_fetch_origin *o,
                    char *err, size_t errcap);

/*
 * GET `path` from `o` into `buf`. Only a 200 with a body no larger than `cap`
 * succeeds. A redirect is followed when it keeps or raises the scheme (http
 * to http or https, https to https), a few hops at most; one back to plain
 * http from https is refused by name. The transfer fails after 30 seconds
 * with no bytes moving. Returns the body's length, or -1 with the reason in
 * `err`.
 */
long mmo_fetch_buf(const mmo_fetch_origin *o, const char *path,
                   void *buf, size_t cap, char *err, size_t errcap);

/*
 * The same GET, streamed into the file at `dest`, which is truncated first.
 * `cap` bounds the body. `tick`, when given, hears every arrival as (bytes
 * so far, expected total) -- it is for a progress line, so a caller throttles
 * its own drawing, not this. Returns the body's length, or -1 with the
 * reason in `err` and the file removed.
 */
long mmo_fetch_file(const mmo_fetch_origin *o, const char *path,
                    const char *dest, long cap,
                    void (*tick)(void *ud, long got, long total), void *tickud,
                    char *err, size_t errcap);

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_FETCH_H */
