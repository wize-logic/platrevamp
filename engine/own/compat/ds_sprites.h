/*
 * ds_sprites.h -- the DS's list of 128 sprites, as an own_screen's sprites.
 */
#ifndef DS_SPRITES_H
#define DS_SPRITES_H

#include <nitro.h>

#include "own_scene.h"

/* Where they are read from: the DS, or what the scene has kept. */
struct ds_sprite_source {
    const u16 *list; /* 128 times three settings, and a quarter of a turn */
    const u8 *tiles;
    u32 tilesMask;
    u32 layout; /* a GXOBJVRamModeChar */
    const struct own_palette *palette;
    const struct own_palette *deepPalette; /* 16 times 256 colours, or NULL */
};

struct ds_sprites {
    struct own_sprite *list; /* room for each to be on the screen twice */
    struct own_sheet sheet;
    uint8_t *pixels;
};

/*
 * Puts every sprite that reaches the screen in `to`, and to->list in `screen`.
 * NULL, or what one of them needs that a scene has no word for.
 */
const char *ds_sprites_read(struct ds_sprites *to, const struct ds_sprite_source *from, struct own_screen *screen);

/* Whether any of the 128 reaches the screen, see-through or not. */
BOOL ds_sprites_any(const u16 *list);

#endif /* DS_SPRITES_H */
