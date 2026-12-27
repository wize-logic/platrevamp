/*
 * own_unpack.h -- the game's own art, as it is stored, turned into ours.
 *
 * The cartridge's tiles, maps and colours are packed for the DS. This is what
 * they mean, and nothing about where a DS would put them.
 */
#ifndef OWN_UNPACK_H
#define OWN_UNPACK_H

#include "own_scene.h"

/* One tile, of 64 bytes when `deep` and 32 when not, into OWN_TILE_BYTES. */
void own_unpack_tile(const uint8_t *packed, bool deep, uint8_t *pixels);

/* A 16-bit map cell: 10 bits of tile, two flips and 4 bits of palette. */
struct own_cell own_unpack_cell(uint16_t packed);

/* Where column x, row y is in a map stored in blocks of 32 by 32 cells. */
int own_block_index(int cols, int x, int y);

/* 5 bits a channel, red lowest. Widened by way of 6 bits, as the DS shows it. */
own_color own_unpack_color(uint16_t packed);

#endif /* OWN_UNPACK_H */
