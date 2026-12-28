#include "own_scene.h"

#include <stdio.h>
#include <string.h>

static int failures;

static void expect(int line, const struct own_screen *s, const char *want)
{
    const char *got = own_screen_problem(s);

    if ((got == NULL) != (want == NULL) || (got != NULL && strstr(got, want) == NULL)) {
        printf("  FAIL %s:%d: wanted \"%s\", got \"%s\"\n", __FILE__, line, want ? want : "no problem",
            got ? got : "no problem");
        failures++;
    }
}

#define CHECK(x) \
    do { \
        if (!(x)) { \
            printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); \
            failures++; \
        } \
    } while (0)

/* Breaks one thing, checks that it is named, and puts it back. */
#define BREAK(place, value, want) \
    do { \
        __typeof__(place) kept = (place); \
        (place) = (value); \
        expect(__LINE__, s, want); \
        (place) = kept; \
        expect(__LINE__, s, NULL); \
    } while (0)

int main(void)
{
    static struct own_scene scene;
    struct own_screen *s = &scene.screens[OWN_SCREEN_MAIN];

    own_scene_init(&scene);
    CHECK(scene.top == OWN_SCREEN_MAIN);
    for (int i = 0; i < OWN_SCREENS; i++) {
        CHECK(scene.screens[i].width == 256 && scene.screens[i].height == 192);
        CHECK(scene.screens[i].lit && scene.screens[i].shows == 0);
        expect(__LINE__, &scene.screens[i], NULL);
    }

    /* A layer of 2x1 tiles in the second of two 16-colour palettes, and a
     * picture, on a screen no DS had. */
    uint8_t pixels[2 * OWN_TILE_BYTES] = { 0 };
    struct own_cell cells[2] = { { .tile = 0, .palette = 1 }, { .tile = 1, .palette = 1, .flip_x = true } };
    own_color colors[32] = { 0 }, dots[6] = { 0 };
    struct own_sheet sheet = { 2, pixels };
    struct own_map map = { 2, 1, cells };
    struct own_palette palette = { 32, colors };
    struct own_picture picture = { 3, 2, dots };

    pixels[OWN_TILE_BYTES] = 15;
    s->width = 1280;
    s->height = 720;
    s->layers[0] = (struct own_layer) { .kind = OWN_LAYER_PICTURE, .picture = &picture };
    s->layers[3] = (struct own_layer) {
        .kind = OWN_LAYER_TILES, .sheet = &sheet, .map = &map, .palette = &palette, .palette_size = 16
    };
    expect(__LINE__, s, NULL);

    BREAK(s->width, 0, "no size");
    BREAK(s->brightness, OWN_BRIGHTEST + 1, "brightness");
    BREAK(s->brightness, -OWN_BRIGHTEST - 1, "brightness");
    BREAK(s->blend.mode, 9, "no known mode");
    BREAK(s->blend.under_amount, OWN_FULL + 1, "blend amount");
    BREAK(s->clips[1], ((struct own_clip) { .on = true, .left = 5, .right = 4 }), "inside out");

    BREAK(s->layers[0].kind, 9, "no known kind");
    BREAK(s->layers[0].picture, NULL, "no picture");
    BREAK(s->layers[0].mosaic_y, -1, "mosaic");
    BREAK(s->layers[3].sheet, NULL, "no tiles");
    BREAK(s->layers[3].map, NULL, "no map");
    BREAK(s->layers[3].palette, NULL, "no palette");
    BREAK(s->layers[3].palette_size, 32, "not 16 or 256");
    BREAK(cells[1].tile, 2, "past the end");
    BREAK(cells[1].palette, 2, "colour");
    BREAK(pixels[OWN_TILE_BYTES], 16, "colour");

    /* Colour 0 is see-through, so it needs no colour behind it. */
    pixels[OWN_TILE_BYTES] = 0;
    palette.colors = 0;
    expect(__LINE__, s, NULL);

    printf("own_scene: %s\n", failures ? "FAILED" : "all checks passed");
    return failures != 0;
}
