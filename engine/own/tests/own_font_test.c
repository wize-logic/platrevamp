/* A two-glyph font made by hand, read and drawn. */
#include "own_font.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static int failed;

static void check(bool ok, const char *what)
{
    if (!ok) {
        printf("own_font_test: FAIL %s\n", what);
        failed = 1;
    }
}

/* Pixel x, y of a square of four tiles. */
static int at(const uint8_t *square, int x, int y)
{
    return square[(y / 8 * 2 + x / 8) * 32 + y % 8 * 4 + x % 8 / 2] >> (x % 2 * 4) & 15;
}

int main(void)
{
    const uint8_t header[OWN_FONT_HEADER_BYTES] = { 16, 0, 0, 0, 0x90, 1, 0, 0, 2, 0, 0, 0, 11, 13, 2, 2 };
    const uint8_t colors[OWN_INKS] = { 0, 1, 2, 15 };
    struct own_font f = own_font_read(header);
    uint8_t packed[64] = { 0 }, square[OWN_GLYPH_BYTES];

    check(f.glyphs_at == 16 && f.widths_at == 0x190, "where glyphs and widths start");
    check(f.glyphs == 2 && f.widest == 11 && f.tallest == 13, "how many glyphs, and the largest");
    check(f.cell_across == 2 && f.cell_down == 2 && f.glyph_bytes == 64, "the size of a glyph");

    packed[1] = 0x1B;          /* top left tile, first row: none, letter, shadow, paper */
    packed[0] = 0x40;          /* and its fifth pixel */
    packed[16 + 15] = 0xC0;    /* top right tile, last row, first pixel */
    packed[32 + 1] = 0x80;     /* the tile below the first */
    own_glyph_draw(&f, packed, colors, square);
    check(at(square, 0, 0) == 0 && at(square, 1, 0) == 1 && at(square, 2, 0) == 2 && at(square, 3, 0) == 15,
        "each ink in its colour");
    check(at(square, 4, 0) == 1, "the right half of a row is the first byte");
    check(at(square, 8, 7) == 15, "the second tile goes to the right");
    check(at(square, 0, 8) == 2, "the third goes below");

    /* A narrow font leaves the right half alone. */
    memset(square, 0x77, sizeof(square));
    f.cell_across = 1;
    own_glyph_draw(&f, packed, colors, square);
    check(at(square, 1, 0) == 1 && at(square, 0, 15) == 15 && at(square, 8, 0) == 7 && at(square, 15, 15) == 7,
        "one tile across");

    if (!failed)
        printf("own_font: all checks passed\n");
    return failed;
}
