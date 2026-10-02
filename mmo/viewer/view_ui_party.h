/*
 * view_ui_party.h — the party strip, on the window's own UI layer.
 *
 * Retail hangs it off the right edge of the window, vertically centred
 * (f/NA0 places f/Qc at width - w, height / 2 - h / 2), and it is up the
 * whole time you are walking: six slots, each a name, a level and an HP bar
 * whose colour is the fraction (party.xml green above half, orange above a
 * fifth, red below, purple fainted). Everything it draws is already on the
 * `.hud` page; the maximum HP the bar needs is the engine's own
 * MON_DATA_MAX_HP, published by the guest because the wire does not carry
 * one.
 *
 * Geometry is view_ui_game.c's and the suite holds it; this file is the
 * pixels. mmo/docs/UI.md is the guide.
 */

#ifndef PLATREVAMP_VIEW_UI_PARTY_H
#define PLATREVAMP_VIEW_UI_PARTY_H

#include "view_hud.h"
#include "view_ui_draw.h"
#include "view_ui_game.h"

#ifdef __cplusplus
extern "C" {
#endif

struct view_ui_party {
    struct view_hud *hud;
    int alpha;
    int faded;
    int hidden;     /* the player folded it away */
    /* A slot being dragged onto another, retail's reorder gesture. Armed on
     * the press, a drag once the pointer has moved a few pixels; a release
     * that never became one is the click that opens the summary. */
    int press_slot; /* -1: nothing armed */
    int press_x, press_y;
    int press_off_x, press_off_y; /* the grab point inside the slot */
    int dragging;
};

void view_ui_party_init(struct view_ui_party *p, struct view_hud *hud);

struct view_ui_element view_ui_party_element(struct view_ui_party *p);

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_VIEW_UI_PARTY_H */
