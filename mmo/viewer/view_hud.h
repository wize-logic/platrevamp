/*
 * view_hud.h — the window's end of the host-drawn second screen.
 *
 * The game says what the lower screen is, and the six apps' records, on
 * "<channel>.hud" (include/hud_channel.h). This attaches to that page, turns
 * the snapshot into a raster the window can present, and sends the command
 * ring the other way. SDL-free on purpose: the page, the layout fractions and
 * the raster are checked from the -m32 suite, the same split view_geom.c and
 * view_status.c are built on.
 *
 * A run with no page is the common case — headless, a screenshot pin, a
 * window that opened before the game had a session — and it draws nothing,
 * so the fill layout keeps presenting guest pixels.
 */

#ifndef PLATREVAMP_VIEW_HUD_H
#define PLATREVAMP_VIEW_HUD_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "hud_channel.h"
#include "platform.h"

#ifdef __cplusplus
extern "C" {
#endif

struct view_hud {
    struct platrevamp_hud_shm *page;
    mmo_shm  page_mem;
    int      any;
    int      have_font;
    int      folded;
    int      scroll;
    int      compose;
    int      dump;
    struct platrevamp_hud_snap snap;
    struct platrevamp_hud_font font;
};

#define VIEW_HUD_PAD 8

struct view_hud_layout {
    int pad;
    int tab_h;
    int footer_h;
    int body_y;
    int body_h;
    int tab_w;
    int text_px; /* window pixels; tracks the panel, not the DS screen */
};

struct view_hud_draw {
    const struct platrevamp_hud_snap *snap;
    const struct platrevamp_hud_font *font;
    int scroll;
    int compose;
};

void view_hud_init(struct view_hud *h);
void view_hud_attach(struct view_hud *h, const char *channel);
void view_hud_close(struct view_hud *h);

/* Re-read the snapshot. Returns nonzero when it moved. */
int view_hud_poll(struct view_hud *h);

void view_hud_push(struct view_hud *h, uint32_t kind, int32_t arg);
void view_hud_dump(const struct view_hud *h, FILE *out);

void view_hud_layout(int w, int h, struct view_hud_layout *out);

/* Tab index 0..5, or -1 when (x,y) is not in the rail. */
int view_hud_hit_tab(const struct view_hud_layout *L, int w, int x, int y);

/* Paint the panel into an ARGB8888 buffer of w x h. Transparent (0) outside
 * the rounded ground. */
void view_hud_raster(uint32_t *px, int w, int h, const struct view_hud_draw *d);

/* A nameplate's box, in the pixels it will be drawn with: the ROM font's width
 * for the name plus the border the guest paint used. VIEW_HUD_PLATE_H is that
 * paint's own box height (platrevamp_label.c), one native row per scale step. */
#define VIEW_HUD_PLATE_H 14

int view_hud_plate_size(const struct platrevamp_hud_font *font, const char *name,
                        int scale, int *w, int *h);

/* Raster one plate into an ARGB buffer of cap_w x cap_h. Returns 0 when the
 * name is empty or the box does not fit, in which case nothing is written. */
int view_hud_plate_raster(uint32_t *px, int cap_w, int cap_h,
                          const struct platrevamp_hud_font *font,
                          const char *name, int scale, int *out_w, int *out_h);

/* One chat row as the panel prints it. No brackets: the ROM font has none,
 * and "[NOTICE]" draws as "?NOTICE?". */
void view_hud_format_chat(const struct platrevamp_hud_chat *c, char *dst, size_t cap);

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_VIEW_HUD_H */
