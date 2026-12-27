/*
 * font_manager.c -- one of the game's fonts: its glyphs, and how wide text is
 * in it.
 *
 * Replaces the decompilation's src/font_manager.c (engine/own/replaced.txt), on
 * own_font.c. Written from include/font_manager.h and its callers, and checked
 * against the original's results.
 */
#include "font_manager.h"

#include <nitro.h>

#include "constants/charcode.h"

#include "charcode.h"
#include "heap.h"
#include "own_font.h"
#include "text.h"
#include "text_colors.h"

/* The manager holds this machine's own function pointers, which a saved state
 * must not (engine/pc/src/pc_state_scan.c). */
extern void pc_state_scan_mark_host_words(const void *words, unsigned size);

/*
 * Which glyph is drawn for a character: a question mark for one the font does
 * not have. The client puts its own in place of this, which also counts them
 * (mmo/mods/platrevamp/src/platrevamp_font.c).
 */
__attribute__((weak)) charcode_t Font_GlyphIndex(charcode_t c, u32 numGlyphs)
{
    return c != CHAR_NONE && c <= numGlyphs ? c - 1 : CHAR_QUESTION - 1;
}

static struct own_font Shape(const FontManager *font)
{
    return own_font_read((const uint8_t *)&font->header);
}

/* ---- glyphs ------------------------------------------------------------ */

static void DrawGlyph(const FontManager *font, const u8 *packed, charcode_t glyph, TextGlyph *out)
{
    struct own_font shape = Shape(font);

    own_glyph_draw(&shape, packed, Text_Colors(), out->gfx);
    out->width = font->glyphWidthFunc(font, glyph);
    out->height = font->header.maxHeight;
}

static void GlyphFromMemory(const FontManager *font, charcode_t glyph, TextGlyph *out)
{
    DrawGlyph(font, font->narcBuf + glyph * font->glyphSize, glyph, out);
}

static void GlyphFromFile(const FontManager *font, charcode_t glyph, TextGlyph *out)
{
    u8 *packed = ((FontManager *)font)->glyphBuf;

    NARC_ReadFromMember(font->narc, font->arcFileIdx, font->header.size + glyph * font->glyphSize, font->glyphSize, packed);
    DrawGlyph(font, packed, glyph, out);
}

void FontManager_TryLoadGlyph(const FontManager *fontManager, charcode_t c, TextGlyph *outGlyph)
{
    fontManager->glyphBitmapFunc(fontManager, Font_GlyphIndex(c, fontManager->header.numGlyphs), outGlyph);
}

static u8 SameWidth(const FontManager *font, u32 glyph)
{
    return font->header.maxWidth;
}

static u8 OwnWidth(const FontManager *font, u32 glyph)
{
    return font->glyphWidths[glyph < font->header.numGlyphs ? glyph : CHAR_QUESTION - 1];
}

/* ---- opening and closing ------------------------------------------------- */

static void KeepGlyphs(FontManager *font, enum GlyphAccessMode mode, enum HeapID heapID)
{
    font->glyphAccessMode = mode;
    if (mode == GLYPH_ACCESS_MODE_IMMEDIATE) {
        u32 size = font->header.numGlyphs * font->glyphSize;

        font->narcBuf = Heap_Alloc(heapID, size);
        NARC_ReadFromMember(font->narc, font->arcFileIdx, font->header.size, size, font->narcBuf);
        font->glyphBitmapFunc = GlyphFromMemory;
    } else {
        font->glyphBitmapFunc = GlyphFromFile;
    }
    pc_state_scan_mark_host_words(font, sizeof(*font));
}

static void DropGlyphs(FontManager *font)
{
    if (font->glyphAccessMode == GLYPH_ACCESS_MODE_IMMEDIATE) {
        Heap_Free(font->narcBuf);
    }
}

FontManager *FontManager_New(enum NarcID narcID, u32 arcFileIdx, enum GlyphAccessMode glyphAccessMode, BOOL isMonospace,
    enum HeapID heapID)
{
    FontManager *font = Heap_Alloc(heapID, sizeof(FontManager));

    if (font == NULL) {
        return NULL;
    }
    font->narc = NARC_ctor(narcID, heapID);
    if (font->narc != NULL) {
        NARC_ReadFromMember(font->narc, arcFileIdx, 0, sizeof(font->header), &font->header);
    }
    font->arcFileIdx = arcFileIdx;
    font->isMonospace = isMonospace;
    font->glyphSize = Shape(font).glyph_bytes;
    font->glyphShape = (font->header.glyphWidth - 1) * 2 + font->header.glyphHeight - 1;
    if (isMonospace) {
        font->glyphWidthFunc = SameWidth;
        font->glyphWidths = NULL;
    } else {
        font->glyphWidthFunc = OwnWidth;
        font->glyphWidths = Heap_Alloc(heapID, font->header.numGlyphs);
        NARC_ReadFromMember(font->narc, arcFileIdx, font->header.widthTableOffset, font->header.numGlyphs, font->glyphWidths);
    }
    KeepGlyphs(font, glyphAccessMode, heapID);
    return font;
}

void FontManager_Delete(FontManager *fontManager)
{
    DropGlyphs(fontManager);
    if (fontManager->glyphWidths != NULL) {
        Heap_Free(fontManager->glyphWidths);
    }
    if (fontManager->narc != NULL) {
        NARC_dtor(fontManager->narc);
    }
    Heap_Free(fontManager);
}

void FontManager_SwitchGlyphAccessMode(FontManager *fontManager, enum GlyphAccessMode glyphAccessMode, enum HeapID heapID)
{
    if (fontManager->glyphAccessMode != glyphAccessMode) {
        DropGlyphs(fontManager);
        KeepGlyphs(fontManager, glyphAccessMode, heapID);
    }
}

/* ---- measuring ------------------------------------------------------------- */

static u32 WidthOf(const FontManager *font, charcode_t c)
{
    return font->glyphWidthFunc(font, (u32)c - 1);
}

/* Of two instructions in a row, the next two functions skip only the
 * first, and take the other for letters. Titles are centred by it, so it
 * stays. */
u32 FontManager_CalcStringWidth(const FontManager *fontManager, const charcode_t *str, u32 letterSpacing)
{
    u32 width = 0;

    while (*str != CHAR_EOS) {
        if (*str == CHAR_FORMAT_ARG) {
            str = CharCode_SkipFormatArg(str);
            if (*str == CHAR_EOS) {
                break;
            }
        }
        width += WidthOf(fontManager, *str++) + letterSpacing;
    }
    return width - letterSpacing; /* none after the last */
}

BOOL FontManager_AreAllCharsValid(const FontManager *fontManager, const charcode_t *str)
{
    while (*str != CHAR_EOS) {
        if (*str == CHAR_FORMAT_ARG) {
            str = CharCode_SkipFormatArg(str);
            if (*str == CHAR_EOS) {
                break;
            }
        }
        if (*str == CHAR_NONE || *str > fontManager->header.numGlyphs) {
            return FALSE;
        }
        str++;
    }
    return TRUE;
}

u32 FontManager_CalcMaxLineWidth(const FontManager *fontManager, const charcode_t *str, u32 letterSpacing)
{
    u32 widest = 0, width = 0;

    for (;;) {
        if (*str == CHAR_FORMAT_ARG) {
            str = CharCode_SkipFormatArg(str);
            continue;
        }
        if (*str == CHAR_EOS || *str == CHAR_CR) {
            width -= letterSpacing;
            widest = width > widest ? width : widest;
            width = 0;
            if (*str++ == CHAR_EOS) {
                return widest;
            }
            continue;
        }
        width += WidthOf(fontManager, *str++) + letterSpacing;
    }
}

/* A menu's entries start this far in, past its cursor. */
#define MENU_INDENT 12

/* Text that moves the cursor along is as wide as where it ends up. */
u32 FontManager_CalcStringWidthWithCursorControl(const FontManager *fontManager, const charcode_t *str)
{
    u32 width = 0;

    while (*str != CHAR_EOS) {
        if (*str == CHAR_FORMAT_ARG) {
            if (CharCode_FormatArgType(str) == CHAR_CONTROL_CURSOR_X) {
                width = CharCode_FormatArgParam(str, 0) - MENU_INDENT;
            }
            str = CharCode_SkipFormatArg(str);
        } else {
            width += WidthOf(fontManager, *str++);
        }
    }
    return width;
}
