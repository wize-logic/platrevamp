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
 * this and re-checks everything it starts. See mmo/FEED.md.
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
 * so this file has one story whichever way it was configured. `self_rel` is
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
int mmo_update_run(const char *url, const char *feed_dir,
                   const mmo_rsa_pubkey *key, const char *root,
                   const char *self_rel,
                   void (*note)(void *ud, const char *line),
                   void (*tick)(void *ud, const char *line), void *ud,
                   int *self_updated, char *msg, size_t msgcap);

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_UPDATE_H */
