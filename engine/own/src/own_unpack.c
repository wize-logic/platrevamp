#include "own_unpack.h"

void own_unpack_tile(const uint8_t *packed, bool deep, uint8_t *pixels)
{
    for (int i = 0; i < OWN_TILE_BYTES; i++)
        pixels[i] = deep ? packed[i] : packed[i / 2] >> (i % 2 * 4) & 15;
}

struct own_cell own_unpack_cell(uint16_t packed)
{
    return (struct own_cell) {
        .tile = packed & 1023, .flip_x = packed >> 10 & 1, .flip_y = packed >> 11 & 1, .palette = packed >> 12
    };
}

int own_block_index(int cols, int x, int y)
{
    return ((y / 32) * (cols / 32) + x / 32) * 1024 + y % 32 * 32 + x % 32;
}

static uint32_t widen(uint32_t five)
{
    uint32_t six = five * 2;

    return six << 2 | six >> 4;
}

own_color own_unpack_color(uint16_t packed)
{
    return 0xFF000000u | widen(packed & 31) << 16 | widen(packed >> 5 & 31) << 8 | widen(packed >> 10 & 31);
}
