/*
 * font.c -- the game's four fonts, and the colours and spacing each is used
 * with.
 *
 * Replaces the decompilation's src/font.c (engine/own/replaced.txt). Written
 * from include/font.h and its callers, and checked against the original's
 * results.
 */
#include "font.h"

#include <nitro.h>

#include "constants/graphics.h"
#include "constants/narc.h"

#include "font_manager.h"
#include "graphics.h"
#include "string_gf.h"
#include "text.h"

#include "res/fonts/pl_font.naix"

#define TEXT_PALETTE_SIZE 0x20

static const u32 FILES[FONT_MAX] = {
    [FONT_SYSTEM] = font_system_NFGR,
    [FONT_MESSAGE] = font_message_NFGR,
    [FONT_SUBSCREEN] = font_subscreen_NFGR,
    [FONT_UNOWN] = font_unown_NFGR,
};

#define LOOKS                                                                                         \
    {                                                                                                 \
        .maxLetterWidth = 11, .maxLetterHeight = 16, .letterSpacing = 0, .lineSpacing = 0,            \
        .fgColor = 1, .bgColor = 15, .shadowColor = 2                                                 \
    }

static const FontAttributes sAttributes[FONT_MAX] = { LOOKS, LOOKS, LOOKS, LOOKS };

static struct {
    FontManager *managers[FONT_MAX];
    TextGlyph glyph;
} sFonts;

void Fonts_Init(void)
{
    Text_SetFontAttributesPtr(sAttributes);
    for (int i = 0; i < FONT_MAX; i++) {
        sFonts.managers[i] = NULL;
    }
}

/* Whether there is anything to draw this font with. Text drawn over the game,
 * outside any screen of its own, has to ask. */
BOOL Font_HasManager(enum Font font)
{
    return font < FONT_MAX && sFonts.managers[font] != NULL;
}

void Font_InitManager(enum Font font, enum HeapID heapID)
{
    sFonts.managers[font] = FontManager_New(NARC_INDEX_GRAPHIC__PL_FONT, FILES[font], GLYPH_ACCESS_MODE_LAZY, FALSE, heapID);
}

void Font_UseImmediateGlyphAccess(enum Font font, enum HeapID heapID)
{
    FontManager_SwitchGlyphAccessMode(sFonts.managers[font], GLYPH_ACCESS_MODE_IMMEDIATE, heapID);
}

void Font_UseLazyGlyphAccess(enum Font font)
{
    FontManager_SwitchGlyphAccessMode(sFonts.managers[font], GLYPH_ACCESS_MODE_LAZY, HEAP_ID_SYSTEM);
}

void Font_Free(enum Font font)
{
    if (sFonts.managers[font] != NULL) {
        FontManager_Delete(sFonts.managers[font]);
        sFonts.managers[font] = NULL;
    }
}

/* Good until the next one is asked for. */
const TextGlyph *Font_TryLoadGlyph(enum Font font, charcode_t c)
{
    FontManager_TryLoadGlyph(sFonts.managers[font], c, &sFonts.glyph);
    return &sFonts.glyph;
}

enum RenderResult Font_RenderText(enum Font font, TextPrinter *printer)
{
    TextPrinterSubstruct *progress = (TextPrinterSubstruct *)printer->substruct;

    if (!progress->fontIDSet) {
        progress->fontID = font;
        progress->fontIDSet = TRUE;
    }
    return RenderText(printer);
}

/* ---- measuring ---------------------------------------------------------- */

u32 Font_CalcCharArrayWidth(enum Font font, const charcode_t *str, u32 letterSpacing)
{
    return FontManager_CalcStringWidth(sFonts.managers[font], str, letterSpacing);
}

u32 Font_CalcStringWidth(enum Font font, const String *string, u32 letterSpacing)
{
    return Font_CalcCharArrayWidth(font, String_GetData(string), letterSpacing);
}

/* A name may be packed, and is unpacked into `tmpbuf` to look at. */
u32 Font_AreAllCharsValid(enum Font font, String *string, String *tmpbuf)
{
    String_Clear(tmpbuf);
    String_ConcatTrainerName(tmpbuf, string);
    return FontManager_AreAllCharsValid(sFonts.managers[font], String_GetData(tmpbuf));
}

u32 Font_CalcMaxLineWidth(enum Font font, const String *string, u32 letterSpacing)
{
    return FontManager_CalcMaxLineWidth(sFonts.managers[font], String_GetData(string), letterSpacing);
}

/* Where one line has to start to be in the middle. */
u32 Font_CalcCenterAlignment(enum Font font, const String *string, u32 letterSpacing, u32 windowWidth)
{
    u32 width = Font_CalcStringWidth(font, string, letterSpacing);

    return width < windowWidth ? (windowWidth - width) / 2 : 0;
}

u32 Font_CalcStringWidthWithCursorControl(enum Font font, const String *string)
{
    return FontManager_CalcStringWidthWithCursorControl(sFonts.managers[font], String_GetData(string));
}

/* ---- looks ---------------------------------------------------------------- */

u8 Font_GetAttribute(u8 font, u8 attribute)
{
    const FontAttributes *look = &sAttributes[font];

    switch (attribute) {
    case FONTATTR_MAX_LETTER_WIDTH:
        return look->maxLetterWidth;
    case FONTATTR_MAX_LETTER_HEIGHT:
        return look->maxLetterHeight;
    case FONTATTR_LETTER_SPACING:
        return look->letterSpacing;
    case FONTATTR_LINE_SPACING:
        return look->lineSpacing;
    case FONTATTR_FG_COLOR:
        return look->fgColor;
    case FONTATTR_BG_COLOR:
        return look->bgColor;
    case FONTATTR_SHADOW_COLOR:
        return look->shadowColor;
    }
    return 0;
}

void Font_LoadTextPalette(enum PaletteLoadLocation palLocation, u32 palSlotOffset, enum HeapID heapID)
{
    Graphics_LoadPalette(NARC_INDEX_GRAPHIC__PL_FONT, font_NCLR, palLocation, palSlotOffset, TEXT_PALETTE_SIZE, heapID);
}

void Font_LoadScreenIndicatorsPalette(enum PaletteLoadLocation palLocation, u32 palSlotOffset, enum HeapID heapID)
{
    Graphics_LoadPalette(NARC_INDEX_GRAPHIC__PL_FONT, screen_indicators_NCLR, palLocation, palSlotOffset, TEXT_PALETTE_SIZE, heapID);
}
