#include "own_canvas.h"

#include <stddef.h>

#include "own_scene.h"

/* The pixel's place, counted in pixels from the start of the sheet. */
static size_t place(const struct own_canvas *c, int x, int y)
{
    size_t tile = (size_t)(y / OWN_TILE_SIZE) * c->across + x / OWN_TILE_SIZE;

    return tile * OWN_TILE_BYTES + y % OWN_TILE_SIZE * OWN_TILE_SIZE + x % OWN_TILE_SIZE;
}

int own_canvas_get(const struct own_canvas *c, int x, int y)
{
    size_t at = place(c, x, y);

    return c->deep ? c->pixels[at] : c->pixels[at / 2] >> (at % 2 * 4) & 15;
}

void own_canvas_put(const struct own_canvas *c, int x, int y, int index)
{
    size_t at = place(c, x, y);

    if (c->deep) {
        c->pixels[at] = index;
    } else {
        int shift = at % 2 * 4;

        c->pixels[at / 2] = (c->pixels[at / 2] & ~(15 << shift)) | (index & 15) << shift;
    }
}

static int smaller(int a, int b)
{
    return a < b ? a : b;
}

void own_canvas_fill(const struct own_canvas *c, int x, int y, int width, int height, int index)
{
    int right = smaller(x + width, c->width), bottom = smaller(y + height, c->height);

    for (int py = y < 0 ? 0 : y; py < bottom; py++) {
        for (int px = x < 0 ? 0 : x; px < right; px++) {
            own_canvas_put(c, px, py, index);
        }
    }
}

void own_canvas_copy(const struct own_canvas *c, int x, int y, const struct own_canvas *from, int from_x, int from_y,
    int width, int height, int clear)
{
    for (int dy = 0; dy < height; dy++) {
        for (int dx = 0; dx < width; dx++) {
            int tx = x + dx, ty = y + dy, fx = from_x + dx, fy = from_y + dy;

            if (tx < 0 || ty < 0 || tx >= c->width || ty >= c->height || fx < 0 || fy < 0 || fx >= from->width
                || fy >= from->height) {
                continue;
            }

            int index = own_canvas_get(from, fx, fy);

            if (index != clear) {
                own_canvas_put(c, tx, ty, index);
            }
        }
    }
}

void own_canvas_scroll(const struct own_canvas *c, int rows, int index)
{
    /* From the end it moves toward, so that nothing is read after it is
     * written over. */
    for (int i = 0; i < c->height; i++) {
        int y = rows > 0 ? c->height - 1 - i : i;
        int from = y - rows;

        for (int x = 0; x < c->width; x++) {
            own_canvas_put(c, x, y, from < 0 || from >= c->height ? index : own_canvas_get(c, x, from));
        }
    }
}
