/*
 * view_ui_chat.h — the chat box, the UI layer's first element.
 *
 * The log and the compose row, bottom-left over whatever the window is
 * showing. It reads the hud page's snapshot and answers with the same
 * command ring the panel uses (compose, scroll), so the guest keeps owning
 * the session while the window owns the pixels — and unlike the panel it
 * does not care what the guest's second screen is: it is up in a battle, in
 * a menu, in every layout, because a player being talked to is being talked
 * to all the time.
 */

#ifndef PLATREVAMP_VIEW_UI_CHAT_H
#define PLATREVAMP_VIEW_UI_CHAT_H

#include "view_hud.h"
#include "view_ui_draw.h"

#ifdef __cplusplus
extern "C" {
#endif

struct view_ui_chat {
    struct view_hud *hud; /* the page: snapshot in, commands out */
    int scroll;           /* wrapped rows up from the tail */
    int alpha;
    int faded;            /* the ramp has run at least once */
};

void view_ui_chat_init(struct view_ui_chat *c, struct view_hud *hud);

/* The element, ready for view_ui_layer_add. */
struct view_ui_element view_ui_chat_element(struct view_ui_chat *c);

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_VIEW_UI_CHAT_H */
