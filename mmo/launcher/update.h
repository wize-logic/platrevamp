/*
 * update.h — the download half of the feed: fetch what the signature vouches
 * for, and nothing else.
 *
 * The order is the security design. Both feed documents are fetched and
 * verified against the operator's key before either is parsed; every file the
 * feed puts in scope is downloaded into a staging directory and hashed against
 * the signed inventory there; only when every download has proven itself is
 * anything moved into the install. A half-written install is therefore never
 * one the launcher would agree to run — the gate (feed.h) still stands behind
 * this and re-checks everything it starts. See mmo/docs/FEED.md.
 */

#ifndef PLATREVAMP_UPDATE_H
#define PLATREVAMP_UPDATE_H

#include <stddef.h>

#include "feed.h"
#include "launch_plan.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * The public key at `path` (PEM, or bare base64 SPKI), ready to verify with.
 * Returns 0, or -1 with a player-readable line in `msg`.
 */
int mmo_update_load_key(const char *path, mmo_rsa_pubkey *key,
                        char *msg, size_t msgcap);

/*
 * Bring the install at `root` up to what the server at `url` publishes,
 * verifying everything under `key`. The caller resolves both — a
 * launcher.cfg row, or the channel compiled into the build (feed_pin.h) —
 * so this file has one story whichever way it was configured. `ca`, NULL or
 * a PEM file, is the operator's own certificate authority for an https
 * channel the public roots do not cover (launcher.cfg `feed-ca`; fetch.h).
 * `self_rel` is
 * this launcher's own binary as the feed would name it ("" when it lives
 * outside the install): that one is swapped through a rename so the running
 * program keeps its image, and `*self_updated` says it happened. `note`,
 * when given, hears one line per download; `tick`, when given, hears the
 * same line again at every whole percent of a file's bytes — it is what a
 * window redraws on, so a launcher does not look hung under a download.
 *
 * On success the verified feed documents are written into `feed_dir`, so
 * the gate that follows holds the install to what was just fetched. Returns
 * 0 with the outcome in `msg`, or -1 with the reason there.
 */
int mmo_update_run(const char *url, const char *ca, const char *feed_dir,
                   const mmo_rsa_pubkey *key, const char *root,
                   const char *self_rel,
                   void (*note)(void *ud, const char *line),
                   void (*tick)(void *ud, const char *line), void *ud,
                   int *self_updated, char *msg, size_t msgcap);

/*
 * WHAT THE CHANNEL SAYS IS CURRENT, without fetching anything else.
 *
 * The update above is for an install a front door rewrites file by file. An
 * APK is not one: the package installer owns it, so an app that finds itself
 * behind asks this first, and only when the answer is ahead of it fetches
 * the package (mmo_update_fetch_package below) and hands it to the
 * installer. This asks the one question -- what revision does the operator
 * publish -- and answers nothing else.
 *
 * Only `main_feed.txt` and its signature are fetched. update_feed.txt is the
 * inventory of an install this caller does not have, ~100 KB of it, and on a
 * phone that is somebody's data allowance spent on a list of filenames. The
 * ordering that matters is kept: the signature is checked before the document
 * is parsed, under the same key as everything else here.
 *
 * Unlike mmo_update_run this holds no static state, so an app may call it on
 * a worker thread while its front door keeps drawing -- which is the whole
 * point of it, because a fetch that stalls for its 30 seconds must not be a
 * login screen that stalls for 30 seconds.
 *
 * Returns 0 with the published revision in `*revision` and a player-readable
 * line in `msg`, or -1 with the reason there.
 */
int mmo_update_latest_revision(const char *url, const char *ca,
                               const mmo_rsa_pubkey *key,
                               int *revision, char *msg, size_t msgcap);

/*
 * ONE PACKAGE OUT OF THE CHANNEL, PROVEN. The android channel is an install
 * of one file -- the APK, listed in update_feed.txt with its sha256 and size
 * like any other -- and the package installer, not this code, is what puts
 * it in place. So this fetches both documents, verifies both signatures
 * before parsing either, picks the one entry whose name ends in `suffix`
 * (".apk"), streams it into `dest`, and holds the bytes to the signed hash
 * and size. Anything short of that removes `dest` and says why.
 *
 * `tick`, when given, hears every arrival as (bytes so far, expected total),
 * for a progress bar; the caller throttles its own drawing. `*revision` is
 * what main_feed.txt names and `name` the entry's feed name, both for the
 * line a player reads. No static state: the app calls this on a worker
 * thread while its front door keeps drawing.
 *
 * Returns 0 with the package at `dest` and a line in `msg`, or -1 with the
 * reason there.
 */
int mmo_update_fetch_package(const char *url, const char *ca,
                             const mmo_rsa_pubkey *key, const char *suffix,
                             const char *dest,
                             void (*tick)(void *ud, long got, long total),
                             void *ud, int *revision,
                             char *name, size_t namecap,
                             char *msg, size_t msgcap);

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_UPDATE_H */
