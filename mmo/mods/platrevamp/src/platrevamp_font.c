/*
 * platrevamp_font.c -- which glyph is drawn for a code point the ROM font does not
 * have one for, and saying so out loud.
 *
 * The engine draws text one charcode at a time. A charcode is not Unicode: it
 * is an index into the font NARC, where glyph index `c - 1` holds the bitmap for
 * charcode `c`, so charcode 0 (CHAR_NONE) has no glyph by construction and the
 * last drawable charcode is `numGlyphs`. `FontManager_TryLoadGlyph` decided that
 * on its own:
 *
 *     if (c <= numGlyphs) { c--; } else { c = CHAR_QUESTION - 1; }
 *
 * which has two problems for a client whose names come off a wire. The first is
 * silence: a code point the font cannot draw becomes '?' and nothing anywhere
 * records that it happened, so a name rendered as "?????" is indistinguishable
 * from a name that really is punctuation. The second is charcode 0, which passes
 * the `c <= numGlyphs` test and then underflows to index 0xFFFF -- a bitmap read
 * about two megabytes past the end of the glyph buffer. Both are invisible on a
 * cartridge whose every string was authored against this exact font, and neither
 * is invisible once names arrive from a server.
 *
 * So this file takes that decision. It answers the same glyph index the engine
 * did for everything the font can draw, substitutes '?' for everything it
 * cannot -- charcode 0 included, which is the bounds fix -- and keeps a count of
 * which code points were substituted so a run can be asked afterwards.
 *
 *   PLATREVAMP_FONT_REPORT=1   print the font's glyph count and every substituted
 *                           charcode with its count, at exit.
 *   PLATREVAMP_FONT=fatal      abort on the first substitution, with the charcode
 *                           in the message. This is what makes a check possible:
 *                           "this string renders" is otherwise unobservable
 *                           headlessly, because a missing glyph draws fine.
 *
 * The default is neither -- count quietly and carry on -- because a substituted
 * glyph is a degraded render, not a corrupt one, and stopping the game over one
 * would be worse than the '?' it replaces.
 *
 * What this file is NOT is a second font. Host-surface text -- a nameplate, the
 * chat strip, the no-field HUD, the keyboard that paints when the Poketch is
 * down -- blits the same FONT_SYSTEM cell the engine printer uses. Code points
 * outside the ROM font are counted here so that a decision about them can be
 * made on numbers; drawing them needs glyph bitmaps this project does not have.
 * The far larger share of what used to reach here was never a missing glyph at
 * all -- it was a code point the client's own charcode bridge had no row for,
 * which is a mapping table and is fixed in mmo/src/charcode_glyphs.gen.h.
 */

#include <nitro.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants/charcode.h"

#include "charcode.h"
#include "font.h"
#include "pc_video.h"
#include "text.h"

#include "../../../include/charcode.h"

typedef char platrevamp_font_charcode_width_check[sizeof(mmo_charcode) == sizeof(charcode_t) ? 1 : -1];

/* Distinct charcodes remembered before the table stops growing. A name is a
 * handful of code points and a run that substitutes more than 64 distinct ones
 * has a mapping problem, not a font problem; the overflow counter says so
 * without this file owning a heap. */
#define MISSING_SLOTS 64

static struct {
    charcode_t code;
    unsigned long count;
} sMissing[MISSING_SLOTS];

static unsigned sMissingUsed;
/* Every glyph the engine asked for, so a report of "0 substitutions" can be
 * told apart from a hook that is not on the path at all. */
static unsigned long sDrawn;
static unsigned long sMissingTotal;
static unsigned long sMissingOverflow;

/* Every distinct numGlyphs seen. The engine has four fonts (FONT_SYSTEM,
 * FONT_MESSAGE, FONT_SUBSCREEN, FONT_UNOWN) out of separate NARC members, so the
 * drawable range is per font and reporting only the last one asked would be
 * reporting whichever screen happened to draw last. */
#define GLYPH_COUNT_SLOTS 8
static u32 sGlyphCounts[GLYPH_COUNT_SLOTS];
static unsigned sGlyphCountsUsed;

static int sReport = -1;
static int sFatal = -1;
/* Both -1 until the environment is read, both read from the draw path rather
 * than a boot hook, because a mod source has no boot hook of its own. */
static int sOwnColors = -1;
static int sClobber = -1;

static int EnvFlag(const char *name, const char *want)
{
    const char *v = getenv(name);
    return v != NULL && strcmp(v, want) == 0;
}

static void ReportAtExit(void)
{
    unsigned i;

    for (i = 0; i < sGlyphCountsUsed; i++) {
        printf("platrevamp: font glyphs %lu\n", (unsigned long)sGlyphCounts[i]);
    }

    printf("platrevamp: font %lu glyphs drawn, %lu substitutions over %u distinct code points\n",
        sDrawn, sMissingTotal, sMissingUsed);

    for (i = 0; i < sMissingUsed; i++) {
        printf("platrevamp: font missing 0x%04X x%lu\n",
            (unsigned)sMissing[i].code, sMissing[i].count);
    }

    if (sMissingOverflow != 0) {
        printf("platrevamp: font missing (%lu more, past %d distinct)\n",
            sMissingOverflow, MISSING_SLOTS);
    }
}

static void NoteGlyphCount(u32 numGlyphs)
{
    unsigned i;

    for (i = 0; i < sGlyphCountsUsed; i++) {
        if (sGlyphCounts[i] == numGlyphs) {
            return;
        }
    }

    if (sGlyphCountsUsed < GLYPH_COUNT_SLOTS) {
        sGlyphCounts[sGlyphCountsUsed++] = numGlyphs;
    }
}

static void NoteMissing(charcode_t c)
{
    unsigned i;

    sMissingTotal++;

    for (i = 0; i < sMissingUsed; i++) {
        if (sMissing[i].code == c) {
            sMissing[i].count++;
            return;
        }
    }

    if (sMissingUsed < MISSING_SLOTS) {
        sMissing[sMissingUsed].code = c;
        sMissing[sMissingUsed].count = 1;
        sMissingUsed++;
    } else {
        sMissingOverflow++;
    }
}

/* The glyph index to draw for charcode `c` in a font of `numGlyphs` glyphs.
 * Called from FontManager_TryLoadGlyph for every glyph the engine draws, so it
 * stays a lookup and an increment. */
charcode_t platrevamp_glyph_index(charcode_t c, u32 numGlyphs)
{
    if (sReport < 0) {
        sReport = EnvFlag("PLATREVAMP_FONT_REPORT", "1");
        sFatal = EnvFlag("PLATREVAMP_FONT", "fatal");

        if (sReport) {
            atexit(ReportAtExit);
        }
    }

    NoteGlyphCount(numGlyphs);
    sDrawn++;

    /* The engine's own answer, minus the charcode-0 underflow. */
    if (c != CHAR_NONE && c <= numGlyphs) {
        return c - 1;
    }

    NoteMissing(c);

    if (sFatal) {
        fflush(stdout);
        fprintf(stderr,
            "platrevamp: font has no glyph for charcode 0x%04X (%lu glyphs); "
            "PLATREVAMP_FONT=fatal\n",
            (unsigned)c, (unsigned long)numGlyphs);
        abort();
    }

    return CHAR_QUESTION - 1;
}

/* What a run substituted, for a caller inside the process that wants the number
 * without waiting for exit. */
unsigned long platrevamp_font_missing_count(void)
{
    return sMissingTotal;
}

/* --- the colours a decompressed glyph comes back in ---------------------- */

/* Text_DecompressGlyph does not answer 0/1/2. It answers whatever palette
 * indices the *last* text printer asked for: the 2bpp source value 1 becomes
 * that printer's fgColor, 2 becomes its shadowColor and 3 its bgColor, through
 * a lookup table Text_GenerateFontHalfRowLookupTable rebuilds on every render
 * step (text.c:271). Inside the printer system that is invisible, because the
 * table is always regenerated immediately before the glyphs that read it.
 *
 * It is not invisible to a caller that loads glyphs on its own. The nameplates
 * and the chat window blit the decompressed cell straight onto the host
 * surface, and they have to know which value is the letter and which is its
 * shadow. Reading a fixed 1 was right only until something printed in another
 * colour -- the lobby paints a character card's name in TEXT_COLOR(3,4,15), so
 * from the moment a session passed character select every glyph this client
 * drew for itself came back as 3 and 4, matched neither test, and was painted
 * in the shadow colour. That is the grey a joined session showed.
 *
 * So the table is ours to set before we read it: 1 for the letter, 2 for its
 * shadow, and 0 for the background so a value the ROM font does not use is
 * transparent rather than a filled cell. Nothing is restored afterwards and
 * nothing needs to be -- RenderText (render_text.c:197) is the engine's only
 * reader of a decompressed glyph, and every path that reaches it regenerates
 * the table first (text.c:208, text.c:238, render_text.c:114). */
void platrevamp_glyph_colors(void)
{
    if (sOwnColors < 0) {
        sOwnColors = !EnvFlag("PLATREVAMP_GLYPH_COLORS", "0");
    }

    if (sOwnColors) {
        Text_GenerateFontHalfRowLookupTable(1, 0, 2);
    }
}

/* Leave the table the way a screen that printed in some other colour leaves it,
 * under PLATREVAMP_GLYPH_CLOBBER=1.
 *
 * The bug this exists to catch is not reachable from a headless boot on its own:
 * it needs a text printer to have run with a colour pair that is not the font's
 * default, which in a session is character select and in a lab boot is nothing
 * at all. So the condition is made rather than waited for, with the lobby's own
 * card colour -- TEXT_COLOR(3, 4, 15), passed here the way
 * Text_GenerateFontHalfRowLookupTable takes it (fg, bg, shadow). Paired with
 * PLATREVAMP_GLYPH_COLORS=0 it also reproduces the failure, which is what makes
 * "the plate is still white" a check rather than a look at a picture.
 *
 * Called once a frame from the renderer, before anything of ours draws. */
void platrevamp_glyph_clobber(void)
{
    if (sClobber < 0) {
        sClobber = EnvFlag("PLATREVAMP_GLYPH_CLOBBER", "1");
    }

    if (sClobber) {
        Text_GenerateFontHalfRowLookupTable(3, 15, 4);
    }
}

/* --- host-surface blit --------------------------------------------------- */

extern BOOL Font_HasManager(enum Font font);

#define FONT_DRAW_MAX 80
/* The ROM font's cell. FONT_SYSTEM's maxLetterHeight, measured; host-surface
 * text uses this rather than a second 5x7. */
#define PLATREVAMP_FONT_CELL_H 16
#define FONT_SHADOW         0x00303038u

int platrevamp_font_ready(void)
{
    return Font_HasManager(FONT_SYSTEM);
}

int platrevamp_font_cell_h(void)
{
    return PLATREVAMP_FONT_CELL_H;
}

/* The engine decompresses a glyph into a 16x16 cell of 8x8 4bpp tiles: the tile
 * at (tx,ty) starts at ty*0x40 + tx*0x20, a row is four bytes, and pixel j of a
 * row is nibble j (font_manager.c:165 for the layout, bg_window.c:2023 for the
 * read). Value 0 is transparent, 1 the letter, 2 its shadow. */
static uint32_t GlyphPixel(const TextGlyph *g, int x, int y)
{
    const u8 *tile = g->gfx + (y / 8) * 0x40 + (x / 8) * 0x20;
    u32 row = *(const u32 *)(tile + (y % 8) * 4);

    return (row >> ((x % 8) * 4)) & 0xF;
}

static void platrevamp_font_blit(uint32_t *surf, const TextGlyph *g, int x, int y,
                              uint32_t fg)
{
    int gx, gy;

    if (surf == NULL || g == NULL) {
        return;
    }

    for (gy = 0; gy < g->height && gy < PLATREVAMP_FONT_CELL_H; gy++) {
        for (gx = 0; gx < g->width && gx < PLATREVAMP_FONT_CELL_H; gx++) {
            uint32_t v = GlyphPixel(g, gx, gy);
            int px = x + gx;
            int py = y + gy;

            if (v == 0 || px < 0 || px >= PC_VIDEO_WIDTH
                || py < 0 || py >= PC_VIDEO_HEIGHT) {
                continue;
            }
            surf[py * PC_VIDEO_WIDTH + px] = (v == 1) ? fg : FONT_SHADOW;
        }
    }
}

static int DrawCodes(uint32_t *surf, int x, int y, const charcode_t *s, int n,
                     uint32_t fg)
{
    int i, cx = x;

    if (surf == NULL || s == NULL || n <= 0 || !platrevamp_font_ready()) {
        return x;
    }
    platrevamp_glyph_colors();
    for (i = 0; i < n; i++) {
        const TextGlyph *g = Font_TryLoadGlyph(FONT_SYSTEM, s[i]);

        if (cx + g->width >= PC_VIDEO_WIDTH) {
            break;
        }
        platrevamp_font_blit(surf, g, cx, y, fg);
        cx += g->width;
    }
    return cx;
}

static int WidthCodes(const charcode_t *s, int n)
{
    int i, w = 0;

    if (s == NULL || n <= 0 || !platrevamp_font_ready()) {
        return 0;
    }
    platrevamp_glyph_colors();
    for (i = 0; i < n; i++) {
        w += Font_TryLoadGlyph(FONT_SYSTEM, s[i])->width;
    }
    return w;
}

int platrevamp_font_draw_utf8(uint32_t *surf, int x, int y, const char *s,
                           uint32_t fg)
{
    mmo_charcode text[FONT_DRAW_MAX + 1];
    mmo_charcode_result r;

    if (s == NULL) {
        return x;
    }
    r = mmo_utf8_to_charcode(s, text, FONT_DRAW_MAX + 1);
    return DrawCodes(surf, x, y, (const charcode_t *)text, (int)r.written, fg);
}

int platrevamp_font_width_utf8(const char *s)
{
    mmo_charcode text[FONT_DRAW_MAX + 1];
    mmo_charcode_result r;

    if (s == NULL) {
        return 0;
    }
    r = mmo_utf8_to_charcode(s, text, FONT_DRAW_MAX + 1);
    return WidthCodes((const charcode_t *)text, (int)r.written);
}

int platrevamp_font_draw_latin1(uint32_t *surf, int x, int y, const char *s,
                             uint32_t fg)
{
    uint8_t utf16[FONT_DRAW_MAX * 2];
    mmo_charcode text[FONT_DRAW_MAX + 1];
    mmo_charcode_result r;
    size_t n = 0;

    if (s == NULL) {
        return x;
    }
    while (s[n] != '\0' && n < FONT_DRAW_MAX) {
        utf16[n * 2] = (uint8_t)s[n];
        utf16[n * 2 + 1] = 0;
        n++;
    }
    r = mmo_utf16le_to_charcode(utf16, n * 2, text, FONT_DRAW_MAX + 1);
    return DrawCodes(surf, x, y, (const charcode_t *)text, (int)r.written, fg);
}

int platrevamp_font_width_latin1(const char *s)
{
    uint8_t utf16[FONT_DRAW_MAX * 2];
    mmo_charcode text[FONT_DRAW_MAX + 1];
    mmo_charcode_result r;
    size_t n = 0;

    if (s == NULL) {
        return 0;
    }
    while (s[n] != '\0' && n < FONT_DRAW_MAX) {
        utf16[n * 2] = (uint8_t)s[n];
        utf16[n * 2 + 1] = 0;
        n++;
    }
    r = mmo_utf16le_to_charcode(utf16, n * 2, text, FONT_DRAW_MAX + 1);
    return WidthCodes((const charcode_t *)text, (int)r.written);
}

/* Copy FONT_SYSTEM's cells for the host panel. gfx is max * 128 bytes of the
 * engine's own 16x16 4bpp layout; advance[i] is glyph i's width. Charcode
 * 1 is index 0. Returns 1 when the manager is up and `max` cells were copied. */
int platrevamp_font_export(uint8_t *gfx, uint8_t *advance, unsigned max,
                        uint32_t *out_n)
{
    unsigned i;

    if (gfx == NULL || advance == NULL || max == 0 || !platrevamp_font_ready())
        return 0;
    platrevamp_glyph_colors();
    for (i = 0; i < max; i++) {
        const TextGlyph *g = Font_TryLoadGlyph(FONT_SYSTEM, (charcode_t)(i + 1));

        memcpy(gfx + i * 128u, g->gfx, 128);
        advance[i] = g->width;
    }
    if (out_n != NULL)
        *out_n = max;
    return 1;
}
