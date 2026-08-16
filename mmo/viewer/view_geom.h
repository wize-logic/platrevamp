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
    PLATREVAMP_LAYOUT_WIDE     /* side by side, top screen on the left */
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

struct platrevamp_rect { int x, y, w, h; };

/* Everything the geometry needs to know about how the player set the window up.
 * A struct rather than three arguments because all three travel together. */
struct platrevamp_view_geom {
    int layout;   /* enum platrevamp_view_layout */
    int aspect;   /* enum platrevamp_view_aspect */
    int integer;  /* scale by whole source pixels only */
};

/*
 * Fit src into win preserving proportions, centred; integer mode snaps to whole
 * multiples once the window is at least source-sized.
 */
struct platrevamp_rect platrevamp_view_fit(int src_w, int src_h, int win_w, int win_h,
                                     int integer, int aspect);

/*
 * The composed picture's size in source pixels. `src_w`/`src_h` are what the
 * game published this frame — 256x192 natively, wider when it is rendering a
 * wider field of view, both multiplied when it is rendering at a higher
 * internal resolution — so the window's proportions follow the picture rather
 * than a constant. `sec` is the smart layout's secondary screen as a percentage
 * of the main one; the other two layouts ignore it.
 */
void platrevamp_view_composed_wh(int layout, int src_w, int src_h, int sec,
                              int *cw, int *ch);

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
 * A wide frame carries the same 256-column panel with margins beside it, and the
 * panel is the only part a stylus can reach: the hardware's touch coordinates
 * are 8 bits over a 256-pixel screen, so a margin is off the digitizer in the
 * same way the letterbox is. The pen lifts there too.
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

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_VIEW_GEOM_H */
