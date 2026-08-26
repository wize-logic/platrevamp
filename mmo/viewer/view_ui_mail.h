/*
 * view_ui_mail.h — retail's Mail window.
 *
 * The mailbox is a frame on the window's own UI layer, the way retail draws
 * it (f/kW0 the box, f/rQ0 the screen around it): two tabs, a ten-row table,
 * a pager, the letter under it, and a Recipient / Subject / Body form to
 * send one. Retail's own strings throughout (5827..5848), retail's own page
 * size (f/rV0 is a Cp0(10, 8): ten rows, eight page buttons), and retail's
 * own answer sentences (string 5800 + result code).
 *
 * Every verb goes to the guest as PLATREVAMP_HUD_CMD_MAIL; a compose's three
 * strings ride the page's cmd_mail slot. Every row draws from snap.mail,
 * which the guest refreshes as the server answers. The window never invents
 * a letter.
 *
 * The engine's own mail app is still the stationery screen, and the letter
 * view offers it: it is a thing the game draws and this layer does not.
 *
 * view_ui_wins.c owns the frame itself (z-order, dragging, the close
 * button); this module owns everything inside the body.
 */

#ifndef PLATREVAMP_VIEW_UI_MAIL_H
#define PLATREVAMP_VIEW_UI_MAIL_H

#include "view_hud.h"
#include "view_ui_draw.h"
#include "view_ui_game.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The window was just raised: back to the inbox, and ask for its first page. */
void view_ui_mail_open(struct view_hud *hud);

/* Draw the body (everything under the title band) into frame layout L. */
void view_ui_mail_draw(SDL_Renderer *ren, struct view_ui_gpu *g,
                       const struct view_ui_frame_layout *L,
                       struct view_hud *hud, int mx, int my);

/* Offer the body an event. Nonzero: consumed. */
int view_ui_mail_event(const SDL_Event *ev,
                       const struct view_ui_frame_layout *L,
                       struct view_hud *hud);

/* Nonzero while one of the mail form's text fields owns the keyboard. */
int view_ui_mail_typing(void);

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_VIEW_UI_MAIL_H */
