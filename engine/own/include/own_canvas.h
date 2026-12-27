/*
 * own_canvas.h -- drawing into a sheet of 8x8 tiles as if it were a picture.
 *
 * The game's windows and icons are kept this way: a pixel is a palette index,
 * in 4 bits or 8, and tile after tile runs across and then down. Anything that
 * reaches past an edge is cut off there.
 */
#ifndef OWN_CANVAS_H
#define OWN_CANVAS_H

#include <stdbool.h>
#include <stdint.h>

struct own_canvas {
    uint8_t *pixels;
    int width, height; /* in pixels; a last tile may be partly used */
    int across;        /* tiles from one row of them to the next */
    bool deep;         /* 8 bits a pixel, not 4 */
};

int own_canvas_get(const struct own_canvas *c, int x, int y);
void own_canvas_put(const struct own_canvas *c, int x, int y, int index);

void own_canvas_fill(const struct own_canvas *c, int x, int y, int width, int height, int index);

/* Copies a rectangle of `from`, but not its pixels of index `clear`. */
#define OWN_NO_CLEAR (-1)
void own_canvas_copy(const struct own_canvas *c, int x, int y, const struct own_canvas *from, int from_x, int from_y,
    int width, int height, int clear);

/* Moves everything down, or up when `rows` is negative, and fills the rows
 * left behind. */
void own_canvas_scroll(const struct own_canvas *c, int rows, int index);

#endif /* OWN_CANVAS_H */
