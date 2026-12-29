/*
 * own_ds_art.h -- the DS's sprite files, read into our own form.
 *
 * Takes a whole file, already uncompressed. Each loader answers NULL and fills
 * in `out`, or says what is wrong with the file and leaves nothing to free.
 * What it filled in stays good after the file is gone, until it is freed.
 */
#ifndef OWN_DS_ART_H
#define OWN_DS_ART_H

#include <stddef.h>

#include "own_art.h"

/* Tiles (NCGR), and how many bits a pixel they had, 4 or 8. */
const char *own_ds_load_sheet(const void *file, size_t size, struct own_sheet *out, int *bits);
/* Colours (NCLR). */
const char *own_ds_load_palette(const void *file, size_t size, struct own_palette *out);
/* Frames (NCER). Their tiles are counted as the sheet's are. */
const char *own_ds_load_frames(const void *file, size_t size, struct own_frames *out);
/* Animations (NANR). */
const char *own_ds_load_anims(const void *file, size_t size, struct own_anims *out);

void own_ds_free_sheet(struct own_sheet *sheet);
void own_ds_free_palette(struct own_palette *palette);
void own_ds_free_frames(struct own_frames *frames);
void own_ds_free_anims(struct own_anims *anims);

/* NULL when every frame an animation names is there, and every tile and colour
 * a frame does, or what is missing. `sheet` and `palette` may be NULL. */
const char *own_art_problem(const struct own_anims *anims, const struct own_frames *frames,
    const struct own_sheet *sheet, const struct own_palette *palette);

/*
 * One block of a frame, from its three settings. `spacing` is how many bytes
 * apart the tiles are that its number counts: 32, 64, 128 or 256.
 */
struct own_part own_ds_part(const uint16_t settings[3], int spacing);

#endif /* OWN_DS_ART_H */
