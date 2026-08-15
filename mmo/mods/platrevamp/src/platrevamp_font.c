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
 * What this file is NOT is a second font. Code points outside the ROM font are
 * counted here so that a decision about them can be made on numbers; drawing
 * them needs glyph bitmaps this project does not have. The far larger share of
 * what used to reach here was never a missing glyph at all -- it was a code
 * point the client's own charcode bridge had no row for, which is a mapping
 * table and is fixed in mmo/src/charcode_glyphs.gen.h.
 */

#include <nitro.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants/charcode.h"

#include "charcode.h"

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
