/*
 * ds_check.c -- our 2D against every frame the game draws.
 *
 * Two questions, asked of each screen:
 *
 *   PC_OWN_CHECK=DIR    does own_render draw what the DS renderer draws? The
 *                       scene is read back from the DS's own registers and
 *                       memory (ds_screen.c), so only the drawing can differ.
 *   PC_SCENE_CHECK=DIR  does the scene the adapters keep (game_scene.c) hold
 *                       what the DS was told? What differs is something the
 *                       game set and no adapter heard, and the report says
 *                       which part of the scene it was.
 *
 * The DS rounds in 6 bits a channel and we in 8, so a channel may be off by
 * TOLERANCE; more is a difference. The first is reported pixel by pixel and
 * written to DIR as two pictures.
 */
#include <nitro.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ds_screen.h"
#include "game_scene.h"
#include "own_render.h"
#include "pc_gpu2d.h"

/* Two of the DS's steps: one for a blend and one for the brightness. */
#define TOLERANCE 9
#define PIXELS (OWN_CLASSIC_WIDTH * OWN_CLASSIC_HEIGHT)
#define REASONS 8
/* Finding out which part is wrong takes a drawing of each, so not every time. */
#define BLAME_EVERY 32

extern u32 pc_os_vblank_count; /* the number a dumped frame carries */

/* The parts of a screen, each of which can be taken from another. */
enum part {
    PART_SHOWN,
    PART_PLACE,
    PART_TILES,
    PART_MAP,
    PART_COLORS,
    PART_SPRITES,
    PART_BLEND,
    PART_CLIPS,
    PART_BRIGHTNESS,
    PARTS,
};

static const char *const PART_NAMES[PARTS] = {
    "which layers show", "layer settings", "tiles", "maps", "colours", "sprites", "blending", "clip windows", "brightness"
};

struct tally {
    const char *name, *dir;
    struct {
        const char *why;
        unsigned long screens;
    } skipped[REASONS];
    unsigned long same, close, wrong, with3D, withSprites;
    unsigned long lookedAt, blamed[PARTS], blamedOnNone;
    int worstClose;
};

static struct tally sRenderer = { .name = "own-check" }, sScene = { .name = "scene-check" };

/* The DS's picture, the scene read back from the DS, and that scene drawn. */
static u32 sTheirs[PIXELS];
static struct own_screen sRead;

static int channel_gap(u32 a, u32 b)
{
    int worst = 0;

    for (int shift = 0; shift < 24; shift += 8) {
        int gap = abs((int)(a >> shift & 255) - (int)(b >> shift & 255));

        worst = gap > worst ? gap : worst;
    }
    return worst;
}

/* How many pixels differ, the first of them, and the largest gap of all. */
static int compare(const u32 *theirs, const u32 *ours, int *first, int *worst)
{
    int off = 0;

    *worst = 0;
    for (int i = 0; i < PIXELS; i++) {
        int gap = theirs[i] == (ours[i] & 0xFFFFFF) ? 0 : channel_gap(theirs[i], ours[i]);

        *worst = gap > *worst ? gap : *worst;
        if (gap > TOLERANCE && off++ == 0) {
            *first = i;
        }
    }
    return off;
}

static void write_picture(const struct tally *t, const char *name, const u32 *pixels)
{
    char path[512];
    FILE *f;

    snprintf(path, sizeof(path), "%s/%s.ppm", t->dir, name);
    f = fopen(path, "wb");
    if (f == NULL) {
        return;
    }
    fprintf(f, "P6 %d %d 255\n", OWN_CLASSIC_WIDTH, OWN_CLASSIC_HEIGHT);
    for (int i = 0; i < PIXELS; i++) {
        fputc(pixels[i] >> 16, f);
        fputc(pixels[i] >> 8, f);
        fputc(pixels[i], f);
    }
    fclose(f);
}

static void skip(struct tally *t, const char *why)
{
    int i = 0;

    while (i < REASONS - 1 && t->skipped[i].why != NULL && strcmp(t->skipped[i].why, why) != 0) {
        i++;
    }
    t->skipped[i].why = why;
    t->skipped[i].screens++;
}

/* ---- which part of a scene is to blame ------------------------------- */

static void take_part(struct own_screen *to, const struct own_screen *from, enum part part)
{
    const uint32_t shown = to->shows;

    switch (part) {
    case PART_SHOWN:
        to->shows = from->shows;
        to->lit = from->lit;
        break;
    case PART_COLORS:
        to->backdrop = from->backdrop;
        break;
    case PART_BLEND:
        to->blend = from->blend;
        break;
    case PART_CLIPS:
        memcpy(to->clips, from->clips, sizeof(to->clips));
        to->sprite_clip = from->sprite_clip;
        to->outside = from->outside;
        break;
    case PART_SPRITES:
        to->sprites = from->sprites;
        to->sprite_count = from->sprite_count;
        to->sprite_mosaic_x = from->sprite_mosaic_x;
        to->sprite_mosaic_y = from->sprite_mosaic_y;
        break;
    case PART_BRIGHTNESS:
        to->brightness = from->brightness;
        break;
    default:
        break;
    }
    for (int i = 0; i < OWN_LAYERS; i++) {
        struct own_layer *t = &to->layers[i];
        const struct own_layer *f = &from->layers[i];

        /* A hidden layer was not read back, so there is nothing to compare. */
        if (!(shown >> i & 1)) {
            if (part == PART_SHOWN && (to->shows >> i & 1)) {
                *t = *f;
            }
            continue;
        }
        switch (part) {
        case PART_PLACE: {
            struct own_layer kept = *t;

            *t = *f;
            t->sheet = kept.sheet;
            t->map = kept.map;
            t->palette = kept.palette;
            break;
        }
        case PART_TILES:
            t->sheet = f->sheet;
            break;
        case PART_MAP:
            t->map = f->map;
            break;
        case PART_COLORS:
            t->palette = f->palette;
            break;
        default:
            break;
        }
    }
}

/* Each part of `scene` put into the DS's screen by itself: the ones that spoil
 * it are the ones that are wrong. */
static u32 blame(struct tally *t, const struct own_screen *scene)
{
    static u32 trial[PIXELS];
    u32 parts = 0;

    t->lookedAt++;
    for (int part = 0; part < PARTS; part++) {
        struct own_screen mixed = sRead;
        int first, worst;

        take_part(&mixed, scene, part);
        /* A map and tiles of different layouts do not go together at all. */
        if (own_screen_problem(&mixed) != NULL) {
            parts |= 1 << part;
        } else {
            own_render(&mixed, trial);
            if (compare(sTheirs, trial, &first, &worst) != 0) {
                parts |= 1 << part;
            }
        }
        t->blamed[part] += parts >> part & 1;
    }
    t->blamedOnNone += parts == 0;
    return parts;
}

/* The settings of the layers on show that are not the DS's. */
static void tell_layers(const struct tally *t, const struct own_screen *scene)
{
    for (int i = 0; i < OWN_LAYERS; i++) {
        const struct own_layer *d = &sRead.layers[i], *o = &scene->layers[i];

        if (!(sRead.shows >> i & 1)) {
            continue;
        }
        fprintf(stderr, "%s:   layer %d, DS and ours: kind %d %d, priority %d %d, at %d,%d %d,%d, turned %d %d, "
            "wraps %d %d, mosaic %d %d\n", t->name, i, d->kind, o->kind, d->priority, o->priority, d->scroll_x,
            d->scroll_y, o->scroll_x & 511, o->scroll_y & 511, d->transform != NULL, o->transform != NULL, d->wraps,
            o->wraps, d->mosaic_x, o->mosaic_x);
    }
}

/* ---------------------------------------------------------------------- */

static void judge(struct tally *t, int engine, const struct own_screen *s)
{
    static u32 ours[PIXELS];
    int first = 0, worst, off;
    u32 parts;

    own_render(s, ours);
    off = compare(sTheirs, ours, &first, &worst);
    t->with3D += s->layers[0].kind == OWN_LAYER_PICTURE && (s->shows & OWN_SHOW_LAYER0);
    t->withSprites += s->sprite_count != 0 && (s->shows & OWN_SHOW_SPRITES);
    if (off == 0) {
        t->same += worst == 0;
        t->close += worst != 0;
        t->worstClose = worst > t->worstClose ? worst : t->worstClose;
        return;
    }
    parts = t == &sScene && t->wrong % BLAME_EVERY == 0 ? blame(t, s) : 0;
    t->wrong++;
    if (t->wrong > 1) {
        return;
    }
    fprintf(stderr, "%s: first difference: frame %u, %s screen, pixel %d,%d: DS %06x, ours %06x\n", t->name,
        pc_os_vblank_count, engine == 0 ? "main" : "sub", first % OWN_CLASSIC_WIDTH, first / OWN_CLASSIC_WIDTH,
        (unsigned)sTheirs[first], (unsigned)(ours[first] & 0xFFFFFF));
    fprintf(stderr, "%s:   %d pixels in all, up to %d; blend %d shows %02x\n", t->name, off, worst, s->blend.mode,
        (unsigned)s->shows);
    for (int i = 0; i < PARTS; i++) {
        if (parts >> i & 1) {
            fprintf(stderr, "%s:   the scene's %s\n", t->name, PART_NAMES[i]);
        }
    }
    if (parts >> PART_PLACE & 1) {
        tell_layers(t, s);
    }
    for (int i = 0; i < OWN_CLIPS; i++) {
        const struct own_clip *c = &s->clips[i];

        fprintf(stderr, "%s:   clip %d %s %d,%d to %d,%d shows %02x%s\n", t->name, i, c->on ? "on" : "off", c->left,
            c->top, c->right, c->bottom, (unsigned)c->inside.shows, c->inside.blends ? " blends" : "");
    }
    write_picture(t, "ds", sTheirs);
    write_picture(t, "own", ours);
}

static void check(int engine)
{
    const char *problem = ds_screen_read(engine, &sRead);
    const struct own_screen *scene;

    if (problem == NULL) {
        problem = own_screen_problem(&sRead);
    }
    if (problem != NULL) {
        if (sRenderer.dir != NULL) {
            skip(&sRenderer, problem);
        }
        if (sScene.dir != NULL) {
            skip(&sScene, problem);
        }
        return;
    }
    pc_gpu2d_layers(engine, sTheirs);
    if (sRenderer.dir != NULL) {
        judge(&sRenderer, engine, &sRead);
    }
    if (sScene.dir != NULL) {
        scene = game_scene_ready(engine);
        problem = scene == NULL ? "too much memory" : own_screen_problem(scene);
        if (problem != NULL) {
            skip(&sScene, problem);
        } else {
            judge(&sScene, engine, scene);
        }
    }
}

static void tell(const struct tally *t)
{
    if (t->dir == NULL) {
        return;
    }
    fprintf(stderr, "%s: %lu screens the same, %lu within rounding (up to %d), %lu WRONG; %lu had the 3D view, %lu sprites\n",
        t->name, t->same, t->close, t->worstClose, t->wrong, t->with3D,
        t->withSprites);
    for (int i = 0; i < PARTS; i++) {
        if (t->blamed[i] != 0) {
            fprintf(stderr, "%s: %lu of %lu looked into were wrong in: %s\n", t->name, t->blamed[i], t->lookedAt,
                PART_NAMES[i]);
        }
    }
    if (t->blamedOnNone != 0) {
        fprintf(stderr, "%s: %lu of %lu only with parts together\n", t->name, t->blamedOnNone, t->lookedAt);
    }
    for (int i = 0; i < REASONS && t->skipped[i].why != NULL; i++) {
        fprintf(stderr, "%s: %lu skipped: %s\n", t->name, t->skipped[i].screens, t->skipped[i].why);
    }
}

static void report(void)
{
    tell(&sRenderer);
    tell(&sScene);
}

void ds_check_install(void)
{
    sRenderer.dir = getenv("PC_OWN_CHECK");
    sScene.dir = getenv("PC_SCENE_CHECK");
    if (sRenderer.dir != NULL || sScene.dir != NULL) {
        pc_gpu2d_set_observer(check);
        atexit(report);
    }
}
