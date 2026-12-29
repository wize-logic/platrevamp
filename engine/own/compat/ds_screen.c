#include "ds_screen.h"

#include <nitro.h>
#include <stdlib.h>
#include <string.h>

#include "armrec_rt.h"
#include "ds_sprites.h"
#include "pc_gpu3d_soft.h"
#include "own_unpack.h"
#include "pc_hblank.h"

#define WIDTH OWN_CLASSIC_WIDTH
#define HEIGHT OWN_CLASSIC_HEIGHT

#define MAX_TILES 1024
#define MAX_CELLS (128 * 128)

/* What one screen's layers point at. */
struct memory {
    own_color colors[256];
    struct own_palette palette;
    struct {
        struct own_sheet sheet;
        struct own_map map;
        struct own_transform transform;
        struct own_picture picture;
        struct own_palette palette;
        own_color colors[16 * 256];
        uint8_t pixels[MAX_TILES * OWN_TILE_BYTES];
        struct own_cell cells[MAX_CELLS];
        own_color dots[512 * 512];
    } layers[OWN_LAYERS];
    struct own_row rows[HEIGHT];
    struct ds_sprites sprites;
    own_color spriteColors[256], deepSpriteColors[16 * 256];
    struct own_palette spritePalette, deepSpritePalette;
};

/* One screen's registers and memory, by their place on the DS. */
struct display {
    u32 io, control, tiles, maps, mask, palette;
};

static u16 read16(u32 address)
{
    return *(volatile u16 *)address;
}

static u32 read32(u32 address)
{
    return *(volatile u32 *)address;
}

static int signed9(int value)
{
    return ((value & 511) ^ 256) - 256;
}

/* The 3D view has 6 bits a channel. */
static u32 widen(u32 six)
{
    return six << 2 | six >> 4;
}

/* Before its scroll, which is the layer's. */
const struct own_picture *ds_view3d(void)
{
    static own_color dots[WIDTH * HEIGHT];
    static const struct own_picture view = { WIDTH, HEIGHT, dots };

    /* The first to ask for a frame's 3D has it drawn. */
    (void)pc_gpu3d_soft_present();
    for (int y = 0; y < HEIGHT; y++) {
        const uint32_t *row = pc_gpu3d_soft_line_unscrolled(y);

        for (int x = 0; x < WIDTH; x++) {
            u32 c = row[x], alpha = c >> 24 & 31;

            /* A pixel there at all covers one part in 32 more than it says. */
            alpha = c >> 24 == 0 ? 0 : ((alpha + 1) * 255 + 16) / 32;
            dots[y * WIDTH + x] = alpha << 24 | widen(c & 63) << 16 | widen(c >> 8 & 63) << 8 | widen(c >> 16 & 63);
        }
    }
    return &view;
}

/* ------------------------------------------------------------------ */

const char *ds_screen_unsaid(enum own_screen_id id)
{
    struct display d = { .io = id == OWN_SCREEN_MAIN ? 0x04000000 : 0x04001000 };
    int mode;

    d.control = read32(d.io);
    mode = d.control & 7;
    if ((d.control & 1u << 12) && ds_sprites_any((const u16 *)(id == OWN_SCREEN_MAIN ? HW_OAM : HW_DB_OAM))) {
        return "sprites";
    }
    if (mode > 5) {
        return "the large background mode";
    }
    /* Pictures in video memory: the captured one that blurs before a battle. */
    for (int i = 2; i < OWN_LAYERS; i++) {
        if ((d.control >> (8 + i) & 1) && (mode == 5 || (i == 3 && mode >= 3)) && (read16(d.io + 0x008 + i * 2) & 0x80)) {
            return "a picture in video memory";
        }
    }
    return NULL;
}

static void read_tile(const struct display *d, struct own_sheet *sheet, uint8_t *pixels, u32 base, int tile, BOOL deep)
{
    const u8 *src = (const u8 *)(d->tiles + ((base + tile * (deep ? 64 : 32)) & d->mask));

    own_unpack_tile(src, deep, pixels + tile * OWN_TILE_BYTES);
    if (tile >= sheet->tiles) {
        sheet->tiles = tile + 1;
    }
}

static const char *read_layer(const struct display *d, struct memory *m, int index, struct own_layer *l)
{
    u16 control = read16(d->io + 0x008 + index * 2);
    int mode = d->control & 7, size = control >> 14;
    u32 tile_base = (control >> 2 & 15) * 0x4000 + (d->io == 0x04000000 ? (d->control >> 24 & 7) * 0x10000 : 0);
    u32 map_base = (control >> 8 & 31) * 0x800 + (d->io == 0x04000000 ? (d->control >> 27 & 7) * 0x10000 : 0);
    BOOL text = index < 2 || mode == 0 || (mode == 1 && index == 2) || (mode == 3 && index == 2);
    BOOL extended = !text && (mode == 5 || (index == 3 && mode >= 3));
    BOOL deep = !text || (control & 0x80);
    /* Sixteen palettes of 256 of the layer's own, not the screen's one. */
    BOOL many = deep && (text || extended) && (d->control & 1u << 30);
    static u8 have[MAX_TILES];

    l->kind = OWN_LAYER_TILES;
    l->priority = control & 3;
    if (control & 0x40) {
        u16 mosaic = read16(d->io + 0x04C);

        l->mosaic_x = (mosaic & 15) + 1;
        l->mosaic_y = (mosaic >> 4 & 15) + 1;
    }
    if (!text) {
        u32 at = d->io + 0x020 + (index - 2) * 0x10;
        struct own_transform *t = &m->layers[index].transform;

        *t = (struct own_transform) {
            .x0 = (s32)(read32(at + 8) << 4) >> 4, .y0 = (s32)(read32(at + 12) << 4) >> 4,
            .xx = (s16)read16(at), .xy = (s16)read16(at + 2), .yx = (s16)read16(at + 4), .yy = (s16)read16(at + 6)
        };
        l->transform = t;
        l->wraps = (control & 0x2000) != 0;
    } else {
        l->scroll_x = read16(d->io + 0x010 + index * 4) & 511;
        l->scroll_y = read16(d->io + 0x012 + index * 4) & 511;
        l->wraps = TRUE;
    }

    if (extended && (control & 0x80)) {
        static const int WIDE[] = { 128, 256, 512, 512 }, HIGH[] = { 128, 256, 256, 512 };
        struct own_picture *p = &m->layers[index].picture;
        u32 base = (control >> 8 & 31) * 0x4000;

        *p = (struct own_picture) { WIDE[size], HIGH[size], m->layers[index].dots };
        for (int i = 0; i < p->width * p->height; i++) {
            if (control & 4) {
                u16 c = read16(d->maps + ((base + i * 2) & d->mask));

                m->layers[index].dots[i] = c & 0x8000 ? own_unpack_color(c) : 0;
            } else {
                u8 c = *(volatile u8 *)(d->maps + ((base + i) & d->mask));

                m->layers[index].dots[i] = c ? m->colors[c] : 0;
            }
        }
        l->kind = OWN_LAYER_PICTURE;
        l->picture = p;
        return NULL;
    }
    struct own_sheet *sheet = &m->layers[index].sheet;
    struct own_map *map = &m->layers[index].map;
    struct own_cell *cells = m->layers[index].cells;
    int cols = text ? (size & 1 ? 64 : 32) : 16 << size, rows = text ? (size & 2 ? 64 : 32) : 16 << size;

    memset(have, 0, sizeof(have));
    *sheet = (struct own_sheet) { 0, m->layers[index].pixels };
    *map = (struct own_map) { cols, rows, cells };
    for (int y = 0; y < rows; y++) {
        for (int x = 0; x < cols; x++) {
            u32 at = text ? own_block_index(cols, x, y) : y * cols + x;
            u16 cell = text || extended ? read16(d->maps + ((map_base + at * 2) & d->mask))
                                        : *(volatile u8 *)(d->maps + ((map_base + at) & d->mask));
            int tile = cell & 1023;

            cells[y * cols + x] = own_unpack_cell(cell);
            if (deep && !many) {
                cells[y * cols + x].palette = 0;
            }
            if (!have[tile]) {
                have[tile] = TRUE;
                read_tile(d, sheet, m->layers[index].pixels, tile_base, tile, deep);
            }
        }
    }
    l->sheet = sheet;
    l->map = map;
    l->palette = &m->palette;
    l->palette_size = deep ? 256 : 16;
    if (many) {
        int slot = text && index < 2 && (control & 0x2000) ? index + 2 : index;
        const u16 *src = armrec_vram_extpal(d->io == 0x04000000 ? ARMREC_EXTPAL_ABG : ARMREC_EXTPAL_BBG, slot);
        own_color *colors = m->layers[index].colors;

        for (int i = 0; i < 16 * 256; i++) {
            colors[i] = own_unpack_color(src != NULL ? src[i] : 0);
        }
        m->layers[index].palette = (struct own_palette) { 16 * 256, colors };
        l->palette = &m->layers[index].palette;
    }
    return NULL;
}

static struct own_view view_of(u8 bits)
{
    return (struct own_view) { .shows = bits & OWN_SHOW_ALL, .blends = bits >> 5 & 1 };
}

const char *ds_clip_edges(u16 x, u16 y, struct own_clip *c)
{
    int left = x >> 8, right = x & 255, top = y >> 8, bottom = y & 255;

    c->left = c->top = c->right = c->bottom = 0;
    if (left == right || top == bottom) {
        return NULL;
    }
    if ((left > right && right != 0) || (top > bottom && bottom != 0)) {
        return "a window around the edge of the screen";
    }
    /* The DS counts its rows to 262 in 8 bits, so the first 7 come round again
     * below the screen: a window that starts there is still open when the next
     * frame does. */
    if (top < 7 && bottom >= 7) {
        top = 0;
    }
    c->left = left;
    c->top = top;
    c->right = right == 0 ? WIDTH : right;
    c->bottom = bottom == 0 ? HEIGHT : bottom;
    return NULL;
}

static const char *read_clip(const struct display *d, int index, struct own_clip *c)
{
    c->on = d->control >> (13 + index) & 1;
    c->inside = view_of(read16(d->io + 0x048) >> (index * 8));
    return c->on ? ds_clip_edges(read16(d->io + 0x040 + index * 2), read16(d->io + 0x044 + index * 2), c) : NULL;
}

static int sixteenths(int value)
{
    return value > OWN_FULL ? OWN_FULL : value;
}

static const char *read_sprites(const struct display *d, struct memory *m, struct own_screen *s)
{
    const BOOL main = d->io == 0x04000000;
    u16 mosaic = read16(d->io + 0x04C);
    struct ds_sprite_source from = {
        .list = (const u16 *)(main ? HW_OAM : HW_DB_OAM), .tiles = (const u8 *)(main ? HW_OBJ_VRAM : HW_DB_OBJ_VRAM),
        .tilesMask = main ? 0x3FFFF : 0x1FFFF, .layout = d->control, .palette = &m->spritePalette
    };

    s->sprite_mosaic_x = (mosaic >> 8 & 15) + 1;
    s->sprite_mosaic_y = (mosaic >> 12 & 15) + 1;
    for (int i = 0; i < 256; i++) {
        m->spriteColors[i] = own_unpack_color(read16(d->palette + 0x200 + i * 2));
    }
    m->spritePalette = (struct own_palette) { 256, m->spriteColors };
    if (d->control & 1u << 31) {
        const u16 *src = armrec_vram_extpal(main ? ARMREC_EXTPAL_AOBJ : ARMREC_EXTPAL_BOBJ, 0);

        for (int i = 0; i < 16 * 256; i++) {
            m->deepSpriteColors[i] = own_unpack_color(src != NULL ? src[i] : 0);
        }
        m->deepSpritePalette = (struct own_palette) { 16 * 256, m->deepSpriteColors };
        from.deepPalette = &m->deepSpritePalette;
    }
    return ds_sprites_read(&m->sprites, &from, s);
}

/* The registers a frame's callbacks and tables gave each row. */
static const char *read_rows(int engine, const struct own_screen *s, struct own_row *rows)
{
    for (int y = 0; y < HEIGHT; y++) {
        struct own_row *r = &rows[y];
        u16 inside = pc_hblank_win(engine, 4, y);

        for (int i = 0; i < OWN_LAYERS; i++) {
            BOOL is3D = s->layers[i].kind == OWN_LAYER_PICTURE && s->layers[i].transform == NULL;
            int32_t t[6];

            r->places[i].scroll_x = signed9(pc_hblank_bg_ofs(engine, i * 2, y));
            r->places[i].scroll_y = is3D ? 0 : signed9(pc_hblank_bg_ofs(engine, i * 2 + 1, y));
            if (s->layers[i].transform == NULL) {
                continue;
            }
            r->places[i].transform = *s->layers[i].transform;
            if (i >= 2 && pc_hblank_affine(engine, i - 2, y, t)) {
                r->places[i].transform = (struct own_transform) {
                    .xx = t[0], .xy = t[1], .yx = t[2], .yy = t[3], .x0 = t[4] - t[1] * y, .y0 = t[5] - t[3] * y
                };
            }
        }
        for (int i = 0; i < OWN_CLIPS; i++) {
            const char *missing = NULL;

            r->clips[i].on = pc_hblank_dispcnt(engine, y) >> (13 + i) & 1;
            r->clips[i].inside = view_of(inside >> (i * 8));
            missing = ds_clip_edges(pc_hblank_win(engine, i, y), pc_hblank_win(engine, 2 + i, y), &r->clips[i]);
            if (missing != NULL && r->clips[i].on) {
                return missing;
            }
        }
        r->sprite_clip.on = pc_hblank_dispcnt(engine, y) >> 15 & 1;
        r->sprite_clip.inside = view_of(pc_hblank_win(engine, 5, y) >> 8);
        r->outside = view_of(pc_hblank_win(engine, 5, y));
    }
    return NULL;
}

const char *ds_screen_read(enum own_screen_id id, struct own_screen *s)
{
    static struct memory *memory;
    static const struct display PLACES[OWN_SCREENS] = {
        { 0x04000000, 0, 0x06000000, 0x06000000, 0x7FFFF, 0x05000000 },
        { 0x04001000, 0, 0x06200000, 0x06200000, 0x1FFFF, 0x05000400 },
    };
    struct display d = PLACES[id];
    struct memory *m;
    u16 blend, amounts, bright;

    if (memory == NULL && (memory = calloc(OWN_SCREENS, sizeof(*memory))) == NULL) {
        return "too much memory";
    }
    m = &memory[id];
    d.control = read32(d.io);
    if ((d.control & 7) > 5) {
        return "the large background mode";
    }

    *s = (struct own_screen) { .width = WIDTH, .height = HEIGHT, .lit = TRUE };
    s->shows = d.control >> 8 & OWN_SHOW_ALL;
    for (int i = 0; i < 256; i++) {
        m->colors[i] = own_unpack_color(read16(d.palette + i * 2));
    }
    m->palette = (struct own_palette) { 256, m->colors };
    s->backdrop = m->colors[0];

    blend = read16(d.io + 0x050);
    amounts = read16(d.io + 0x052);
    s->blend.mode = blend >> 6 & 3;
    s->blend.top = blend & 63;
    s->blend.under = blend >> 8 & 63;
    s->blend.top_amount = sixteenths(amounts & 31);
    s->blend.strength = sixteenths(read16(d.io + 0x054) & 31);
    s->blend.under_amount = sixteenths(amounts >> 8 & 31);

    for (int i = 0; i < OWN_LAYERS; i++) {
        const char *missing = NULL;

        if (!(s->shows & 1u << i)) {
            continue;
        }
        if (i == 0 && id == OWN_SCREEN_MAIN && (d.control & 8)) {
            s->layers[0] = (struct own_layer) {
                .kind = OWN_LAYER_PICTURE, .priority = read16(d.io + 0x008) & 3,
                .picture = ds_view3d(), .mixes_over = s->blend.under,
                .scroll_x = signed9(read16(d.io + 0x010))
            };
        } else {
            missing = read_layer(&d, m, i, &s->layers[i]);
        }
        if (missing != NULL) {
            return missing;
        }
    }
    for (int i = 0; i < OWN_CLIPS; i++) {
        const char *missing = read_clip(&d, i, &s->clips[i]);

        if (missing != NULL) {
            return missing;
        }
    }
    s->sprite_clip.on = d.control >> 15 & 1;
    s->sprite_clip.inside = view_of(read16(d.io + 0x04A) >> 8);
    s->outside = view_of(read16(d.io + 0x04A));
    if (s->shows & OWN_SHOW_SPRITES) {
        const char *missing = read_sprites(&d, m, s);

        if (missing != NULL) {
            return missing;
        }
    }
    if (pc_hblank_active()) {
        const char *missing = read_rows(id, s, m->rows);

        if (missing != NULL) {
            return missing;
        }
        s->rows = m->rows;
    }

    bright = read16(d.io + 0x06C);
    s->brightness = bright >> 14 == 1 ? sixteenths(bright & 31) : bright >> 14 == 2 ? -sixteenths(bright & 31) : 0;
    s->brightness *= OWN_BRIGHTEST / OWN_FULL;
    return NULL;
}
