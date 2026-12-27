/*
 * own_render.h -- draws an own_scene screen into a picture, in software.
 */
#ifndef OWN_RENDER_H
#define OWN_RENDER_H

#include "own_scene.h"

/*
 * Draws rows [first, last) of a screen that own_screen_problem() finds nothing
 * wrong with. `out` is the whole picture, width x height, and gets solid
 * colours. No row depends on another, so threads can share a screen by rows.
 */
void own_render_rows(const struct own_screen *screen, int first, int last, own_color *out);

static inline void own_render(const struct own_screen *screen, own_color *out)
{
    own_render_rows(screen, 0, screen->height, out);
}

#endif /* OWN_RENDER_H */
