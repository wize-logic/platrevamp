#include "own_font.h"

static uint32_t word(const uint8_t *b)
{
    return b[0] | b[1] << 8 | b[2] << 16 | (uint32_t)b[3] << 24;
}

struct own_font own_font_read(const uint8_t header[OWN_FONT_HEADER_BYTES])
{
    struct own_font f = {
        .glyphs_at = word(header), .widths_at = word(header + 4), .glyphs = (int)word(header + 8),
        .widest = header[12], .tallest = header[13], .cell_across = header[14], .cell_down = header[15]
    };

    f.glyph_bytes = f.cell_across * f.cell_down * OWN_GLYPH_TILE_BYTES;
    return f;
}

/* A row is two bytes, and its leftmost pixel the top bits of the second. */
void own_glyph_tile(const uint8_t packed[OWN_GLYPH_TILE_BYTES], const uint8_t colors[OWN_INKS], uint8_t *tile)
{
    for (int half = 0; half < 32; half++) {
        int four = packed[half / 4 * 2 + 1 - half / 2 % 2];
        int left = four >> (6 - half % 2 * 4) & 3, right = four >> (4 - half % 2 * 4) & 3;

        tile[half] = colors[left] | colors[right] << 4;
    }
}

void own_glyph_draw(const struct own_font *font, const uint8_t *packed, const uint8_t colors[OWN_INKS],
    uint8_t square[OWN_GLYPH_BYTES])
{
    for (int y = 0; y < font->cell_down; y++)
        for (int x = 0; x < font->cell_across; x++, packed += OWN_GLYPH_TILE_BYTES)
            own_glyph_tile(packed, colors, square + (y * 2 + x) * 32);
}
