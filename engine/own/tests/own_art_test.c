/* own_art.c, and own_ds_art.c on small files made here. */
#include "own_art.h"
#include "own_ds_art.h"
#include "own_unpack.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

#define CHECK(x) \
    do { \
        if (!(x)) { \
            printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); \
            failures++; \
        } \
    } while (0)

/* ---- files --------------------------------------------------------------- */

static uint8_t file[512];
static size_t end;

static void put(int bytes, uint32_t value)
{
    for (; bytes > 0; bytes--, value >>= 8) {
        file[end++] = (uint8_t)value;
    }
}

/* A file with one block, whose length is filled in by finish(). */
static void begin(const char *kind, const char *block)
{
    memset(file, 0, sizeof file);
    memcpy(file, kind, 4);
    file[12] = 16;
    file[14] = 1;
    memcpy(file + 16, block, 4);
    end = 24;
}

static void finish(void)
{
    file[20] = (uint8_t)(end - 16);
    file[21] = (uint8_t)((end - 16) >> 8);
}

/* Cut short anywhere, a file is refused, and nothing past its end is read:
 * each cut is in a piece of memory its own size, for a checker to watch. */
#define REFUSES_EVERY_CUT(type, load, unload, ...) \
    for (size_t cut = 0; cut < end; cut++) { \
        uint8_t *part = malloc(cut + !cut); \
        type out; \
        memcpy(part, file, cut); \
        if (load(part, cut, &out __VA_ARGS__) == NULL) { \
            cuts_taken++; \
            unload(&out); \
        } \
        free(part); \
    }

static void test_sheet(void)
{
    struct own_sheet sheet;
    int bits, cuts_taken = 0;

    begin("RGCN", "RAHC");
    put(2, 1), put(2, 2), put(4, 3), put(4, 0), put(4, 0), put(4, 64), put(4, 24);
    for (int i = 0; i < 64; i++) {
        put(1, i == 32 ? 0x21 : 0);
    }
    finish();
    CHECK(own_ds_load_sheet(file, end, &sheet, &bits) == NULL && bits == 4 && sheet.tiles == 2);
    CHECK(sheet.pixels[64] == 1 && sheet.pixels[65] == 2 && sheet.pixels[66] == 0);
    own_ds_free_sheet(&sheet);
    CHECK(own_ds_load_palette(file, end, &(struct own_palette) { 0 }) != NULL);
    REFUSES_EVERY_CUT(struct own_sheet, own_ds_load_sheet, own_ds_free_sheet, , &bits)
    CHECK(cuts_taken == 0);

    /* The same bytes as rows of pixels right across both tiles: byte 32 is the
     * first of row 4. */
    file[24 + 12] = 1;
    CHECK(own_ds_load_sheet(file, end, &sheet, &bits) == NULL && sheet.pixels[32] == 1 && sheet.pixels[33] == 2);
    own_ds_free_sheet(&sheet);
}

static void test_palette(void)
{
    struct own_palette palette;
    int cuts_taken = 0;

    begin("RLCN", "TTLP");
    put(4, 3), put(4, 0), put(4, 4), put(4, 16), put(2, 0x001F), put(2, 0x7C00);
    finish();
    CHECK(own_ds_load_palette(file, end, &palette) == NULL && palette.colors == 2);
    CHECK(palette.color[0] == own_unpack_color(0x001F) && palette.color[1] == own_unpack_color(0x7C00));
    own_ds_free_palette(&palette);
    REFUSES_EVERY_CUT(struct own_palette, own_ds_load_palette, own_ds_free_palette)
    CHECK(cuts_taken == 2); /* one colour is still a palette */
}

/* Two frames: one block of 16x8 at -8,-4, and two, one of them turning. */
static void write_frames(void)
{
    begin("RECN", "KBEC");
    put(2, 2), put(2, 0), put(4, 24), put(4, 1), put(4, 0), put(4, 0), put(4, 0);
    put(2, 1), put(2, 0), put(4, 0);
    put(2, 2), put(2, 0), put(4, 6);
    put(2, 0x4000 | (-4 & 255)), put(2, 0x1000 | (-8 & 511)), put(2, 0x3000 | 0x400 | 2);
    put(2, 0), put(2, 0), put(2, 0);
    put(2, 0x300 | 0x400), put(2, 5), put(2, 0);
    finish();
}

static void test_frames(struct own_frames *frames)
{
    const struct own_part *part;
    int cuts_taken = 0;

    write_frames();
    CHECK(own_ds_load_frames(file, end, frames) == NULL && frames->count == 2);
    REFUSES_EVERY_CUT(struct own_frames, own_ds_load_frames, own_ds_free_frames)
    CHECK(cuts_taken == 0);
    CHECK(frames->frame[0].parts == 1 && frames->frame[1].parts == 2);
    part = &frames->frame[0].part[0];
    CHECK(part->x == -8 && part->y == -4 && part->cols == 2 && part->rows == 1);
    CHECK(part->tile == 4 && part->palette == 3 && part->priority == 1 && part->flip_x && !part->flip_y);
    CHECK(!part->turns && part->mode == OWN_SPRITE_PLAIN);
    part = &frames->frame[1].part[1];
    CHECK(part->x == 5 && part->turns && part->roomy && part->mode == OWN_SPRITE_MIXES);
}

static void test_anims(const struct own_frames *frames)
{
    struct own_anims anims;
    const struct own_step *step;
    struct own_timeline line;
    int cuts_taken = 0;

    begin("RNAN", "KNBA");
    put(2, 2), put(2, 3), put(4, 24), put(4, 56), put(4, 80), put(4, 0), put(4, 0);
    put(2, 2), put(2, 1), put(4, 0x10000), put(4, 2), put(4, 0);
    put(2, 1), put(2, 0), put(4, 0x10001), put(4, 1), put(4, 16);
    put(4, 0), put(4, 7);
    put(4, 2), put(4, 9);
    put(4, 4), put(4, 1);
    put(2, 1), put(2, 0);
    put(2, 1), put(2, 0x4000), put(4, 8192), put(4, 2048), put(2, -3), put(2, 6);
    finish();
    CHECK(own_ds_load_anims(file, end, &anims) == NULL && anims.count == 2);
    CHECK(anims.anim[0].mode == OWN_PLAY_LOOP && anims.anim[0].steps == 2 && anims.anim[0].again == 1);
    step = &anims.anim[0].step[0];
    CHECK(step->frame == 1 && step->ticks == 7 && !step->pose.turns && step->pose.scale_x == 4096);
    step = &anims.anim[1].step[0];
    CHECK(step->frame == 1 && step->pose.turns && step->pose.turn == 0x4000 && step->pose.scale_x == 8192);
    CHECK(step->pose.scale_y == 2048 && step->pose.x == -3 && step->pose.y == 6);
    line = own_anim_timeline(&anims.anim[0]);
    CHECK(line.ticks(line.of, 1) == 9);
    REFUSES_EVERY_CUT(struct own_anims, own_ds_load_anims, own_ds_free_anims)
    CHECK(cuts_taken == 0);

    CHECK(own_art_problem(&anims, frames, NULL, NULL) == NULL);
    CHECK(own_art_problem(&anims, &(struct own_frames) { 1, frames->frame }, NULL, NULL) != NULL);
    CHECK(own_art_problem(&anims, frames, &(struct own_sheet) { 5, NULL }, NULL) != NULL);
    CHECK(own_art_problem(&anims, frames, &(struct own_sheet) { 6, NULL }, NULL) == NULL);
    CHECK(own_art_problem(&anims, frames, NULL, &(struct own_palette) { 48, NULL }) != NULL);
    own_ds_free_anims(&anims);
}

/* Files that lie about themselves are refused or read, and never overrun. */
static void test_nonsense(void)
{
    uint32_t seed = 1;

    for (int round = 0; round < 50000; round++) {
        struct own_frames frames;
        uint8_t *part;

        if (round % 5000 == 0) {
            write_frames();
        }
        part = malloc(end);
        memcpy(part, file, end);
        for (int i = 0; i < 3; i++) {
            seed = seed * 1103515245 + 12345;
            part[16 + (seed >> 16) % (end - 16)] = (uint8_t)(seed >> 8);
        }
        if (own_ds_load_frames(part, end, &frames) == NULL) {
            own_ds_free_frames(&frames);
        }
        free(part);
    }
}

/* ---- placing ------------------------------------------------------------- */

#define ONE 4096

static void lands(int line, const struct own_part *part, const struct own_spot *spot, enum own_turning turning, int flip,
    int x, int y)
{
    const struct own_sprite s = own_place_part(part, spot, turning, flip & 1, flip & 2);

    if (s.x != x || s.y != y) {
        printf("  FAIL %s:%d: wanted %d,%d, got %d,%d\n", __FILE__, line, x, y, s.x, s.y);
        failures++;
    }
}

#define LANDS(...) lands(__LINE__, &part, &spot, __VA_ARGS__)

static void test_places(void)
{
    struct own_part part = { .x = -7, .y = -12, .cols = 2, .rows = 2 };
    struct own_spot spot = own_spot_at(100 * ONE, 50 * ONE);
    struct own_sprite s;

    LANDS(OWN_TURN_AS_DRAWN, 0, 93, 38);
    LANDS(OWN_TURN_AS_DRAWN, 1, 91, 38);
    LANDS(OWN_TURN_AS_DRAWN, 2, 93, 46);
    CHECK(own_place_part(&part, &spot, OWN_TURN_AS_DRAWN, true, false).flip_x);
    part.flip_x = true;
    CHECK(!own_place_part(&part, &spot, OWN_TURN_AS_DRAWN, true, false).flip_x);
    part.flip_x = false;

    /* Twice as wide, about the spot: the middle goes twice as far. */
    own_spot_scale(&spot, 2 * ONE, ONE);
    LANDS(OWN_TURN_ALL, 0, 94, 38);
    LANDS(OWN_TURN_ALL_ROOMY, 0, 86, 30);
    LANDS(OWN_TURN_ALL, 1, 94, 38);
    s = own_place_part(&part, &spot, OWN_TURN_ALL_ROOMY, false, false);
    CHECK(s.turned && s.box_width == 32 && s.xx == OWN_ONE / 2 && s.xy == 0 && s.yx == 0 && s.yy == OWN_ONE);
    s = own_place_part(&part, &spot, OWN_TURN_AS_DRAWN, false, false);
    CHECK(!s.turned && s.x == 94); /* moved, though it does not turn itself */
    part.turns = true;
    CHECK(own_place_part(&part, &spot, OWN_TURN_AS_DRAWN, false, false).turned);

    /* A quarter turn takes the right of a frame to its bottom. */
    part = (struct own_part) { .x = 6, .y = -4, .cols = 1, .rows = 1 };
    spot = own_spot_at(100 * ONE, 50 * ONE);
    own_spot_turn(&spot, 0x4000);
    LANDS(OWN_TURN_ALL, 0, 96, 56);

    /* A pose moves a mirrored frame the other way. */
    spot = own_spot_at(0, 0);
    own_spot_pose(&spot, &(struct own_pose) { .x = 3, .y = 5, .scale_x = ONE, .scale_y = ONE }, true, false);
    CHECK(spot.x == -3 * ONE && spot.y == 5 * ONE && spot.plain);
}

int main(void)
{
    struct own_frames frames;

    test_sheet();
    test_palette();
    test_frames(&frames);
    test_anims(&frames);
    own_ds_free_frames(&frames);
    test_nonsense();
    test_places();
    printf("own_art: %s\n", failures ? "FAILED" : "all checks passed");
    return failures != 0;
}
