/*
 * view_ui_gtl.h — retail's Global Trade Link window (the "broker").
 *
 * The one frame in the family with its own module: six tabs, sortable
 * tables, an advanced search, a create-listing form, claims and reprices
 * and a trade log — the layout is 31914's broker (f/xX0, f/ww1, f/fY1,
 * broker.xml), rebuilt over the .hud page instead of retail's packet layer.
 * Every verb goes to the guest as PLATREVAMP_HUD_CMD_GTL with its wide
 * arguments in the page's cmd_gtl slot; every table draws from snap.gtl,
 * which the guest refreshes as the shelf answers.
 *
 * view_ui_wins.c owns the frame itself (z-order, dragging, the close
 * button); this module owns everything inside the body.
 */

#ifndef PLATREVAMP_VIEW_UI_GTL_H
#define PLATREVAMP_VIEW_UI_GTL_H

#include "view_hud.h"
#include "view_ui_draw.h"
#include "view_ui_game.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The window was just raised: reset to the first tab and ask for its page. */
void view_ui_gtl_open(struct view_hud *hud);

/* Draw the body (everything under the title band) into frame layout L. */
void view_ui_gtl_draw(SDL_Renderer *ren, struct view_ui_gpu *g,
                      const struct view_ui_frame_layout *L,
                      struct view_hud *hud, int mx, int my);

/* Offer the body an event. Nonzero: consumed. */
int view_ui_gtl_event(const SDL_Event *ev,
                      const struct view_ui_frame_layout *L,
                      struct view_hud *hud);

/* Nonzero while one of the broker's text fields owns the keyboard. */
int view_ui_gtl_typing(void);

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_VIEW_UI_GTL_H */
