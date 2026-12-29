/*
 * ds_screen.h -- what the DS's display would show, as an own_scene screen.
 *
 * Reads the display registers and video memory the game has filled in. It is
 * how the renderer is held to real frames today (ds_check.c), and the 3D view
 * is how field and battle scenes get theirs until phase 5 draws it.
 */
#ifndef DS_SCREEN_H
#define DS_SCREEN_H

#include <nitro.h>

#include "own_scene.h"

/* The 3D view of the frame just drawn, with the see-through of each pixel. */
const struct own_picture *ds_view3d(void);

/*
 * Fills in `screen`. NULL when that is all of it, or the name of something the
 * screen uses that a scene has no word for yet.
 */
const char *ds_screen_read(enum own_screen_id id, struct own_screen *screen);

/*
 * NULL when game_scene() can say everything the screen shows now, or the name
 * of what it cannot. Sprites count as that until phase 2 is done with them.
 */
const char *ds_screen_unsaid(enum own_screen_id id);

/*
 * A clip window's edges, from its two registers. The same edge twice is no
 * window, and an edge of 0 on the right or below is the screen's own.
 */
const char *ds_clip_edges(u16 x, u16 y, struct own_clip *clip);

#endif /* DS_SCREEN_H */
