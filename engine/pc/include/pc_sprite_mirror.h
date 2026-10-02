/* pc port: a battler's OBJ image follows its texture -- pc/src/pc_sprite_mirror.c. */
#ifndef PC_SPRITE_MIRROR_H
#define PC_SPRITE_MIRROR_H

#include <nitro.h>

struct PokemonSprite;

/* The battle's OBJ-tiled image of `sprite` (its PokemonSpriteData tiles, 3200
 * bytes), kept equal to frame 0 of whatever sheet the sprite manager buffers
 * for the sprite from now on. NULL lets go of it. */
void pc_sprite_mirror_set(struct PokemonSprite *sprite, u8 *tiles);

/* Called by the sprite manager with the decrypted sheet it has just buffered. */
void pc_sprite_mirror_refresh(struct PokemonSprite *sprite, const u8 *raw);

/* A script's copy of the sprite lives at this OBJ character address: every new
 * image is queued into it for the same VBlank the texture goes up in. */
void pc_sprite_mirror_attach(struct PokemonSprite *sprite, u32 objCharAddr);
void pc_sprite_mirror_detach(struct PokemonSprite *sprite, u32 objCharAddr);

/* The sprite is gone. */
void pc_sprite_mirror_forget(struct PokemonSprite *sprite);

#endif
