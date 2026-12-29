#include "own_render.h"

#include <stddef.h>

/* A row is drawn in runs of this many pixels, which is what goes on the stack:
 * the game's own threads have small ones. */
#define RUN 64

#define SOLID 0xFF000000u

/* ------------------------------------------------------------------ */
/* Colours                                                            */
/* ------------------------------------------------------------------ */

/* a * x + b * y over `whole`, a channel at a time, rounded, full at 255. */
static own_color add_colors(own_color x, int a, own_color y, int b, int whole)
{
    own_color out = SOLID;

    for (int shift = 0; shift < 24; shift += 8) {
        int sum = (int)(x >> shift & 0xFF) * a + (int)(y >> shift & 0xFF) * b;
        int channel = (sum + whole / 2) / whole;

        out |= (own_color)(channel > 255 ? 255 : channel) << shift;
    }
    return out;
}

static own_color toward(own_color from, own_color to, int part, int whole)
{
    return add_colors(from, whole - part, to, part, whole);
}

#define BLACK SOLID
#define WHITE 0xFFFFFFFFu

/* ------------------------------------------------------------------ */
/* Layers                                                             */
/* ------------------------------------------------------------------ */

/* Always 0 to size - 1, for negative values too. */
static int wrap(int value, int size)
{
    value %= size;
    return value < 0 ? value + size : value;
}

static int block_start(int value, int block)
{
    return block > 1 ? value - value % block : value;
}

static int layer_width(const struct own_layer *l)
{
    return l->kind == OWN_LAYER_TILES ? l->map->cols * OWN_TILE_SIZE : l->picture->width;
}

static int layer_height(const struct own_layer *l)
{
    return l->kind == OWN_LAYER_TILES ? l->map->rows * OWN_TILE_SIZE : l->picture->height;
}

/* The layer's own pixel at a point inside it; alpha 0 is see-through. */
static own_color layer_pixel(const struct own_layer *l, int x, int y)
{
    if (l->kind == OWN_LAYER_PICTURE) {
        return l->picture->pixels[(size_t)y * l->picture->width + x];
    }

    const struct own_cell *cell = &l->map->cells[(size_t)(y / OWN_TILE_SIZE) * l->map->cols + x / OWN_TILE_SIZE];
    int tx = x % OWN_TILE_SIZE, ty = y % OWN_TILE_SIZE;

    tx = cell->flip_x ? OWN_TILE_SIZE - 1 - tx : tx;
    ty = cell->flip_y ? OWN_TILE_SIZE - 1 - ty : ty;

    uint8_t index = l->sheet->pixels[(size_t)cell->tile * OWN_TILE_BYTES + ty * OWN_TILE_SIZE + tx];

    return index == 0 ? 0 : l->palette->color[cell->palette * l->palette_size + index] | SOLID;
}

/* layer_run for a layer of tiles that is neither turned nor in blocks, which is
 * nearly all of them: a tile at a time. */
static void tiles_run(const struct own_layer *l, int x, int row, int n, own_color *out)
{
    const struct own_map *map = l->map;
    int width = map->cols * OWN_TILE_SIZE, height = map->rows * OWN_TILE_SIZE;

    if (l->wraps) {
        x = wrap(x, width);
        row = wrap(row, height);
    }
    for (int i = 0; i < n;) {
        if (x < 0 || row < 0 || x >= width || row >= height) {
            out[i++] = 0;
            x++;
            continue;
        }

        const struct own_cell *cell = &map->cells[(size_t)(row / OWN_TILE_SIZE) * map->cols + x / OWN_TILE_SIZE];
        const own_color *colors = &l->palette->color[cell->palette * l->palette_size];
        int ty = cell->flip_y ? OWN_TILE_SIZE - 1 - row % OWN_TILE_SIZE : row % OWN_TILE_SIZE;
        const uint8_t *pixels = &l->sheet->pixels[(size_t)cell->tile * OWN_TILE_BYTES + ty * OWN_TILE_SIZE];
        int mirror = cell->flip_x ? OWN_TILE_SIZE - 1 : 0;

        for (int tx = x % OWN_TILE_SIZE; tx < OWN_TILE_SIZE && i < n; tx++, x++) {
            int index = pixels[tx ^ mirror];

            out[i++] = index == 0 ? 0 : colors[index] | SOLID;
        }
        if (l->wraps && x == width) {
            x = 0;
        }
    }
}

/* What the layer shows at screen pixels [x0, x0 + n) of row y. */
static void layer_run(const struct own_layer *l, int x0, int y, int n, own_color *out)
{
    int width = layer_width(l), height = layer_height(l);
    const struct own_transform *t = l->transform;

    if (l->kind == OWN_LAYER_TILES && t == NULL && l->mosaic_x <= 1 && l->mosaic_y <= 1) {
        tiles_run(l, x0 + l->scroll_x, y + l->scroll_y, n, out);
        return;
    }
    y = block_start(y, l->mosaic_y);
    for (int i = 0; i < n; i++) {
        int sx = block_start(x0 + i, l->mosaic_x);
        int x = sx + l->scroll_x;
        int row = y + l->scroll_y;

        if (t != NULL) {
            /* Shifted, not divided, so that a point left of the edge stays
             * left of it. */
            x = (t->x0 + t->xx * sx + t->xy * y) >> 8;
            row = (t->y0 + t->yx * sx + t->yy * y) >> 8;
        }
        if (l->wraps) {
            x = wrap(x, width);
            row = wrap(row, height);
        } else if (x < 0 || row < 0 || x >= width || row >= height) {
            out[i] = 0;
            continue;
        }
        out[i] = layer_pixel(l, x, row);
    }
}

/* ------------------------------------------------------------------ */
/* Sprites                                                            */
/* ------------------------------------------------------------------ */

/* The sprite on top at one pixel of the screen. */
struct sprite_pixel {
    own_color color; /* 0 where there is none, or it is see-through here */
    int priority;
    bool mixes, blocky;
};

static int sprite_width(const struct own_sprite *p)
{
    return p->turned ? p->box_width : p->cols * OWN_TILE_SIZE;
}

static int sprite_height(const struct own_sprite *p)
{
    return p->turned ? p->box_height : p->rows * OWN_TILE_SIZE;
}

/* The colour number at a point of the sprite, 0 being see-through. */
static int sprite_index(const struct own_sprite *p, int x, int y)
{
    int tile = p->tile + y / OWN_TILE_SIZE * p->cols + x / OWN_TILE_SIZE;

    return p->sheet->pixels[(size_t)tile * OWN_TILE_BYTES + y % OWN_TILE_SIZE * OWN_TILE_SIZE + x % OWN_TILE_SIZE];
}

/* One sprite's part of screen pixels [x0, x0 + n), its row `row`. */
static void sprite_run(const struct own_sprite *p, int x0, int row, int n, struct sprite_pixel *out, bool *clip)
{
    const int width = p->cols * OWN_TILE_SIZE, height = p->rows * OWN_TILE_SIZE;
    const int first = p->x > x0 ? p->x : x0;
    const int end = p->x + sprite_width(p), last = end < x0 + n ? end : x0 + n;
    const int down = row - sprite_height(p) / 2;

    for (int at = first; at < last; at++) {
        int x = at - p->x, y = row, index;
        struct sprite_pixel *o = &out[at - x0];

        if (p->turned) {
            int across = x - p->box_width / 2;

            x = (p->xx * across + p->xy * down + width / 2 * OWN_ONE) >> 8;
            y = (p->yx * across + p->yy * down + height / 2 * OWN_ONE) >> 8;
            if (x < 0 || y < 0 || x >= width || y >= height) {
                continue;
            }
        } else {
            x = p->flip_x ? width - 1 - x : x;
            y = p->flip_y ? height - 1 - y : y;
        }
        index = sprite_index(p, x, y);
        if (p->mode == OWN_SPRITE_CLIP) {
            clip[at - x0] |= index != 0;
        } else if (index != 0 && (o->color == 0 || p->priority < o->priority)) {
            *o = (struct sprite_pixel) {
                p->palette->color[p->first_color + index] | SOLID, p->priority, p->mode == OWN_SPRITE_MIXES, p->blocky
            };
        } else if (index == 0 && o->color == 0) {
            /* See-through, and yet where a block of its own can start. */
            o->priority = p->priority;
            o->blocky = p->blocky;
        }
    }
}

/* Every sprite's part of them. `block` is what the row's last block shows, kept
 * from one run to the next. Returns whether there is anything to see. */
static bool sprites_run(const struct own_screen *s, int x0, int y, int n, struct sprite_pixel *out, bool *clip,
    struct sprite_pixel *block)
{
    bool any = false;

    if (!(s->shows & OWN_SHOW_SPRITES)) {
        return false;
    }
    for (int i = 0; i < s->sprite_count; i++) {
        const struct own_sprite *p = &s->sprites[i];
        int row = y - p->y;

        if (row < 0 || row >= sprite_height(p) || p->x >= x0 + n || p->x + sprite_width(p) <= x0) {
            continue;
        }
        if (!any) {
            any = true;
            for (int at = 0; at < n; at++) {
                out[at] = (struct sprite_pixel) { 0 };
                clip[at] = false;
            }
        }
        if (p->blocky && p->mode != OWN_SPRITE_CLIP) {
            row = block_start(y, s->sprite_mosaic_y) - p->y;
            row = row < 0 ? 0 : row;
        }
        sprite_run(p, x0, row, n, out, clip);
    }
    if (s->sprite_mosaic_x <= 1) {
        return any;
    }
    /* Blocks go across what the sprites make together, not each one of them. */
    if (!any) {
        *block = (struct sprite_pixel) { 0 };
        return false;
    }
    for (int i = 0; i < n; i++) {
        if ((x0 + i) % s->sprite_mosaic_x == 0 || !out[i].blocky || !block->blocky || out[i].priority < block->priority) {
            *block = out[i];
        }
        out[i] = *block;
    }
    return true;
}

/* ------------------------------------------------------------------ */
/* Stacking                                                           */
/* ------------------------------------------------------------------ */

/* The layers a screen shows, nearest first. Returns how many. */
static int sort_layers(const struct own_screen *s, int order[OWN_LAYERS])
{
    int n = 0;

    for (int i = 0; i < OWN_LAYERS; i++) {
        int at = n;

        if (s->layers[i].kind == OWN_LAYER_EMPTY || !(s->shows & 1u << i)) {
            continue;
        }
        for (; at > 0 && s->layers[order[at - 1]].priority > s->layers[i].priority; at--) {
            order[at] = order[at - 1];
        }
        order[at] = i;
        n++;
    }
    return n;
}

static const struct own_view ANYTHING = { .shows = OWN_SHOW_ALL, .blends = true };

static const struct own_view *view_at(const struct own_screen *s, int x, int y, bool in_sprite)
{
    bool clipped = false;

    for (int i = 0; i < OWN_CLIPS; i++) {
        const struct own_clip *c = &s->clips[i];

        if (c->on && x >= c->left && x < c->right && y >= c->top && y < c->bottom) {
            return &c->inside;
        }
        clipped |= c->on;
    }
    if (s->sprite_clip.on) {
        return in_sprite ? &s->sprite_clip.inside : &s->outside;
    }
    return clipped ? &s->outside : &ANYTHING;
}

struct pixel {
    own_color color;
    uint32_t bit; /* OWN_SHOW_: where it came from */
    bool mixes;   /* whatever the screen's blend is */
};

/* The pixel on top, with what it blends into. */
static own_color blend(const struct own_screen *s, struct pixel top, struct pixel under, bool blends)
{
    const struct own_blend *b = &s->blend;

    for (int i = 0; i < OWN_LAYERS; i++) {
        if (top.bit == 1u << i && s->layers[i].kind == OWN_LAYER_PICTURE && (s->layers[i].mixes_over & under.bit)) {
            int alpha = top.color >> 24;

            return add_colors(top.color, alpha, under.color, 255 - alpha, 255);
        }
    }
    if (top.mixes && (b->under & under.bit)) {
        return add_colors(top.color, b->top_amount, under.color, b->under_amount, OWN_FULL);
    }
    if (!blends || !(b->top & top.bit)) {
        return top.color | SOLID;
    }
    switch (b->mode) {
    case OWN_BLEND_MIX:
        if (b->under & under.bit) {
            return add_colors(top.color, b->top_amount, under.color, b->under_amount, OWN_FULL);
        }
        break;
    case OWN_BLEND_LIGHTEN:
        return toward(top.color, WHITE, b->strength, OWN_FULL);
    case OWN_BLEND_DARKEN:
        return toward(top.color, BLACK, b->strength, OWN_FULL);
    case OWN_BLEND_NONE:
        break;
    }
    return top.color | SOLID;
}

static struct pixel sprite_as_pixel(const struct sprite_pixel *p)
{
    return (struct pixel) { p->color, OWN_SHOW_SPRITES, p->mixes };
}

/* `behind`, when it is not NULL, is for these pixels and about `layer`. */
static void draw_run(const struct own_screen *s, const int *order, int layers, int x0, int y, int n, own_color *out,
    int layer, struct own_behind *behind, struct sprite_pixel *block)
{
    own_color drawn[OWN_LAYERS][RUN];
    struct sprite_pixel sprites[RUN];
    bool clip[RUN];
    const bool any = sprites_run(s, x0, y, n, sprites, clip, block);
    const own_color end = s->brightness < 0 ? BLACK : WHITE;
    const int strength = s->brightness < 0 ? -s->brightness : s->brightness;

    for (int l = 0; l < layers; l++) {
        layer_run(&s->layers[order[l]], x0, y, n, drawn[l]);
    }
    for (int i = 0; i < n; i++) {
        const struct own_view *view = view_at(s, x0 + i, y, any && clip[i]);
        struct pixel two[2] = { { s->backdrop, OWN_SHOW_BACKDROP, false }, { 0, 0, false } };
        bool sprite = any && sprites[i].color != 0 && (view->shows & OWN_SHOW_SPRITES);
        int found = 0;

        /* The two nearest pixels, the backdrop standing in for a last layer. */
        for (int l = 0; l < layers && found < 2; l++) {
            uint32_t bit = 1u << order[l];

            if (sprite && sprites[i].priority <= s->layers[order[l]].priority) {
                two[found++] = sprite_as_pixel(&sprites[i]);
                sprite = false;
            }
            if (found < 2 && (view->shows & bit) && drawn[l][i] >> 24 != 0) {
                two[found++] = (struct pixel) { drawn[l][i], bit, false };
            }
        }
        if (sprite && found < 2) {
            two[found++] = sprite_as_pixel(&sprites[i]);
        }
        if (found == 1) {
            two[1] = (struct pixel) { s->backdrop, OWN_SHOW_BACKDROP, false };
        }

        own_color c = blend(s, two[0], two[1], view->blends);

        out[i] = strength == 0 ? c : toward(c, end, strength, OWN_BRIGHTEST);
    }
    if (behind == NULL) {
        return;
    }
    for (int i = 0; i < n; i++) {
        const struct own_view *view = view_at(s, x0 + i, y, any && clip[i]);
        struct own_behind *b = &behind[i];
        bool sprite = any && sprites[i].color != 0 && (view->shows & OWN_SHOW_SPRITES);
        bool passed = false, covered = false;
        int found = 0;

        *b = (struct own_behind) { .blends = view->blends };
        for (int l = 0; l < layers && found < 2; l++) {
            uint32_t bit = 1u << order[l];

            if (sprite && sprites[i].priority <= s->layers[order[l]].priority) {
                sprite = false;
                covered |= !passed;
                if (passed) {
                    b->color[found] = sprites[i].color;
                    b->from[found++] = OWN_SHOW_SPRITES;
                }
            }
            if (found == 2 || !(view->shows & bit)) {
                continue;
            }
            if (order[l] == layer) {
                passed = true;
            } else if (drawn[l][i] >> 24 != 0) {
                covered |= !passed;
                if (passed) {
                    b->color[found] = drawn[l][i];
                    b->from[found++] = bit;
                }
            }
        }
        if (sprite && found < 2) {
            b->color[found] = sprites[i].color;
            b->from[found++] = OWN_SHOW_SPRITES;
        }
        if (found < 2) {
            b->color[found] = s->backdrop;
            b->from[found] = OWN_SHOW_BACKDROP;
        }
        b->on_top = passed && !covered;
    }
}

/* The screen as one of its rows has it. `transforms` is room for that row's. */
static struct own_screen at_row(const struct own_screen *s, const struct own_row *row, struct own_transform transforms[OWN_LAYERS])
{
    struct own_screen own = *s;

    for (int i = 0; i < OWN_LAYERS; i++) {
        own.layers[i].scroll_x = row->places[i].scroll_x;
        own.layers[i].scroll_y = row->places[i].scroll_y;
        if (own.layers[i].transform != NULL) {
            transforms[i] = row->places[i].transform;
            own.layers[i].transform = &transforms[i];
        }
    }
    for (int i = 0; i < OWN_CLIPS; i++) {
        own.clips[i] = row->clips[i];
    }
    own.sprite_clip = row->sprite_clip;
    own.outside = row->outside;
    return own;
}

void own_render_rows_behind(const struct own_screen *s, int first, int last, own_color *out, int layer,
    struct own_behind *behind)
{
    int order[OWN_LAYERS];
    int layers = sort_layers(s, order);

    for (int y = first; y < last; y++) {
        own_color *row = &out[(size_t)y * s->width];
        struct own_transform transforms[OWN_LAYERS];
        struct sprite_pixel block = { 0 };
        struct own_screen own;
        const struct own_screen *here = s;

        if (s->rows != NULL) {
            own = at_row(s, &s->rows[y], transforms);
            here = &own;
        }

        for (int x = 0; x < s->width; x += RUN) {
            int n = s->width - x < RUN ? s->width - x : RUN;

            if (s->lit) {
                draw_run(here, order, layers, x, y, n, &row[x], layer,
                    behind == NULL ? NULL : &behind[(size_t)y * s->width + x], &block);
                continue;
            }
            for (int i = 0; i < n; i++) {
                row[x + i] = BLACK;
                if (behind != NULL) {
                    behind[(size_t)y * s->width + x + i] = (struct own_behind) { .on_top = false };
                }
            }
        }
    }
}

void own_render_rows(const struct own_screen *s, int first, int last, own_color *out)
{
    own_render_rows_behind(s, first, last, out, 0, NULL);
}
