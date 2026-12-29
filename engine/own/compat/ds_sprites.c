#include "ds_sprites.h"

#include <stdlib.h>

#include "own_unpack.h"

#define SPRITES 128
#define MOST_TILES (SPRITES * 64)
#define WIDTH OWN_CLASSIC_WIDTH
#define HEIGHT OWN_CLASSIC_HEIGHT

/* A sprite's three settings, taken apart. */
struct entry {
    BOOL off, turned, roomy; /* roomy: twice its size to turn in */
    int x, y, cols, rows;
};

static struct entry Entry(const u16 *sprite)
{
    /* In tiles, by shape and then size; the fourth shape is no shape. */
    static const u8 WIDE[] = { 1, 2, 4, 8, 2, 4, 4, 8, 1, 1, 2, 4, 1, 1, 1, 1 };
    static const u8 HIGH[] = { 1, 2, 4, 8, 1, 1, 2, 4, 2, 4, 4, 8, 1, 1, 1, 1 };
    int kind = sprite[0] >> 8 & 3, size = sprite[0] >> 14 << 2 | sprite[1] >> 14;

    return (struct entry) {
        .off = kind == 2, .turned = kind & 1, .roomy = kind == 3,
        .x = ((sprite[1] & 511) ^ 256) - 256, .y = sprite[0] & 255, .cols = WIDE[size], .rows = HIGH[size]
    };
}

static int Width(const struct entry *e)
{
    return e->cols * OWN_TILE_SIZE << e->roomy;
}

static int Height(const struct entry *e)
{
    return e->rows * OWN_TILE_SIZE << e->roomy;
}

/* Rows are counted in 8 bits: from the bottom they go on at the top. */
static BOOL Shows(const struct entry *e)
{
    return !e->off && e->x + Width(e) > 0 && (e->y < HEIGHT || e->y + Height(e) > 256);
}

BOOL ds_sprites_any(const u16 *list)
{
    for (int i = 0; i < SPRITES; i++) {
        struct entry e = Entry(list + i * 4);

        if (Shows(&e)) {
            return TRUE;
        }
    }
    return FALSE;
}

static int UnpackTiles(struct ds_sprites *to, const struct ds_sprite_source *from, const struct entry *e, int name,
    BOOL deep)
{
    const int size = deep ? 64 : 32, first = to->sheet.tiles;
    /* Tiles lie one after another, or as a picture 32 small ones wide. */
    const BOOL oneByOne = (from->layout & 0x10) != 0;
    const u32 start = oneByOne ? (u32)name << (from->layout >> 20 & 3) << 5 : (u32)name << 5;
    const u32 pitch = oneByOne ? e->cols * size : 32 * 32;

    for (int row = 0; row < e->rows; row++) {
        for (int col = 0; col < e->cols; col++) {
            own_unpack_tile(from->tiles + ((start + row * pitch + col * size) & from->tilesMask), deep,
                to->pixels + to->sheet.tiles++ * OWN_TILE_BYTES);
        }
    }
    return first;
}

const char *ds_sprites_read(struct ds_sprites *to, const struct ds_sprite_source *from, struct own_screen *screen)
{
    int count = 0;

    if (to->list == NULL) {
        to->list = calloc(SPRITES * 2, sizeof(*to->list));
        to->pixels = malloc(MOST_TILES * OWN_TILE_BYTES);
        if (to->list == NULL || to->pixels == NULL) {
            return "too much memory";
        }
    }
    to->sheet = (struct own_sheet) { 0, to->pixels };

    for (int i = 0; i < SPRITES; i++) {
        const u16 *sprite = from->list + i * 4;
        struct entry e = Entry(sprite);
        int mode = sprite[0] >> 10 & 3;
        BOOL deep = sprite[0] >> 13 & 1, many = deep && from->deepPalette != NULL;
        struct own_sprite s;

        if (!Shows(&e)) {
            continue;
        }
        if (mode == GX_OAM_MODE_BITMAPOBJ) {
            return "a sprite that is a picture";
        }
        s = (struct own_sprite) {
            .mode = mode == GX_OAM_MODE_XLU ? OWN_SPRITE_MIXES
                : mode == GX_OAM_MODE_OBJWND ? OWN_SPRITE_CLIP : OWN_SPRITE_PLAIN,
            .priority = sprite[2] >> 10 & 3, .x = e.x, .y = e.y,
            .sheet = &to->sheet, .cols = e.cols, .rows = e.rows,
            .palette = many ? from->deepPalette : from->palette,
            .first_color = many ? (sprite[2] >> 12) * 256 : deep ? 0 : (sprite[2] >> 12) * 16,
            .blocky = sprite[0] >> 12 & 1
        };
        s.tile = UnpackTiles(to, from, &e, sprite[2] & 1023, deep);
        if (e.turned) {
            /* The four parts of a turn are the fourth settings of four sprites. */
            const s16 *turn = (const s16 *)from->list + (sprite[1] >> 9 & 31) * 16 + 3;

            s.turned = TRUE;
            s.box_width = Width(&e);
            s.box_height = Height(&e);
            s.xx = turn[0];
            s.xy = turn[4];
            s.yx = turn[8];
            s.yy = turn[12];
        } else {
            s.flip_x = sprite[1] >> 12 & 1;
            s.flip_y = sprite[1] >> 13 & 1;
        }
        if (e.y < HEIGHT) {
            to->list[count++] = s;
        }
        if (e.y + Height(&e) > 256) {
            s.y -= 256;
            to->list[count++] = s;
        }
    }
    screen->sprites = to->list;
    screen->sprite_count = count;
    return NULL;
}
