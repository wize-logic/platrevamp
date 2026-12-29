#include "own_scene.h"

#include <stddef.h>

void own_scene_init(struct own_scene *scene)
{
    *scene = (struct own_scene) { .top = OWN_SCREEN_MAIN };

    for (int i = 0; i < OWN_SCREENS; i++) {
        struct own_screen *s = &scene->screens[i];

        s->width = OWN_CLASSIC_WIDTH;
        s->height = OWN_CLASSIC_HEIGHT;
        s->lit = true;
    }
}

static bool in_range(int value, int low, int high)
{
    return value >= low && value <= high;
}

static const char *tiles_problem(const struct own_layer *l)
{
    const struct own_sheet *sheet = l->sheet;
    const struct own_map *map = l->map;
    const struct own_palette *palette = l->palette;

    if (sheet == NULL || sheet->tiles < 1 || sheet->pixels == NULL)
        return "a tile layer has no tiles";
    if (map == NULL || map->cols < 1 || map->rows < 1 || map->cells == NULL)
        return "a tile layer has no map";
    if (palette == NULL || palette->color == NULL)
        return "a tile layer has no palette";
    if (l->palette_size != 16 && l->palette_size != 256)
        return "a tile layer's palette size is not 16 or 256";

    for (size_t i = 0; i < (size_t)map->cols * map->rows; i++) {
        const struct own_cell *cell = &map->cells[i];
        int first = cell->palette * l->palette_size;

        if (cell->tile >= sheet->tiles)
            return "a map cell names a tile past the end of its sheet";

        const uint8_t *pixels = &sheet->pixels[(size_t)cell->tile * OWN_TILE_BYTES];
        for (int p = 0; p < OWN_TILE_BYTES; p++) {
            if (pixels[p] >= l->palette_size || (pixels[p] != 0 && first + pixels[p] >= palette->colors))
                return "a tile uses a colour its palette does not have";
        }
    }
    return NULL;
}

static const char *layer_problem(const struct own_layer *l)
{
    if (l->kind == OWN_LAYER_EMPTY)
        return NULL;
    if (l->mosaic_x < 0 || l->mosaic_y < 0)
        return "a layer's mosaic is negative";
    if (l->kind == OWN_LAYER_TILES)
        return tiles_problem(l);
    if (l->kind != OWN_LAYER_PICTURE)
        return "a layer is of no known kind";
    if (l->picture == NULL || l->picture->width < 1 || l->picture->height < 1 || l->picture->pixels == NULL)
        return "a picture layer has no picture";
    return NULL;
}

static const char *sprite_problem(const struct own_sprite *p)
{
    const struct own_sheet *sheet = p->sheet;

    if (!in_range(p->mode, OWN_SPRITE_PLAIN, OWN_SPRITE_CLIP))
        return "a sprite is of no known mode";
    if (sheet == NULL || sheet->pixels == NULL)
        return "a sprite has no tiles";
    if (p->cols < 1 || p->rows < 1 || (p->turned && (p->box_width < 1 || p->box_height < 1)))
        return "a sprite has no size";
    if (p->tile < 0 || p->cols * p->rows > sheet->tiles - p->tile)
        return "a sprite names a tile past the end of its sheet";
    if (p->palette == NULL || p->palette->color == NULL)
        return "a sprite has no palette";

    const uint8_t *pixels = &sheet->pixels[(size_t)p->tile * OWN_TILE_BYTES];
    for (size_t i = 0; i < (size_t)p->cols * p->rows * OWN_TILE_BYTES; i++) {
        if (pixels[i] != 0 && !in_range(p->first_color + pixels[i], 0, p->palette->colors - 1))
            return "a sprite uses a colour its palette does not have";
    }
    return NULL;
}

static bool clips_problem(const struct own_clip clips[OWN_CLIPS])
{
    for (int i = 0; i < OWN_CLIPS; i++) {
        if (clips[i].on && (clips[i].left > clips[i].right || clips[i].top > clips[i].bottom))
            return true;
    }
    return false;
}

const char *own_screen_problem(const struct own_screen *s)
{
    const struct own_blend *blend = &s->blend;

    if (s->width < 1 || s->height < 1)
        return "the screen has no size";
    if (!in_range(s->brightness, -OWN_BRIGHTEST, OWN_BRIGHTEST))
        return "the brightness is out of range";
    if (!in_range(blend->mode, OWN_BLEND_NONE, OWN_BLEND_DARKEN))
        return "the blend is of no known mode";
    if (!in_range(blend->top_amount, 0, OWN_FULL) || !in_range(blend->under_amount, 0, OWN_FULL)
        || !in_range(blend->strength, 0, OWN_FULL))
        return "a blend amount is out of range";

    if (clips_problem(s->clips))
        return "a clip is inside out";
    for (int y = 0; s->rows != NULL && y < s->height; y++) {
        if (clips_problem(s->rows[y].clips))
            return "a row's clip is inside out";
    }
    for (int i = 0; i < OWN_LAYERS; i++) {
        const char *problem = layer_problem(&s->layers[i]);

        if (problem != NULL)
            return problem;
    }
    if (s->sprite_mosaic_x < 0 || s->sprite_mosaic_y < 0)
        return "the sprites' mosaic is negative";
    if (s->sprite_count < 0 || (s->sprite_count > 0 && s->sprites == NULL))
        return "the screen has no sprites where it says so";
    for (int i = 0; i < s->sprite_count; i++) {
        const char *problem = sprite_problem(&s->sprites[i]);

        if (problem != NULL)
            return problem;
    }
    return NULL;
}
