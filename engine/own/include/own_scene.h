/*
 * own_scene.h -- everything a frame's 2D picture is made of.
 *
 * Two screens, each of any size, and each a stack of layers over one backdrop
 * colour. Plain data: whoever builds a scene fills it in, and the renderer only
 * reads it. The scene owns none of the memory it points to, which has to stay
 * put until the frame is drawn.
 *
 * Built to hold what the game's screens use (mmo/docs/OWN_ENGINE.md, phase 1),
 * without saying how a DS would do it. Sprites join in phase 2.
 */
#ifndef OWN_SCENE_H
#define OWN_SCENE_H

#include <stdbool.h>
#include <stdint.h>

/* 0xAARRGGBB. Alpha matters only in a picture layer: 0 is see-through, 255 is
 * solid, and own_layer.mixes_over says what becomes of the rest. */
typedef uint32_t own_color;

#define OWN_TILE_SIZE 8                              /* pixels each way */
#define OWN_TILE_BYTES (OWN_TILE_SIZE * OWN_TILE_SIZE)

/* Tiles, one after another, a byte a pixel, rows from the top. Colour 0 of a
 * tile is see-through. */
struct own_sheet {
    int tiles;
    const uint8_t *pixels;
};

struct own_cell {
    uint16_t tile;
    uint8_t palette; /* which run of own_layer.palette_size colours */
    bool flip_x, flip_y;
};

/* Cells in rows from the top. */
struct own_map {
    int cols, rows;
    const struct own_cell *cells;
};

struct own_palette {
    int colors;
    const own_color *color;
};

struct own_picture {
    int width, height;
    const own_color *pixels;
};

/* 256 is one whole pixel, or a scale of one. */
#define OWN_ONE 256

/* Which point of the layer a point of the screen shows:
 *     x = x0 + xx * screen x + xy * screen y
 *     y = y0 + yx * screen x + yy * screen y
 * all in 1/OWN_ONE. Shrinking the layer is a number above one. */
struct own_transform {
    int32_t x0, y0;
    int32_t xx, xy, yx, yy;
};

enum own_layer_kind {
    OWN_LAYER_EMPTY,
    OWN_LAYER_TILES,
    OWN_LAYER_PICTURE, /* a finished picture: the 3D view, or a full-screen image */
};

struct own_layer {
    enum own_layer_kind kind;
    int priority; /* 0 is nearest; between equals, the lower-numbered layer */

    /* OWN_LAYER_TILES */
    const struct own_sheet *sheet;
    const struct own_map *map;
    const struct own_palette *palette;
    int palette_size; /* 16 or 256 */

    /* OWN_LAYER_PICTURE */
    const struct own_picture *picture;
    /* OWN_SHOW_ bits: what its pixels blend into, by their own alpha and in
     * place of the screen's blend. Over anything else they are solid. */
    uint32_t mixes_over;

    /* Where the layer sits: scrolled, or by `transform` when that is not NULL. */
    int scroll_x, scroll_y; /* the layer's point at the screen's top left */
    const struct own_transform *transform;
    bool wraps; /* repeats past its edges, where it is otherwise see-through */

    /* Shown in blocks this many pixels wide and high; 0 and 1 are both plain. */
    int mosaic_x, mosaic_y;
};

#define OWN_LAYERS 4

/* What can be shown, blended or clipped: one bit each. */
enum {
    OWN_SHOW_LAYER0 = 1 << 0,
    OWN_SHOW_LAYER1 = 1 << 1,
    OWN_SHOW_LAYER2 = 1 << 2,
    OWN_SHOW_LAYER3 = 1 << 3,
    OWN_SHOW_SPRITES = 1 << 4,
    OWN_SHOW_ALL = (1 << 5) - 1,
    OWN_SHOW_BACKDROP = 1 << 5, /* in a blend only: a clip cannot hide it */
};

/* Strengths are in sixteenths. Brightness is finer, so that a slow fade has no
 * steps to see. */
#define OWN_FULL 16
#define OWN_BRIGHTEST (OWN_FULL * 128)

enum own_blend_mode {
    OWN_BLEND_NONE,
    OWN_BLEND_MIX,     /* `top` over `under`: top_amount of one and under_amount
                        * of the other, added, where the two touch */
    OWN_BLEND_LIGHTEN, /* `top` moved top_amount of the way to white */
    OWN_BLEND_DARKEN,  /* ... or to black */
};

struct own_blend {
    enum own_blend_mode mode;
    uint32_t top, under; /* OWN_SHOW_ bits */
    int top_amount, under_amount;
};

/* What may appear in one part of the screen. */
struct own_view {
    uint32_t shows; /* OWN_SHOW_ bits */
    bool blends;
};

/* A rectangle, right and bottom not included, with a view of its own. */
struct own_clip {
    bool on;
    int left, top, right, bottom;
    struct own_view inside;
};

#define OWN_CLIPS 2

/* What one row of a screen can have of its own, in place of the screen's. */
struct own_row {
    struct own_place {
        int scroll_x, scroll_y;
        struct own_transform transform; /* for a layer that has one */
    } places[OWN_LAYERS];
    struct own_clip clips[OWN_CLIPS];
    struct own_view outside;
};

struct own_screen {
    int width, height;
    bool lit;       /* an unlit screen is black */
    uint32_t shows; /* OWN_SHOW_ bits; a view cannot add to these */
    own_color backdrop;
    struct own_layer layers[OWN_LAYERS];
    struct own_blend blend;

    /* Where clips overlap the first wins, and `outside` is everywhere none
     * reaches. With no clip on, neither is used and the whole screen blends. */
    struct own_clip clips[OWN_CLIPS];
    struct own_view outside;

    const struct own_row *rows; /* one for each row, or NULL for none */

    int brightness; /* last of all: -OWN_BRIGHTEST is black, OWN_BRIGHTEST white */
};

enum own_screen_id {
    OWN_SCREEN_MAIN, /* the one that can hold the 3D view */
    OWN_SCREEN_SUB,
    OWN_SCREENS,
};

struct own_scene {
    struct own_screen screens[OWN_SCREENS];
    enum own_screen_id top; /* the one drawn above the other */
};

/* Two lit, empty, black screens of the size the game was drawn for, main on
 * top. */
#define OWN_CLASSIC_WIDTH 256
#define OWN_CLASSIC_HEIGHT 192
void own_scene_init(struct own_scene *scene);

/*
 * NULL when a renderer can draw the screen without checking anything again, or
 * what is wrong with it. Looks at every map cell and tile pixel, so it is for
 * tests and debug builds, not for every frame.
 */
const char *own_screen_problem(const struct own_screen *screen);

#endif /* OWN_SCENE_H */
