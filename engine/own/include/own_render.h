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

/* What lies behind one layer at a pixel. */
struct own_behind {
    bool on_top; /* where the layer has a pixel here, nothing covers it */
    bool blends; /* the view's own word on that */
    /* The two nearest pixels behind it and the OWN_SHOW_ bits they are from,
     * the backdrop last; 0 for one that is not there. */
    own_color color[2];
    uint32_t from[2];
};

/*
 * The same, and fills in what is behind `layer` as well, for one that will be
 * drawn again more finely than the screen: the sharp 3D view.
 */
void own_render_rows_behind(const struct own_screen *screen, int first, int last, own_color *out, int layer,
    struct own_behind *behind);

static inline void own_render(const struct own_screen *screen, own_color *out)
{
    own_render_rows(screen, 0, screen->height, out);
}

#endif /* OWN_RENDER_H */
