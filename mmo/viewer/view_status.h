/*
 * view_status.h — the window's end of the session-state page.
 *
 * The game says where its session stands on "<channel>.status"
 * (include/status_channel.h); this attaches to it and turns it into the one
 * line a player is shown over the picture. Everything here is SDL-free — the
 * page, the policy about when a banner is worth drawing, and the words — so
 * what the window says can be checked without a window, the same split
 * view_geom.c is built on.
 *
 * A game with no session publishes no page, and that is the common case rather
 * than an error: the port has always been playable with no server. So "no page"
 * draws nothing at all, and the window looks exactly as it did.
 */

#ifndef PLATREVAMP_VIEW_STATUS_H
#define PLATREVAMP_VIEW_STATUS_H

#include <stddef.h>
#include <stdint.h>

#include "platform.h"
#include "status_channel.h"

#ifdef __cplusplus
extern "C" {
#endif

struct view_status {
    const struct platrevamp_status_shm *page;
    mmo_shm  page_mem;
    int      any;              /* a state has been read at least once */
    uint32_t state, flags, gen;
    char     reason[PLATREVAMP_STATUS_REASON];
};

/* Nothing attached, nothing read. */
void view_status_init(struct view_status *st);

/*
 * One attempt to attach, named after the frame channel. Cheap and safe to call
 * every frame until it succeeds: the game may not have started its session yet
 * when the window opens, and a session that starts a minute in is still worth
 * reporting.
 */
void view_status_attach(struct view_status *st, const char *channel);

void view_status_close(struct view_status *st);

/* Re-read the page. Returns nonzero when the state moved. */
int view_status_poll(struct view_status *st);

/* How long a state that arrived somewhere good stays on screen before the
 * window gets out of the way. Long enough to read four words. */
#define PLATREVAMP_VIEW_STATUS_SETTLED_MS 2500u

/*
 * What to draw over the picture, if anything. Returns 0 when the window should
 * stay out of the way — no session in this run, or a session that got where it
 * was going and said so long enough ago, which is every frame of a normal game
 * and is not news. `ms_since_change` is how long the current state has been the
 * current state, which the caller has a clock for and this does not.
 *
 * `line` gets the caption; `detail` gets the server's own words, or "" when
 * there are none. `colour` is 0x00RRGGBB.
 */
int view_status_banner(const struct view_status *st, unsigned ms_since_change,
                       char *line, size_t line_cap,
                       char *detail, size_t detail_cap, uint32_t *colour);

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_VIEW_STATUS_H */
