/*
 * view_ui_skin.h, this client's own art for the UI layer: painted, not read.
 *
 * The region table in view_ui_theme.c says where every surface sits on a
 * sheet and how it is cut. That is measurement, and it is ours to ship. The
 * PNGs it was measured against are retail's and are not. So this file paints
 * OUR art into the same sheet layout: same sizes, same cells, same splits,
 * same tints, different pixels. view_ui_theme_cells then slices it exactly as
 * it slices an extracted client's, and every element, every window and every
 * test goes through one path whether or not a player owns the other art.
 *
 * That makes the themed look the DEFAULT, on every platform, with nothing to
 * install: an Android package with an empty external directory, a headless
 * pin, a fresh download and a developer's play.sh all draw the same window.
 * `--theme DIR` still wins where it is given, so a player who points at their
 * own extracted client gets retail's pixels over retail's geometry.
 *
 * SDL-free like the rest of the layout: this is arithmetic over an RGBA
 * buffer, held by the -m32 suite (tests/view_ui_test.c). view_ui_draw.c only
 * uploads what comes out.
 */

#ifndef PLATREVAMP_VIEW_UI_SKIN_H
#define PLATREVAMP_VIEW_UI_SKIN_H

#include "view_ui_theme.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Fill `t` with our own art for every surface the region table names, on
 * sheets the size the table was measured against. Nonzero and `ready` on
 * success; nothing is left allocated on failure. The caller frees it with
 * view_ui_theme_free, the same as a theme that came off disk.
 */
int view_ui_skin_make(struct view_ui_theme *t);

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_VIEW_UI_SKIN_H */
