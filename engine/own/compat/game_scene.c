#include "game_scene.h"

#include <stdlib.h>
#include <string.h>

#include "ds_screen.h"
#include "ds_sprites.h"
#include "own_unpack.h"

#define MAX_TILES 1024
#define MAX_COLS 128
#define SCREEN_COLORS 256
#define COLOR_SETS 4
#define HEIGHT OWN_CLASSIC_HEIGHT
#define SPRITE_LIST_SIZE 0x400

/* Packed memory, and which part of it has changed since it was unpacked. */
struct packed {
    u8 *bytes;
    u32 version;
};

struct unpacked_layer {
    struct game_layer shape;
    struct own_sheet sheet;
    struct own_map map;
    u8 (*pixels)[OWN_TILE_BYTES];
    struct own_cell *cells;
    own_color *colors;
    struct own_palette palette;
    struct own_transform transform;
    BOOL blocky;
    /* What `pixels` and `cells` were made from. */
    struct game_layer madeFrom;
    BOOL madeOwnColors;
    u32 tilesVersion, mapVersion, colorsVersion;
};

static struct {
    struct packed tiles[GAME_TILE_SETS], maps[GAME_MAPS];
    u16 packedColors[SCREEN_COLORS];
    own_color colors[SCREEN_COLORS];
    struct own_palette palette;
    struct packed layerColors;
    BOOL ownColors;
    struct unpacked_layer layers[OWN_LAYERS];
    int blockWidth, blockHeight;
    u16 spriteColors[SCREEN_COLORS];
    struct packed spriteTiles, spriteDeepColors;
    u16 spriteList[SPRITE_LIST_SIZE / sizeof(u16)];
    u32 spriteLayout;
    BOOL useDeepColors;
    struct ds_sprites sprites;
    own_color shownSpriteColors[SCREEN_COLORS], *shownDeepColors;
    u32 deepColorsVersion;
    struct own_palette spritePalette, deepSpritePalette;
    struct own_row rows[HEIGHT];
    BOOL byRow;
    /* What the scene said before its rows, and is to say after them. */
    struct own_screen kept;
    struct own_transform keptTransforms[OWN_LAYERS];
    struct own_screen shown;
} sScreens[OWN_SCREENS];

static BOOL sShow3D;

struct own_scene *game_scene(void)
{
    static struct own_scene scene;
    static BOOL ready;

    if (!ready) {
        own_scene_init(&scene);
        ready = TRUE;
    }
    return &scene;
}

void game_scene_layer(enum own_screen_id id, int layer, const struct game_layer *shape)
{
    struct own_layer *l = &game_scene()->screens[id].layers[layer];

    sScreens[id].layers[layer].shape = *shape;
    l->sheet = &sScreens[id].layers[layer].sheet;
    l->map = &sScreens[id].layers[layer].map;
    l->palette = &sScreens[id].palette;
    l->palette_size = shape->deep ? 256 : 16;
}

static int Signed9(int value)
{
    return ((value & 511) ^ 256) - 256;
}

void game_scene_scroll(enum own_screen_id id, int layer, int x, int y)
{
    struct own_layer *l = &game_scene()->screens[id].layers[layer];

    l->scroll_x = Signed9(x);
    l->scroll_y = Signed9(y);
}

const struct own_transform *game_scene_transform(enum own_screen_id id, int layer)
{
    return &sScreens[id].layers[layer].transform;
}

void game_scene_set_turn(enum own_screen_id id, int layer, const struct own_transform *transform)
{
    sScreens[id].layers[layer].transform = *transform;
}

void game_scene_turn(enum own_screen_id id, int layer, const MtxFx22 *mtx, int centerX, int centerY, int x, int y)
{
    int fromX = x - centerX, fromY = y - centerY;

    /* The matrix is in 4096ths, the scene in 256ths. */
    game_scene_set_turn(id, layer, &(struct own_transform) {
        .x0 = (mtx->_00 * fromX + mtx->_01 * fromY + centerX * FX32_ONE) >> 4,
        .y0 = (mtx->_10 * fromX + mtx->_11 * fromY + centerY * FX32_ONE) >> 4,
        .xx = (s16)(mtx->_00 >> 4), .xy = (s16)(mtx->_01 >> 4), .yx = (s16)(mtx->_10 >> 4), .yy = (s16)(mtx->_11 >> 4)
    });
}

void game_scene_mosaic(enum own_screen_id id, int layer, BOOL on)
{
    sScreens[id].layers[layer].blocky = on;
}

void game_scene_mosaic_size(enum own_screen_id id, int width, int height)
{
    sScreens[id].blockWidth = width;
    sScreens[id].blockHeight = height;
}

void game_scene_show_3d(BOOL on)
{
    sShow3D = on;
}

static void Load(struct packed *p, u32 room, const void *src, u32 offset, u32 size)
{
    /* A layer that has been taken down has no map, and the game may still ask
     * for it to be shown. */
    if (src == NULL || offset >= room) {
        return;
    }
    if (p->bytes == NULL && (p->bytes = calloc(1, room)) == NULL) {
        return;
    }
    memcpy(p->bytes + offset, src, size > room - offset ? room - offset : size);
    p->version++;
}

void game_scene_load_tiles(enum own_screen_id id, int set, const void *src, u32 offset, u32 size)
{
    Load(&sScreens[id].tiles[set], GAME_TILE_SET_BYTES, src, offset, size);
}

void game_scene_load_map(enum own_screen_id id, int map, const void *src, u32 offset, u32 size)
{
    Load(&sScreens[id].maps[map], GAME_MAP_SIZE, src, offset, size);
}

void game_scene_load_colors(enum own_screen_id id, const void *src, u32 first, u32 count)
{
    if (src != NULL && first < SCREEN_COLORS) {
        count = count > SCREEN_COLORS - first ? SCREEN_COLORS - first : count;
        memcpy(&sScreens[id].packedColors[first], src, count * sizeof(u16));
    }
}

void game_scene_load_layer_colors(enum own_screen_id id, const void *src, u32 first, u32 count)
{
    Load(&sScreens[id].layerColors, COLOR_SETS * GAME_LAYER_COLORS * sizeof(u16), src, first * sizeof(u16),
        count * sizeof(u16));
}

void game_scene_use_layer_colors(enum own_screen_id id, BOOL on)
{
    sScreens[id].ownColors = on;
}

void game_scene_load_sprite_colors(enum own_screen_id id, const void *src, u32 first, u32 count)
{
    if (src != NULL && first < SCREEN_COLORS) {
        count = count > SCREEN_COLORS - first ? SCREEN_COLORS - first : count;
        memcpy(&sScreens[id].spriteColors[first], src, count * sizeof(u16));
    }
}

const u16 *game_scene_sprite_colors(enum own_screen_id id)
{
    return sScreens[id].spriteColors;
}

void game_scene_load_sprite_tiles(enum own_screen_id id, const void *src, u32 offset, u32 size)
{
    Load(&sScreens[id].spriteTiles, GAME_SPRITE_BYTES, src, offset, size);
}

void game_scene_load_sprites(enum own_screen_id id, const void *src, u32 offset, u32 size)
{
    if (src != NULL && offset < SPRITE_LIST_SIZE) {
        memcpy((u8 *)sScreens[id].spriteList + offset, src, MATH_MIN(size, SPRITE_LIST_SIZE - offset));
    }
}

void game_scene_sprite_layout(enum own_screen_id id, GXOBJVRamModeChar layout)
{
    sScreens[id].spriteLayout = layout;
}

void game_scene_load_sprite_deep_colors(enum own_screen_id id, const void *src, u32 first, u32 count)
{
    Load(&sScreens[id].spriteDeepColors, GAME_LAYER_COLORS * sizeof(u16), src, first * sizeof(u16),
        count * sizeof(u16));
}

void game_scene_use_sprite_deep_colors(enum own_screen_id id, BOOL on)
{
    sScreens[id].useDeepColors = on;
}

static void Clear(struct packed *p, u32 room)
{
    if (p->bytes != NULL) {
        memset(p->bytes, 0, room);
        p->version++;
    }
}

void game_scene_clear_layers(enum own_screen_id id)
{
    for (int i = 0; i < GAME_TILE_SETS; i++) {
        Clear(&sScreens[id].tiles[i], GAME_TILE_SET_BYTES);
    }
    for (int i = 0; i < GAME_MAPS; i++) {
        Clear(&sScreens[id].maps[i], GAME_MAP_SIZE);
    }
}

void game_scene_clear_sprites(enum own_screen_id id)
{
    Clear(&sScreens[id].spriteTiles, GAME_SPRITE_BYTES);
}

/* ---- row by row ---------------------------------------------------- */

void game_scene_rows_begin(void)
{
    for (int id = 0; id < OWN_SCREENS; id++) {
        sScreens[id].kept = game_scene()->screens[id];
        for (int i = 0; i < OWN_LAYERS; i++) {
            sScreens[id].keptTransforms[i] = sScreens[id].layers[i].transform;
        }
    }
}

void game_scene_row(int row)
{
    for (int id = 0; id < OWN_SCREENS; id++) {
        const struct own_screen *s = &game_scene()->screens[id];
        struct own_row *r = &sScreens[id].rows[row];

        for (int i = 0; i < OWN_LAYERS; i++) {
            r->places[i].scroll_x = s->layers[i].scroll_x;
            r->places[i].scroll_y = s->layers[i].scroll_y;
            r->places[i].transform = sScreens[id].layers[i].transform;
        }
        memcpy(r->clips, s->clips, sizeof(r->clips));
        r->sprite_clip = s->sprite_clip;
        r->outside = s->outside;
    }
}

void game_scene_rows_end(void)
{
    for (int id = 0; id < OWN_SCREENS; id++) {
        struct own_screen *s = &game_scene()->screens[id];

        /* Only what a row can say is put back: a callback may mean the rest. */
        for (int i = 0; i < OWN_LAYERS; i++) {
            s->layers[i].scroll_x = sScreens[id].kept.layers[i].scroll_x;
            s->layers[i].scroll_y = sScreens[id].kept.layers[i].scroll_y;
            sScreens[id].layers[i].transform = sScreens[id].keptTransforms[i];
        }
        memcpy(s->clips, sScreens[id].kept.clips, sizeof(s->clips));
        s->sprite_clip = sScreens[id].kept.sprite_clip;
        s->outside = sScreens[id].kept.outside;
        sScreens[id].byRow = TRUE;
    }
}

void game_scene_no_rows(void)
{
    sScreens[OWN_SCREEN_MAIN].byRow = sScreens[OWN_SCREEN_SUB].byRow = FALSE;
}

/* ---- unpacking ----------------------------------------------------- */

static void UnpackTiles(struct unpacked_layer *u, const struct packed *p)
{
    int size = u->shape.deep ? OWN_TILE_BYTES : OWN_TILE_BYTES / 2;

    for (int i = 0; i < MAX_TILES; i++) {
        if (p->bytes != NULL) {
            own_unpack_tile(p->bytes + i * size, u->shape.deep, u->pixels[i]);
        } else {
            memset(u->pixels[i], 0, OWN_TILE_BYTES);
        }
    }
    u->sheet = (struct own_sheet) { MAX_TILES, u->pixels[0] };
}

static void UnpackMap(struct unpacked_layer *u, const struct packed *p, BOOL ownColors)
{
    int cols = u->shape.cols, rows = u->shape.rows;

    memset(u->cells, 0, cols * rows * sizeof(*u->cells));
    for (int i = 0; p->bytes != NULL && i < cols * rows; i++) {
        int at = u->shape.kind == GAME_MAP_BLOCKS ? own_block_index(cols, i % cols, i / cols) : i;

        if (u->shape.kind == GAME_MAP_BYTES) {
            u->cells[i].tile = p->bytes[at];
        } else {
            u->cells[i] = own_unpack_cell(((const u16 *)p->bytes)[at]);
            /* 256 colours are the whole of the screen's, so there is no choice
             * of them unless the layer brings its own. */
            if (u->shape.deep && !ownColors) {
                u->cells[i].palette = 0;
            }
        }
    }
    u->map = (struct own_map) { cols, rows, u->cells };
}

static void UnpackOwnColors(struct unpacked_layer *u, const struct packed *p)
{
    const u16 *src = (const u16 *)p->bytes;

    for (int i = 0; i < GAME_LAYER_COLORS; i++) {
        u->colors[i] = own_unpack_color(src != NULL ? src[u->shape.colors * GAME_LAYER_COLORS + i] : 0);
    }
    u->palette = (struct own_palette) { GAME_LAYER_COLORS, u->colors };
}

static BOOL ReadySprites(enum own_screen_id id, struct own_screen *screen)
{
    static const u8 NO_TILES[OWN_TILE_BYTES];
    const struct packed *deep = &sScreens[id].spriteDeepColors, *tiles = &sScreens[id].spriteTiles;
    struct ds_sprite_source from = {
        .list = sScreens[id].spriteList, .tiles = tiles->bytes != NULL ? tiles->bytes : NO_TILES,
        .tilesMask = tiles->bytes == NULL ? 0 : id == OWN_SCREEN_MAIN ? GAME_SPRITE_BYTES - 1 : GAME_SPRITE_BYTES / 2 - 1,
        .layout = sScreens[id].spriteLayout
    };

    screen->sprite_count = 0;
    if (!(screen->shows & OWN_SHOW_SPRITES)) {
        return TRUE;
    }
    for (int i = 0; i < SCREEN_COLORS; i++) {
        sScreens[id].shownSpriteColors[i] = own_unpack_color(sScreens[id].spriteColors[i]);
    }
    sScreens[id].spritePalette = (struct own_palette) { SCREEN_COLORS, sScreens[id].shownSpriteColors };
    from.palette = &sScreens[id].spritePalette;
    if (sScreens[id].useDeepColors) {
        BOOL fresh = sScreens[id].shownDeepColors == NULL;

        if (fresh && (sScreens[id].shownDeepColors = calloc(GAME_LAYER_COLORS, sizeof(own_color))) == NULL) {
            return FALSE;
        }
        if (deep->bytes != NULL && (fresh || sScreens[id].deepColorsVersion != deep->version)) {
            for (int i = 0; i < GAME_LAYER_COLORS; i++) {
                sScreens[id].shownDeepColors[i] = own_unpack_color(((const u16 *)deep->bytes)[i]);
            }
            sScreens[id].deepColorsVersion = deep->version;
        }
        sScreens[id].deepSpritePalette = (struct own_palette) { GAME_LAYER_COLORS, sScreens[id].shownDeepColors };
        from.deepPalette = &sScreens[id].deepSpritePalette;
    }
    return ds_sprites_read(&sScreens[id].sprites, &from, screen) == NULL;
}

const struct own_screen *game_scene_ready(enum own_screen_id id)
{
    struct own_screen *screen = &sScreens[id].shown;

    display_settle(id);
    *screen = game_scene()->screens[id];
    if (sScreens[id].byRow) {
        screen->rows = sScreens[id].rows;
    }

    for (int i = 0; i < SCREEN_COLORS; i++) {
        sScreens[id].colors[i] = own_unpack_color(sScreens[id].packedColors[i]);
    }
    sScreens[id].palette = (struct own_palette) { SCREEN_COLORS, sScreens[id].colors };
    screen->backdrop = sScreens[id].colors[0];

    for (int i = 0; i < OWN_LAYERS; i++) {
        struct unpacked_layer *u = &sScreens[id].layers[i];
        const struct packed *tiles = &sScreens[id].tiles[u->shape.tiles], *map = &sScreens[id].maps[u->shape.map];
        const struct packed *colors = &sScreens[id].layerColors;
        BOOL ownColors = sScreens[id].ownColors && u->shape.deep && u->shape.kind != GAME_MAP_BYTES;
        BOOL reshaped;

        if (sShow3D && id == OWN_SCREEN_MAIN && i == 0) {
            screen->layers[i].kind = OWN_LAYER_PICTURE;
            screen->layers[i].picture = ds_view3d();
            screen->layers[i].mixes_over = screen->blend.under;
            screen->layers[i].transform = NULL;
            screen->layers[i].wraps = false;
            /* It has no scroll of its own up and down. */
            screen->layers[i].scroll_y = 0;
            for (int y = 0; y < HEIGHT; y++) {
                sScreens[id].rows[y].places[i].scroll_y = 0;
            }
            continue;
        }
        if (u->shape.cols == 0) {
            screen->layers[i].kind = OWN_LAYER_EMPTY;
            continue;
        }
        screen->layers[i].kind = OWN_LAYER_TILES;
        if (u->pixels == NULL) {
            u->pixels = calloc(MAX_TILES, sizeof(*u->pixels));
            u->cells = calloc(MAX_COLS * MAX_COLS, sizeof(*u->cells));
        }
        if (ownColors && u->colors == NULL) {
            u->colors = calloc(GAME_LAYER_COLORS, sizeof(*u->colors));
        }
        if (u->pixels == NULL || u->cells == NULL || (ownColors && u->colors == NULL)) {
            return NULL;
        }
        if (u->blocky) {
            screen->layers[i].mosaic_x = sScreens[id].blockWidth;
            screen->layers[i].mosaic_y = sScreens[id].blockHeight;
        }
        reshaped = u->sheet.pixels == NULL || memcmp(&u->madeFrom, &u->shape, sizeof(u->shape)) != 0;
        if (reshaped || u->tilesVersion != tiles->version) {
            UnpackTiles(u, tiles);
        }
        if (reshaped || u->mapVersion != map->version || u->madeOwnColors != ownColors) {
            UnpackMap(u, map, ownColors);
        }
        if (ownColors) {
            if (reshaped || u->colorsVersion != colors->version || !u->madeOwnColors) {
                UnpackOwnColors(u, colors);
            }
            screen->layers[i].palette = &u->palette;
        }
        u->colorsVersion = colors->version;
        u->madeOwnColors = ownColors;
        u->madeFrom = u->shape;
        u->tilesVersion = tiles->version;
        u->mapVersion = map->version;
    }
    if (!ReadySprites(id, screen)) {
        return NULL;
    }
    return screen;
}
