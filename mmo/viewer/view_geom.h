/*
 * view_geom.h — where the two screens land in the window, and how their pixels
 * are enlarged. No SDL, no shared page: integers in, rectangles out.
 *
 * Split out from the window itself on purpose. This is the part with an oracle:
 * the base engine's viewer carries the same properties as a selftest it can be
 * run against today, so every function here is checked from the -m32 suite
 * (tests/view_geom_test.c) rather than looked at on screen. A rectangle that is
 * a pixel out is invisible until someone notices the picture is not square.
 *
 * Derived from the base engine's pc/sdl/pcview.c (GPLv3) — the layout rules,
 * the pen inversion and the EPX/AdvMAME scalers, carried as code rather than
 * re-derived, then made ours: our names, our types, and a rectangle of our own
 * so the geometry never has to know what a window is.
 *
 * origin: engine | platrevamp_view_upscale — layout rules, pen inversion and the
 * EPX/AdvMAME scalers from pc/sdl/pcview.c; see ORIGINS.md
 */

#ifndef PLATREVAMP_VIEW_GEOM_H
#define PLATREVAMP_VIEW_GEOM_H

#include <stdint.h>

#include "view_channel.h"

#ifdef __cplusplus
extern "C" {
#endif

enum platrevamp_view_layout {
    PLATREVAMP_LAYOUT_SMART,   /* the game large, the touch screen beside it and
                             * growing to match when the game asks for the pen */
    PLATREVAMP_LAYOUT_STACKED, /* the console's own: top screen above the touch one */
    PLATREVAMP_LAYOUT_WIDE,    /* side by side, top screen on the left */
    PLATREVAMP_LAYOUT_FILL     /* poketch: a 3:2 overlay on the world; anything
                             * else: the two screens sit apart, world left */
};

enum platrevamp_view_aspect {
    PLATREVAMP_ASPECT_NATIVE,  /* the DS's own proportions, letterboxed */
    PLATREVAMP_ASPECT_STRETCH  /* fill the window, proportions be damned */
};

enum platrevamp_view_filter {
    PLATREVAMP_FILTER_NEAREST,
    PLATREVAMP_FILTER_LINEAR,
    PLATREVAMP_FILTER_SCALE2X
};

/*
 * The smart layout's two sizes and the ramp between them, as a percentage of
 * the main screen. At rest the touch screen is half the height of the game, big
 * enough to read and small enough that the game is what the window is showing;
 * while the game is asking for the pen the two become equal, so a menu is as
 * readable as what it is a menu for.
 *
 * They never SWAP: in a battle the top screen is the fight and the bottom is the
 * menu, and making the menu the large one would be the wrong way round. The ramp
 * is per presented frame, so the change reads as the window making room.
 */
#define PLATREVAMP_VIEW_SEC_MIN  50
#define PLATREVAMP_VIEW_SEC_MAX 100
#define PLATREVAMP_VIEW_SEC_STEP  4

/*
 * Fill, two placements. The poketch overlay is 3:2 in the bottom-right, height
 * the geometric mean of the window height and OVER_REF. Everything else — bag,
 * battle, lobby — is a full-height band to the right of the world, width the
 * geometric mean of the window width and SEC_REF. Both grow forever while their
 * share shrinks, never below the DS's own 256x192, never past half the window.
 */
#define PLATREVAMP_VIEW_SEC_REF    120
#define PLATREVAMP_VIEW_OVER_REF    64
#define PLATREVAMP_VIEW_SEC_MIN_PX 192

#define PLATREVAMP_VIEW_SCALE_AUTO 0

struct platrevamp_rect { int x, y, w, h; };

/* Everything the geometry needs to know about how the player set the window up.
 * A struct rather than three arguments because all three travel together. */
struct platrevamp_view_geom {
    int layout;   /* enum platrevamp_view_layout */
    int aspect;   /* enum platrevamp_view_aspect */
    int integer;  /* scale by whole source pixels only */
    int overlay;  /* fill: 1 poketch over the world, 0 screens apart */
    /*
     * The game has handed the player the two screens the other way round: the
     * WORLD is on the touch screen and the other screen is a map of it. The
     * Underground is the one place that happens (the status page says so; the
     * frame page's upper_engine cannot, because the trainer case swaps those
     * LCDs too). The layouts whose two rects mean "the one you play in" and
     * "the one beside it" -- fill and smart -- put them the other way round
     * for that stretch, and the panel moves to the far side so it is not where
     * the poketch was a moment ago. Stacked and wide are the console's own
     * arrangement and are left alone: their rects mean up and down.
     */
    int swapped;
    /*
     * The window is drawing no second screen at all: the guest's lower screen
     * is the Poketch and this window does not draw one. A pen aimed at a rect
     * nothing is drawn in is a click on the window's ground, so the touch map
     * refuses it -- but only when the pen's own rect is the one being left
     * out. Swapped, the pen goes to the BIG rect, which is always drawn, and
     * refusing there took every tap in the Underground with it.
     */
    int hide_second;
    /*
     * The two screens have a window each, one on each of a handheld's panels.
     * Both rects are then the whole of their own window, which is the same
     * rect because the panels are the same size, and a pen is aimed at the
     * touch screen's window by being an event at all.
     */
    int apart;
};

/* Whether this geometry hands the large rect to the touch screen. */
static inline int platrevamp_view_swaps_screens(const struct platrevamp_view_geom *g)
{
    return g != 0 && g->swapped
        && (g->layout == PLATREVAMP_LAYOUT_FILL
            || g->layout == PLATREVAMP_LAYOUT_SMART);
}

/*
 * Fit src into win preserving proportions, centred; integer mode snaps to whole
 * multiples once the window is at least source-sized.
 */
struct platrevamp_rect platrevamp_view_fit(int src_w, int src_h, int win_w, int win_h,
                                     int integer, int aspect);

/*
 * The composed picture's size in source pixels. The window is sized for the
 * 256x192 panel (multiplied when the game is at a higher internal resolution),
 * not for extra published columns: those are 3D-or-black and do not take
 * layout space. `src_w`/`src_h` are still what the game published this frame
 * — they name the internal-resolution multiple via `src_h`. `sec` is the
 * smart layout's secondary screen as a percentage of the main one; the other
 * two layouts ignore it.
 */
void platrevamp_view_composed_wh(int layout, int src_w, int src_h, int sec,
                              int *cw, int *ch);

/*
 * The largest 16:9 size from the default-window table that fits in 90 % of
 * the display's usable bounds. Floor 856x480. `usable_w`/`usable_h` are
 * `SDL_GetDisplayUsableBounds`, not the current window.
 */
void platrevamp_view_auto_wh(int usable_w, int usable_h, int *w, int *h);

/*
 * The fill overlay (poketch): 3:2, bottom-right. `sec` 50 is rest, 100 is
 * the pen-wanted size.
 */
void platrevamp_view_fill_panel(int win_w, int win_h, int sec,
                             struct platrevamp_rect *panel);

/*
 * The fill split (bag, battle, lobby): a full-height band on the right.
 * Same `sec` ramp as the overlay.
 */
void platrevamp_view_fill_split(int win_w, int win_h, int sec,
                             struct platrevamp_rect *panel);

/*
 * The guest's 256x192 picture, inset 4:3 and centred inside the fill panel.
 */
void platrevamp_view_fill_guest(const struct platrevamp_rect *panel,
                             struct platrevamp_rect *guest);

/*
 * The rectangle inside a published frame that is the 256-column panel, in
 * the upscaled texture's pixels (`rs` is the render scale). Extra columns
 * sit to either side and are not presented; the window scales this rectangle
 * for the lower screen, and for the top screen of every layout except fill.
 */
void platrevamp_view_panel_src(int src_w, int src_h, int rs,
                            struct platrevamp_rect *src);

/*
 * Both screens' rectangles for a window of win_w x win_h. dst[0] is the top
 * screen, dst[1] the touch screen. Splitting the fitted rectangle rather than
 * fitting each screen separately keeps the pair glued at every window size,
 * including odd ones: the remainder pixel goes to the second screen and never
 * to a gap between them. Returns the fitted rectangle the two were cut from.
 */
struct platrevamp_rect platrevamp_view_screen_rects(const struct platrevamp_view_geom *g,
                                              int src_w, int src_h, int sec,
                                              int win_w, int win_h,
                                              struct platrevamp_rect dst[2]);

/*
 * The pointer, inverted through the same layout: window coordinates to a
 * touch-screen pixel, or -1 when the pointer is not on the panel. The pen LIFTS
 * off the edge of the lower screen rather than dragging along it — the upper
 * screen has no panel on it and neither does the letterbox.
 *
 * A wide frame still publishes extra columns, but the window presents only
 * the 256-column panel, so the dest rectangle *is* the panel. The pen over
 * that rectangle maps 0..255; the letterbox has no panel on it.
 */
int platrevamp_view_window_to_touch(const struct platrevamp_view_geom *g,
                                 int src_w, int src_h, int sec,
                                 int win_w, int win_h,
                                 int mx, int my, int *tx, int *ty);

/* The enhancement scalers. Each writes w*f x h*f pixels; none of them ever
 * writes a colour the source does not already hold. */
void platrevamp_view_replicate(const uint32_t *s, int w, int h, uint32_t *d, int f);
void platrevamp_view_scale2x(const uint32_t *s, int w, int h, uint32_t *d);
void platrevamp_view_scale3x(const uint32_t *s, int w, int h, uint32_t *d);

/* src (w x h) into dst (w*rs x h*rs); `mid` is scratch for rs==4 with scale2x
 * and may be NULL otherwise. rs==1 is a copy, so every caller can texture from
 * dst without a second path. */
void platrevamp_view_upscale(const uint32_t *src, int w, int h,
                          uint32_t *dst, uint32_t *mid, int rs, int filter);

/*
 * Clock-pace for one present when the renderer has no vsync, in whole
 * milliseconds. 16+17+17 = 50 ms per 3 presents = 1000 ms per 60 = 60.000 Hz,
 * matching the engine pacer's 16_666_667 ns rather than the console's
 * 59.8261 Hz (SDL_Delay cannot hit that) and rather than 16+1/3 ms (61.22 Hz,
 * which is what "add a millisecond every third frame" actually does).
 *
 * The game still ticks once per VBlank. This only spaces the window's
 * presents of the last published frame.
 */
static inline unsigned platrevamp_view_pace_ms(unsigned tick)
{
    return (tick % 3u == 0u) ? 16u : 17u;
}

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_VIEW_GEOM_H */
