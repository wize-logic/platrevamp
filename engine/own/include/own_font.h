/*
 * own_font.h -- the game's fonts, as they are stored.
 *
 * A font file is a short header, then every glyph at one size, two bits a
 * pixel in 8x8 tiles, then a byte a glyph for how wide it is drawn. What the
 * two bits mean is up to whoever is writing: nothing, letter, shadow or paper.
 */
#ifndef OWN_FONT_H
#define OWN_FONT_H

#include <stdint.h>

#define OWN_FONT_HEADER_BYTES 16
#define OWN_GLYPH_TILE_BYTES 16

struct own_font {
    uint32_t glyphs_at, widths_at; /* from the start of the file */
    int glyphs;
    int widest, tallest;             /* in pixels */
    int cell_across, cell_down;      /* in tiles, two each way at most */
    uint32_t glyph_bytes;
};

struct own_font own_font_read(const uint8_t header[OWN_FONT_HEADER_BYTES]);

enum own_ink {
    OWN_INK_NONE,
    OWN_INK_LETTER,
    OWN_INK_SHADOW,
    OWN_INK_PAPER,
    OWN_INKS,
};

/* One tile into the game's 4 bits a pixel, 32 bytes, each ink in its colour. */
void own_glyph_tile(const uint8_t packed[OWN_GLYPH_TILE_BYTES], const uint8_t colors[OWN_INKS], uint8_t *tile);

/* A glyph into a square of four such tiles. Those its font has no use for are
 * left alone. */
#define OWN_GLYPH_BYTES (4 * 32)
void own_glyph_draw(const struct own_font *font, const uint8_t *packed, const uint8_t colors[OWN_INKS],
    uint8_t square[OWN_GLYPH_BYTES]);

#endif /* OWN_FONT_H */
