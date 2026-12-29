/*
 * Each feature of the renderer on a screen small enough to write the answer
 * down: a letter for each pixel, looked up in KEY.
 */
#include "own_render.h"

#include <stdio.h>
#include <string.h>

static int failures;

#define R 0xFFFF0000u
#define G 0xFF00FF00u
#define B 0xFF0000FFu
#define W 0xFFFFFFFFu
#define K 0xFF000000u
#define Y 0xFFFFFF00u

static const struct {
    char letter;
    own_color color;
} KEY[] = { { 'r', R }, { 'g', G }, { 'b', B }, { 'w', W }, { '.', K }, { 'y', Y } };

static char letter_of(own_color c)
{
    for (size_t i = 0; i < sizeof KEY / sizeof *KEY; i++) {
        if (KEY[i].color == c) {
            return KEY[i].letter;
        }
    }
    return '?';
}

static own_color out[4096];

static void draws(const char *what, const struct own_screen *s, const char *want)
{
    char got[4097] = { 0 };
    const char *problem = own_screen_problem(s);

    if (problem != NULL) {
        printf("  FAIL %s: %s\n", what, problem);
        failures++;
        return;
    }
    memset(out, 0x55, sizeof out);
    own_render(s, out);
    for (int i = 0; i < s->width * s->height; i++) {
        got[i] = letter_of(out[i]);
    }
    if (strcmp(got, want) != 0) {
        printf("  FAIL %s\n       wanted %s\n       got    %s\n", what, want, got);
        failures++;
    }
}

/* One colour, where a letter would not say enough. */
static void is(const char *what, const struct own_screen *s, int at, own_color want)
{
    own_render(s, out);
    if (out[at] != want) {
        printf("  FAIL %s: wanted %08x, got %08x\n", what, (unsigned)want, (unsigned)out[at]);
        failures++;
    }
}

static struct own_layer picture_layer(const struct own_picture *p, int priority)
{
    return (struct own_layer) { .kind = OWN_LAYER_PICTURE, .picture = p, .priority = priority };
}

static struct own_screen screen(int width, int height)
{
    return (struct own_screen) { .width = width, .height = height, .lit = true, .shows = OWN_SHOW_ALL, .backdrop = K };
}

static void test_screen(void)
{
    struct own_screen s = screen(3, 1);

    s.backdrop = B;
    draws("an empty screen is its backdrop", &s, "bbb");
    s.lit = false;
    draws("an unlit screen is black", &s, "...");
}

/* Two tiles: 0 is colour 1 but for a see-through left column, and 1 is
 * colour 2 in its top row alone. */
static void test_tiles(void)
{
    static uint8_t pixels[2 * OWN_TILE_BYTES];
    own_color colors[32] = { [1] = R, [2] = G, [17] = B, [18] = W };
    struct own_cell cells[2] = { { .tile = 0 }, { .tile = 1 } };
    struct own_sheet sheet = { 2, pixels };
    struct own_map map = { 2, 1, cells };
    struct own_palette palette = { 32, colors };
    struct own_transform turn;
    struct own_screen s = screen(16, 2);

    for (int i = 0; i < OWN_TILE_BYTES; i++) {
        pixels[i] = i % OWN_TILE_SIZE != 0;
        pixels[OWN_TILE_BYTES + i] = i < OWN_TILE_SIZE ? 2 : 0;
    }
    s.layers[2] = (struct own_layer) {
        .kind = OWN_LAYER_TILES, .sheet = &sheet, .map = &map, .palette = &palette, .palette_size = 16
    };
    draws("tiles, colour 0 see-through", &s, ".rrrrrrrgggggggg"
                                             ".rrrrrrr........");
    cells[0].palette = cells[1].palette = 1;
    draws("a cell's palette", &s, ".bbbbbbbwwwwwwww"
                                  ".bbbbbbb........");
    cells[0].palette = cells[1].palette = 0;

    cells[0].flip_x = true;
    cells[1].flip_y = true;
    draws("flips", &s, "rrrrrrr........."
                       "rrrrrrr.........");
    cells[0].flip_x = cells[1].flip_y = false;

    s.layers[2].scroll_x = 7;
    draws("scrolled, nothing past the edge", &s, "rgggggggg......."
                                                 "r...............");
    s.layers[2].wraps = true;
    draws("scrolled and wrapping", &s, "rgggggggg.rrrrrr"
                                       "r.........rrrrrr");
    s.layers[2].scroll_x = -1;
    s.layers[2].scroll_y = -1;
    draws("scrolled the other way", &s, "..rrrrrrr......."
                                        "g.rrrrrrrggggggg");
    s.layers[2].scroll_x = s.layers[2].scroll_y = 0;
    s.layers[2].wraps = false;

    s.layers[2].mosaic_x = 4;
    s.layers[2].mosaic_y = 2;
    draws("mosaic", &s, "....rrrrgggggggg"
                        "....rrrrgggggggg");
    s.layers[2].mosaic_x = s.layers[2].mosaic_y = 0;

    turn = (struct own_transform) { .xx = 2 * OWN_ONE, .yy = OWN_ONE };
    s.layers[2].transform = &turn;
    draws("shrunk to half", &s, ".rrrgggg........"
                                ".rrr............");
    turn = (struct own_transform) { .x0 = OWN_ONE, .xy = 8 * OWN_ONE, .yx = OWN_ONE };
    draws("turned", &s, "rrrrrrrr........"
                        "g...............");
    turn = (struct own_transform) { .x0 = -1, .xx = OWN_ONE, .yy = OWN_ONE };
    draws("a hair left of the edge is off it", &s, "..rrrrrrrggggggg"
                                                   "..rrrrrrr.......");
}

/* A 256-colour cell's palette is a run of 256. */
static void test_big_palette(void)
{
    static uint8_t pixels[OWN_TILE_BYTES];
    static own_color colors[512];
    struct own_cell cell = { .palette = 1 };
    struct own_sheet sheet = { 1, pixels };
    struct own_map map = { 1, 1, &cell };
    struct own_palette palette = { 512, colors };
    struct own_screen s = screen(1, 1);

    pixels[0] = 200;
    colors[200] = R;
    colors[456] = Y;
    s.layers[0] = (struct own_layer) {
        .kind = OWN_LAYER_TILES, .sheet = &sheet, .map = &map, .palette = &palette, .palette_size = 256
    };
    draws("a palette of 256", &s, "y");
}

static void test_priority(void)
{
    own_color red[3] = { R, R, 0 }, green[3] = { G, 0, 0 };
    struct own_picture a = { 3, 1, red }, b = { 3, 1, green };
    struct own_screen s = screen(3, 1);

    s.layers[1] = picture_layer(&a, 1);
    s.layers[3] = picture_layer(&b, 1);
    draws("between equals the lower layer is nearer", &s, "rr.");
    s.layers[3].priority = 0;
    draws("priority 0 is nearest", &s, "gr.");
    s.shows = OWN_SHOW_LAYER1;
    draws("a layer the screen does not show", &s, "rr.");
}

static void test_blend(void)
{
    own_color red[2] = { R, 0 }, white[2] = { W, W };
    struct own_picture a = { 2, 1, red }, b = { 2, 1, white };
    struct own_screen s = screen(2, 1);

    s.layers[0] = picture_layer(&a, 0);
    s.layers[1] = picture_layer(&b, 1);
    s.blend = (struct own_blend) {
        OWN_BLEND_MIX, .top = OWN_SHOW_LAYER0, .under = OWN_SHOW_LAYER1, .top_amount = 8, .under_amount = 8
    };
    is("half and half", &s, 0, 0xFFFF8080u);
    is("nothing on top, nothing mixed", &s, 1, W);
    s.blend.under_amount = 16;
    is("a sum past full stops there", &s, 0, W);
    s.blend.under = OWN_SHOW_BACKDROP;
    draws("no mix with a layer that is not under", &s, "rw");
    s.shows = OWN_SHOW_LAYER0;
    s.backdrop = B;
    s.blend.under_amount = 8;
    is("a mix with the backdrop", &s, 0, 0xFF800080u);

    s.shows = OWN_SHOW_ALL;
    s.blend.mode = OWN_BLEND_LIGHTEN;
    s.blend.strength = 8;
    is("lighter", &s, 0, 0xFFFF8080u);
    s.blend.mode = OWN_BLEND_DARKEN;
    is("darker", &s, 0, 0xFF800000u);
    is("only what is on top", &s, 1, W);
    s.blend.strength = 16;
    draws("darkened all the way", &s, ".w");
    s.blend.top = OWN_SHOW_BACKDROP;
    s.shows = 0;
    draws("the backdrop darkened", &s, "..");
}

static void test_clips(void)
{
    own_color red[12], green[12];
    struct own_picture a = { 6, 2, red }, b = { 6, 2, green };
    struct own_screen s = screen(6, 2);

    for (int i = 0; i < 12; i++) {
        red[i] = R;
        green[i] = G;
    }
    s.layers[0] = picture_layer(&a, 0);
    s.layers[1] = picture_layer(&b, 1);
    s.outside.shows = OWN_SHOW_LAYER1;
    draws("no clip, no outside", &s, "rrrrrrrrrrrr");
    s.clips[1] = (struct own_clip) { true, 1, 0, 4, 1, { .shows = OWN_SHOW_LAYER0 } };
    draws("a clip", &s, "grrrgggggggg");
    s.clips[0] = (struct own_clip) { true, 3, 0, 5, 2, { .shows = 0 } };
    draws("the first clip wins", &s, "grr..gggg..g");

    s.clips[0].on = false;
    s.blend = (struct own_blend) { OWN_BLEND_DARKEN, .top = OWN_SHOW_ALL, .strength = 16 };
    draws("a view that does not blend", &s, "grrrgggggggg");
    s.clips[1].inside.blends = true;
    draws("and one that does", &s, "g...gggggggg");
}

static void test_brightness(void)
{
    struct own_screen s = screen(1, 1);

    s.backdrop = R;
    s.brightness = OWN_BRIGHTEST;
    draws("full brightness is white", &s, "w");
    s.brightness = -OWN_BRIGHTEST;
    draws("none is black", &s, ".");
    s.brightness = -OWN_BRIGHTEST / 4;
    is("a quarter darker", &s, 0, 0xFFBF0000u);
}

/* What is behind a layer, for whoever draws that layer again. */
static void test_behind(void)
{
    own_color front[4] = { 0, 0, G, 0 }, middle[4] = { R, 0, R, R }, back[4] = { B, B, B, 0 };
    struct own_picture pictures[3] = { { 4, 1, front }, { 4, 1, middle }, { 4, 1, back } };
    struct own_screen s = screen(4, 1);
    struct own_behind b[4];

    s.backdrop = W;
    for (int i = 0; i < 3; i++) {
        s.layers[i + 1] = picture_layer(&pictures[i], i);
    }
    s.clips[0] = (struct own_clip) { true, 0, 0, 1, 1, { .shows = OWN_SHOW_ALL, .blends = true } };
    s.outside.shows = OWN_SHOW_ALL;
    own_render_rows_behind(&s, 0, 1, out, 2, b);
    if (out[0] != R || out[1] != B || out[2] != G || out[3] != R) {
        printf("  FAIL asking what is behind a layer changes the picture\n");
        failures++;
    }
    /* Pixel 1 has nothing of the layer itself, and it would still be on top. */
    if (!b[0].on_top || !b[1].on_top || b[2].on_top || !b[3].on_top || !b[0].blends || b[1].blends) {
        printf("  FAIL where a layer is on top\n");
        failures++;
    }
    if (b[0].color[0] != B || b[0].from[0] != OWN_SHOW_LAYER3 || b[0].color[1] != W || b[0].from[1] != OWN_SHOW_BACKDROP
        || b[3].color[0] != W || b[3].from[0] != OWN_SHOW_BACKDROP || b[3].from[1] != 0) {
        printf("  FAIL what is behind a layer\n");
        failures++;
    }
    s.outside.shows = OWN_SHOW_ALL & ~OWN_SHOW_LAYER2;
    own_render_rows_behind(&s, 0, 1, out, 2, b);
    if (!b[0].on_top || b[1].on_top || b[3].on_top) {
        printf("  FAIL a layer hidden by a clip is on top\n");
        failures++;
    }
}

/* The 3D view is a picture among the tile layers: anything can be in front of
 * it or behind it, and its half-clear pixels show what is. */
static void test_view_between(void)
{
    own_color front[4] = { G, 0, 0, 0 }, view[4] = { R, R, 0x80FF0000u, 0 }, back[4] = { W, W, W, W };
    struct own_picture a = { 4, 1, front }, b = { 4, 1, view }, c = { 4, 1, back };
    struct own_screen s = screen(4, 1);

    s.layers[0] = picture_layer(&b, 1);
    s.layers[1] = picture_layer(&a, 0);
    s.layers[2] = picture_layer(&c, 2);
    draws("a view between two layers", &s, "grrw");
    s.layers[0].mixes_over = OWN_SHOW_LAYER2;
    is("its clear pixels blend into what is behind", &s, 2, 0xFFFF7F7Fu);
    draws("its solid ones do not change", &(struct own_screen) {
        .width = 2, .height = 1, .lit = true, .shows = OWN_SHOW_ALL,
        .layers = { s.layers[0], s.layers[1], s.layers[2] } }, "gr");

    /* That blend stands in for the screen's. */
    s.blend = (struct own_blend) { OWN_BLEND_DARKEN, .top = OWN_SHOW_ALL, .strength = 16 };
    is("and is the only one it gets", &s, 2, 0xFFFF7F7Fu);
    draws("while the rest gets the screen's", &(struct own_screen) {
        .width = 1, .height = 1, .lit = true, .shows = OWN_SHOW_ALL, .blend = s.blend,
        .layers = { s.layers[0], s.layers[1], s.layers[2] } }, ".");
    s.layers[0].mixes_over = OWN_SHOW_BACKDROP;
    draws("over a layer it does not mix with it is solid", &s, "....");

    /* In front of everything, and behind everything. */
    s.blend.mode = OWN_BLEND_NONE;
    s.layers[0].priority = 0;
    draws("a view in front", &s, "rrrw");
    s.layers[0].priority = 3;
    draws("a view behind", &s, "gwww");
}

/* Rows drawn in any order and any grouping, on a screen wider than a run. */
static void test_rows(void)
{
    static own_color dots[7 * 5], whole[4096];
    struct own_picture p = { 7, 5, dots };
    struct own_screen s = screen(200, 13);

    for (int i = 0; i < 35; i++) {
        dots[i] = K | (own_color)i * 0x030507u;
    }
    s.layers[0] = picture_layer(&p, 0);
    s.layers[0].wraps = true;
    s.layers[0].scroll_x = -300;
    own_render(&s, whole);
    memset(out, 0, sizeof out);
    own_render_rows(&s, 9, 13, out);
    own_render_rows(&s, 0, 4, out);
    own_render_rows(&s, 4, 9, out);
    if (memcmp(out, whole, 200 * 13 * sizeof *out) != 0) {
        printf("  FAIL rows drawn apart are the rows drawn together\n");
        failures++;
    }
    for (int i = 0; i < 200 * 13; i++) {
        if (whole[i] != dots[(i / 200) % 5 * 7 + (i % 200 + 7 * 100 - 300) % 7]) {
            printf("  FAIL a wrapped picture at pixel %d\n", i);
            failures++;
            break;
        }
    }
}

/* What only some rows say: where the layers sit, and what is clipped. */
static void test_rows_of_their_own(void)
{
    own_color dots[4] = { R, G, B, W };
    struct own_picture p = { 4, 1, dots };
    struct own_transform turned = { 0, 0, OWN_ONE, 0, 0, OWN_ONE };
    struct own_row rows[4];
    struct own_screen s = screen(4, 4);

    memset(rows, 0, sizeof rows);
    s.layers[1] = picture_layer(&p, 0);
    s.layers[1].wraps = true;
    s.layers[1].scroll_x = 3;
    draws("every row alike", &s, "wrgbwrgbwrgbwrgb");

    for (int y = 0; y < 4; y++) {
        rows[y].places[1].scroll_x = y;
        rows[y].places[0].scroll_x = 9; /* a layer that is not there */
    }
    s.rows = rows;
    draws("a scroll for each row", &s, "rgbwgbwrbwrgwrgb");

    rows[1].clips[0] = (struct own_clip) { true, 1, 0, 3, 4, { .shows = OWN_SHOW_ALL } };
    rows[2].outside.shows = OWN_SHOW_ALL; /* no clip on, so of no account */
    draws("a clip on one row", &s, "rgbw.bw.bwrgwrgb");
    s.clips[0] = (struct own_clip) { true, 0, 0, 4, 4, { .shows = 0 } };
    draws("in place of the screen's", &s, "rgbw.bw.bwrgwrgb");

    /* A layer that turns takes the row's turn and leaves its scroll alone. */
    memset(rows[1].clips, 0, sizeof rows[1].clips);
    for (int y = 0; y < 4; y++) {
        rows[y].places[1].transform = turned;
        rows[y].places[1].transform.x0 = -y * OWN_ONE;
    }
    s.layers[1].transform = &turned;
    draws("a turn for each row", &s, "rgbwwrgbbwrggbwr");

    rows[3].clips[1] = (struct own_clip) { .on = true, .left = 2, .right = 1 };
    if (own_screen_problem(&s) == NULL) {
        printf("  FAIL a row's clip inside out goes unnoticed\n");
        failures++;
    }
}

/* A sprite of 8x8 whose top row is colours 1 to 8 and the rest see-through. */
static void test_sprites(void)
{
    static uint8_t pixels[2 * OWN_TILE_BYTES];
    own_color colors[32] = { [1] = R, G, B, W, [17] = G, G, G, G }, back[8] = { Y, Y, Y, Y, Y, Y, Y, Y };
    struct own_sheet sheet = { 2, pixels };
    struct own_palette palette = { 32, colors };
    struct own_picture p = { 8, 1, back };
    struct own_sprite sprites[2];
    struct own_screen s = screen(8, 1);
    struct own_sprite *one = &sprites[0], *two = &sprites[1];

    for (int i = 0; i < 4; i++) {
        pixels[i] = i + 1;                      /* rgbw in the first tile's top row */
        pixels[2 * OWN_TILE_BYTES - 1 - i] = 1; /* and four red ends to the second's last */
    }
    *one = (struct own_sprite) { .sheet = &sheet, .cols = 1, .rows = 1, .palette = &palette };
    s.sprites = sprites;
    s.sprite_count = 1;
    draws("a sprite, colour 0 see-through", &s, "rgbw....");
    one->x = 6;
    draws("off the right edge", &s, "......rg");
    one->x = -2;
    draws("off the left", &s, "bw......");
    one->x = 1;
    one->flip_x = true;
    draws("flipped", &s, ".....wbg");
    one->flip_y = true;
    draws("flipped down", &s, "........");
    one->y = -7;
    draws("flipped down, its last row", &s, ".....wbg");
    *one = (struct own_sprite) { .sheet = &sheet, .cols = 1, .rows = 1, .palette = &palette, .first_color = 16 };
    draws("its first colour", &s, "gggg....");
    one->first_color = 0;
    one->rows = 2;
    one->y = -15;
    draws("a tile further down", &s, "....rrrr");
    one->rows = 1;
    one->y = 0;
    s.shows = OWN_SHOW_ALL & ~OWN_SHOW_SPRITES;
    draws("sprites hidden", &s, "........");
    s.shows = OWN_SHOW_ALL;

    /* Among sprites and layers. */
    *two = *one;
    two->first_color = 16;
    two->x = 2;
    s.sprite_count = 2;
    draws("the first listed is nearer", &s, "rgbwgg..");
    one->priority = 1;
    draws("unless its priority is not", &s, "rggggg..");
    s.layers[0] = picture_layer(&p, 0);
    draws("a layer nearer than one", &s, "yyggggyy");
    s.layers[0].priority = 1;
    draws("a sprite is before a layer of its own priority", &s, "rgggggyy");
    s.sprite_count = 1;

    /* Mixing, and what a sprite of its own accord does. */
    s.blend = (struct own_blend) {
        OWN_BLEND_MIX, .top = OWN_SHOW_SPRITES, .under = OWN_SHOW_LAYER0, .top_amount = 16, .under_amount = 16
    };
    is("the screen's blend", &s, 2, W);
    s.blend.mode = OWN_BLEND_NONE;
    is("none", &s, 2, B);
    one->mode = OWN_SPRITE_MIXES;
    is("a sprite that mixes does without", &s, 2, W);
    s.blend.under = OWN_SHOW_LAYER1;
    is("but only over the blend's under", &s, 2, B);
    s.blend = (struct own_blend) { OWN_BLEND_DARKEN, .top = OWN_SHOW_SPRITES, .strength = 16 };
    draws("and is darkened over anything else", &s, "....yyyy");

    /* A clip in the shape of a sprite. */
    s.blend.mode = OWN_BLEND_NONE;
    one->mode = OWN_SPRITE_CLIP;
    one->x = 1;
    draws("a clip sprite is not drawn", &s, "yyyyyyyy");
    s.sprite_clip = (struct own_sprite_clip) { true, { .shows = 0 } };
    s.outside.shows = OWN_SHOW_ALL;
    draws("nothing in its shape", &s, "y....yyy");
    s.sprite_clip.inside.shows = OWN_SHOW_ALL;
    s.outside.shows = 0;
    draws("nothing outside it", &s, ".yyyy...");
    s.clips[0] = (struct own_clip) { true, 0, 0, 3, 1, { .shows = 0 } };
    draws("a rectangle comes before it", &s, "...yy...");
}

static void test_turned_sprites(void)
{
    static uint8_t pixels[OWN_TILE_BYTES];
    own_color colors[8] = { [1] = R, G, B, W, Y };
    struct own_sheet sheet = { 1, pixels };
    struct own_palette palette = { 8, colors };
    struct own_sprite sprite = {
        .sheet = &sheet, .cols = 1, .rows = 1, .palette = &palette, .turned = true, .box_width = 8, .box_height = 8,
        .xx = OWN_ONE, .yy = OWN_ONE
    };
    struct own_screen s = screen(8, 1);

    /* Row 4 is rrggbbww, column 4 yyyyyyyy but for it. */
    for (int i = 0; i < 8; i++) {
        pixels[i * 8 + 4] = 5;
    }
    for (int i = 0; i < 8; i++) {
        pixels[4 * 8 + i] = i / 2 + 1;
    }
    s.sprites = &sprite;
    s.sprite_count = 1;
    sprite.y = -4;
    draws("turned not at all", &s, "rrggbbww");
    sprite.xx = 2 * OWN_ONE;
    draws("half as wide", &s, "..rgbw..");
    sprite.xx = OWN_ONE / 2;
    draws("twice as wide, cut off by its box", &s, "ggggbbbb");
    sprite.box_width = 16;
    sprite.x = -4;
    draws("in a wider box", &s, "ggggbbbb");
    sprite.x = 0;
    draws("which starts further left", &s, "rrrrgggg");
    sprite = (struct own_sprite) {
        .sheet = &sheet, .cols = 1, .rows = 1, .palette = &palette, .turned = true, .box_width = 8, .box_height = 8,
        .xy = OWN_ONE, .yx = OWN_ONE, .y = -4
    };
    draws("a quarter turn", &s, "yyyybyyy");
}

/* Blocks run across the sprites together, over the edge of a run too. */
static void test_sprite_blocks(void)
{
    static uint8_t pixels[OWN_TILE_BYTES];
    own_color colors[16] = { [1] = R, G, B, W, R, G, B, W };
    struct own_sheet sheet = { 1, pixels };
    struct own_palette palette = { 16, colors };
    struct own_sprite sprites[2] = {
        { .sheet = &sheet, .cols = 1, .rows = 1, .palette = &palette, .blocky = true },
        { .sheet = &sheet, .cols = 1, .rows = 1, .palette = &palette, .x = 8 },
    };
    struct own_screen s = screen(16, 1);

    for (int i = 0; i < 8; i++) {
        pixels[i] = pixels[8 + i] = i + 1;
        pixels[16 + i] = 1;
    }
    s.sprites = sprites;
    s.sprite_count = 2;
    s.sprite_mosaic_x = 3;
    draws("a plain sprite beside a blocky one", &s, "rrrwwwbbrgbwrgbw");
    s.sprite_mosaic_x = 0;
    s.sprite_mosaic_y = 3;
    sprites[0].y = -2;
    s.sprite_count = 1;
    draws("a block down starts at the screen's row", &s, "rrrrrrrr........");
    sprites[0].y = 1;
    s.height = 3;
    draws("or at the sprite's first", &s, "................rgbwrgbw........rgbwrgbw........");

    s = screen(OWN_CLASSIC_WIDTH, 1);
    s.sprites = sprites;
    s.sprite_count = 1;
    s.sprite_mosaic_x = 5;
    sprites[0].y = 0;
    sprites[0].x = 60;
    is("a block over the edge of a run", &s, 64, R);
}

int main(void)
{
    test_sprites();
    test_turned_sprites();
    test_sprite_blocks();
    test_rows_of_their_own();
    test_screen();
    test_tiles();
    test_big_palette();
    test_priority();
    test_blend();
    test_clips();
    test_brightness();
    test_behind();
    test_view_between();
    test_rows();
    printf("own_render: %s\n", failures ? "FAILED" : "all checks passed");
    return failures != 0;
}
