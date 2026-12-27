/* Packed tiles, cells, maps and colours, each against a hand-worked answer. */
#include "own_unpack.h"

#include <stdio.h>

static int failed;

static void check(bool ok, const char *what)
{
    if (!ok) {
        printf("own_unpack_test: FAIL %s\n", what);
        failed = 1;
    }
}

int main(void)
{
    uint8_t packed[OWN_TILE_BYTES], pixels[OWN_TILE_BYTES];

    for (int i = 0; i < OWN_TILE_BYTES; i++)
        packed[i] = i * 3;
    own_unpack_tile(packed, true, pixels);
    check(pixels[0] == 0 && pixels[63] == 189, "a deep tile is a byte a pixel");
    packed[0] = 0x21;
    packed[31] = 0xF4;
    own_unpack_tile(packed, false, pixels);
    check(pixels[0] == 1 && pixels[1] == 2, "the low half of a byte is the left pixel");
    check(pixels[62] == 4 && pixels[63] == 15, "a shallow tile ends after 32 bytes");

    struct own_cell c = own_unpack_cell(0xA7FF);
    check(c.tile == 1023 && c.flip_x && !c.flip_y && c.palette == 10, "a cell flipped across");
    c = own_unpack_cell(0x0801);
    check(c.tile == 1 && !c.flip_x && c.flip_y && c.palette == 0, "a cell flipped down");

    check(own_block_index(32, 5, 33) == 33 * 32 + 5, "one block across is row after row");
    check(own_block_index(64, 32, 0) == 1024, "the block to the right is the second");
    check(own_block_index(64, 63, 63) == 4095, "the last cell of four blocks");
    check(own_block_index(64, 0, 32) == 2048, "the block below is the third");

    check(own_unpack_color(0x0000) == 0xFF000000u, "black");
    check(own_unpack_color(0x7FFF) == 0xFFFBFBFBu, "white, as the DS shows it");
    check(own_unpack_color(0x001F) == 0xFFFB0000u, "red is lowest");
    check(own_unpack_color(0x8000) == 0xFF000000u, "the top bit is no part of it");

    if (!failed)
        printf("own_unpack: all checks passed\n");
    return failed;
}
