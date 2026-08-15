/*
 * view_font.h — enough letters to say what went wrong, in the window.
 *
 * The channel names one failure explicitly: a page whose version is not ours
 * must be refused rather than drawn, because every field moved and the picture
 * would be skewed rather than absent. Refusing on stderr is refusing where
 * nobody is looking — a player launches a window, so the window is where it has
 * to be said. That means drawing text before any asset has been loaded, which
 * means the letters live here, in the program.
 *
 * Five by seven, uppercase, no dependencies: this draws into a plain RGB buffer,
 * so it needs neither SDL nor a font file and is checkable without a screen.
 */

#ifndef PLATREVAMP_VIEW_FONT_H
#define PLATREVAMP_VIEW_FONT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PLATREVAMP_FONT_W 5
#define PLATREVAMP_FONT_H 7

/* The width in pixels `text` will occupy at `scale`, including the one-pixel
 * gap between glyphs but not after the last one. */
int platrevamp_font_width(const char *text, int scale);

/*
 * Draw `text` into an RGB buffer of `w` x `h` words at (x, y), scaled by
 * `scale` and in `colour` (0x00RRGGBB). Lowercase is drawn as uppercase and an
 * unknown character as a filled box, so a message is never silently blank.
 * Clipped, so a caller may pass coordinates the buffer does not hold.
 */
void platrevamp_font_draw(uint32_t *px, int w, int h, int x, int y,
                       const char *text, int scale, uint32_t colour);

/* The same, centred on `cx` — what every message here actually wants. */
void platrevamp_font_draw_centred(uint32_t *px, int w, int h, int cx, int y,
                               const char *text, int scale, uint32_t colour);

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_VIEW_FONT_H */
