/*
 * game_scene.h -- the scene the game has asked for, kept by the adapters.
 *
 * Each adapter in this folder fills in its part as the game calls it, beside
 * the DS registers and memory it still writes for the DS renderer.
 * draw_scene.c puts it on the screen. What the game sets without an adapter
 * comes through the DS library's own names (display.c).
 *
 * The game hands over tiles, maps and colours in the DS's packing. They are
 * kept that way and unpacked by game_scene_ready, so a frame nobody draws from
 * here costs no more than the copy.
 */
#ifndef GAME_SCENE_H
#define GAME_SCENE_H

#include <nitro.h>

#include "own_scene.h"

struct own_scene *game_scene(void);

/* How a layer's map is packed. */
enum game_map_kind {
    GAME_MAP_BLOCKS, /* 16-bit cells, in blocks of 32 by 32 */
    GAME_MAP_ROWS,   /* 16-bit cells, row after row */
    GAME_MAP_BYTES,  /* 8-bit cells, a tile number and nothing else */
};

struct game_layer {
    enum game_map_kind kind;
    int cols, rows;
    BOOL deep;       /* tiles are 8 bits a pixel, not 4 */
    int tiles, map;  /* which of the screen's tile sets and maps it shows */
    int colors;      /* and of its sets of 16 palettes, when it uses those */
};

/* A layer's shape. The rest of it is in game_scene()'s own_layer. */
void game_scene_layer(enum own_screen_id id, int layer, const struct game_layer *shape);

/* Where a layer sits. The DS keeps 9 bits of a scroll, the top one its sign. */
void game_scene_scroll(enum own_screen_id id, int layer, int x, int y);
void game_scene_turn(enum own_screen_id id, int layer, const MtxFx22 *mtx, int centerX, int centerY, int x, int y);
void game_scene_set_turn(enum own_screen_id id, int layer, const struct own_transform *transform);
/* What those two set, for the own_layer of a layer that turns. */
const struct own_transform *game_scene_transform(enum own_screen_id id, int layer);

/* Which layers are drawn in blocks, and how large those are. */
void game_scene_mosaic(enum own_screen_id id, int layer, BOOL on);
void game_scene_mosaic_size(enum own_screen_id id, int width, int height);

/* Whether the 3D view takes the place of the main screen's layer 0. */
void game_scene_show_3d(BOOL on);

#define GAME_TILE_SETS 16
#define GAME_TILE_SET_BYTES 0x10000
#define GAME_MAPS 32
#define GAME_MAP_SIZE 0x8000

void game_scene_load_tiles(enum own_screen_id id, int set, const void *src, u32 offset, u32 size);
void game_scene_load_map(enum own_screen_id id, int map, const void *src, u32 offset, u32 size);
/* `first` and `count` are in colours. */
void game_scene_load_colors(enum own_screen_id id, const void *src, u32 first, u32 count);

/* Layers of 256 colours can have 16 palettes of their own instead, in sets of
 * GAME_LAYER_COLORS one after another. */
#define GAME_LAYER_COLORS 4096
void game_scene_load_layer_colors(enum own_screen_id id, const void *src, u32 first, u32 count);
void game_scene_use_layer_colors(enum own_screen_id id, BOOL on);

/* The DS's list of 128 sprites, and their tiles and colours. Phase 2 puts each
 * of these behind an adapter of its own. */
void game_scene_load_sprites(enum own_screen_id id, const void *src, u32 offset, u32 size);
void game_scene_sprite_layout(enum own_screen_id id, GXOBJVRamModeChar layout);
/* Sprites of 256 colours can have 16 palettes of their own as well. */
void game_scene_load_sprite_deep_colors(enum own_screen_id id, const void *src, u32 first, u32 count);
void game_scene_use_sprite_deep_colors(enum own_screen_id id, BOOL on);
#define GAME_SPRITE_BYTES 0x40000
void game_scene_load_sprite_colors(enum own_screen_id id, const void *src, u32 first, u32 count);
void game_scene_load_sprite_tiles(enum own_screen_id id, const void *src, u32 offset, u32 size);
const u16 *game_scene_sprite_colors(enum own_screen_id id);

/* Every tile and map gone, and every sprite's tiles. */
void game_scene_clear_layers(enum own_screen_id id);
void game_scene_clear_sprites(enum own_screen_id id);

/*
 * A picture that changes on its way down. Between begin and end, game_scene_row
 * keeps what the scene says now as how that row looks, and the end puts back
 * what it said at the beginning. A frame without any says no_rows.
 */
void game_scene_rows_begin(void);
void game_scene_row(int row);
void game_scene_rows_end(void);
void game_scene_no_rows(void);

/* Sends the DS library's display calls here (display.c). */
void display_install(void);
/* What the game has written through a pointer since, before the scene is read. */
void display_settle(enum own_screen_id id);

/* Unpacks what has been loaded, for a renderer that is about to read it. */
const struct own_screen *game_scene_ready(enum own_screen_id id);

#endif /* GAME_SCENE_H */
