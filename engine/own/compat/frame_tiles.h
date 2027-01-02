/*
 * frame_tiles.h -- sprites whose tiles are copied in a frame at a time.
 *
 * Such a sprite has room in the display's memory for its largest frame, and
 * each frame's tiles go there as it comes up (cell_transfer.c).
 */
#ifndef FRAME_TILES_H
#define FRAME_TILES_H

#include <nitro.h>
#include <nnsys.h>

struct frame_tiles;

/* `tiles` is all of them, and `room` where a frame's go. NULL if a screen has
 * asked for fewer of these than it uses. */
struct frame_tiles *FrameTiles_New(const NNSG2dImageProxy *room, const void *tiles);
void FrameTiles_Free(struct frame_tiles *f);

/* The frame that has come up. Its tiles are copied for each screen it is then
 * drawn on, once. */
void FrameTiles_Ask(struct frame_tiles *f, u32 offset, u32 size);
void FrameTiles_Drawn(struct frame_tiles *f, NNS_G2D_VRAM_TYPE screen);

#endif /* FRAME_TILES_H */
