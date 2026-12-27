/*
 * render_text.c -- what a text printer does with the next character.
 *
 * Replaces the decompilation's src/render_text.c (engine/own/replaced.txt).
 * Written from include/render_text.h and its callers, and checked against the
 * original's results.
 */
#include "render_text.h"

#include <nitro.h>

#include "constants/charcode.h"

#include "charcode.h"
#include "font.h"
#include "sound_playback.h"
#include "system.h"
#include "text.h"

#include "res/sound/pl_sound_data.naix"

/* What printer->state means. */
enum {
    PRINTING,
    WAITING_TO_CLEAR,
    WAITING_TO_SCROLL,
    SCROLLING,
    PAUSED,
};

#define SCROLL_STEP 4

/* The arrow that asks for a button, two tiles each way. */
#define ARROW_FRAME_TICKS 8
#define ARROW_TILES 4
/* Where it and what it covers are among the message box's tiles. */
#define ARROW_FIRST_TILE 18
#define ARROW_UNDER_TILE 10

#define AUTO_SCROLL_TICKS 100

static struct {
    u8 canSpeedUp : 1;
    u8 autoScroll : 1;
    u8 autoScrollNoWait : 1;
    u8 speedUpOnTouch : 1;
    /* Read back by a battle, which records them. */
    u8 spedUp : 1;
    u8 waited : 1;
} sFlags;

static u16 sArrowTile;

/* ---- settings ------------------------------------------------------------- */

void TextPrinter_SetScrollArrowBaseTile(u16 tile)
{
    sArrowTile = tile;
}

void RenderControlFlags_SetCanABSpeedUpPrint(BOOL val)
{
    sFlags.canSpeedUp = val;
}

void RenderControlFlags_SetAutoScrollFlags(int flags)
{
    sFlags.autoScroll = flags & 1;
    sFlags.autoScrollNoWait = flags >> 1 & 1;
}

void RenderControlFlags_SetSpeedUpOnTouch(BOOL val)
{
    sFlags.speedUpOnTouch = val;
}

u8 RenderControlFlags_GetSpeedUpBattle(void)
{
    return sFlags.spedUp;
}

void RenderControlFlags_ZeroSpeedUpBattle(void)
{
    sFlags.spedUp = FALSE;
}

u8 RenderControlFlags_GetWaitBattle(void)
{
    return sFlags.waited;
}

void RenderControlFlags_ZeroWaitBattle(void)
{
    sFlags.waited = FALSE;
}

/* ---- waiting for the player -------------------------------------------------- */

static TextPrinterSubstruct *Progress(TextPrinter *printer)
{
    return (TextPrinterSubstruct *)printer->substruct;
}

static BOOL GoesOn(void)
{
    if (JOY_NEW(PAD_BUTTON_A | PAD_BUTTON_B) || (sFlags.speedUpOnTouch && gSystem.touchPressed)) {
        Sound_PlayEffect(SE_CONFIRM_sseq_3);
        sFlags.waited = TRUE;
        return TRUE;
    }
    return FALSE;
}

void TextPrinter_InitScrollArrowAnim(TextPrinter *printer)
{
    if (sFlags.autoScroll) {
        Progress(printer)->autoScrollDelay = 0;
    } else {
        Progress(printer)->scrollArrowYPosIdx = 0;
        Progress(printer)->scrollArrowDelay = 0;
    }
}

/* Tile `x` across and `y` down of the arrow, which is beside the window. */
static void PutArrowTile(TextPrinter *printer, u16 tile, int x, int y, int height)
{
    Window *window = printer->template.window;

    Bg_FillTilemapRect(window->bgConfig, Window_GetBgLayer(window), tile,
        Window_GetXPos(window) + Window_GetWidth(window) + 1 + x, Window_GetYPos(window) + 2 + y, 1, height,
        TILEMAP_FILL_VAL_KEEP_PALETTE);
}

static void ShowArrow(TextPrinter *printer)
{
    Window *window = printer->template.window;

    Bg_CopyTilemapBufferToVRAM(window->bgConfig, Window_GetBgLayer(window));
}

void TextPrinter_DrawScrollArrow(TextPrinter *printer)
{
    static const u8 FRAMES[] = { 0, 1, 2, 1 };
    TextPrinterSubstruct *progress = Progress(printer);
    u16 first;

    if (sFlags.autoScroll) {
        return;
    }
    if (progress->scrollArrowDelay != 0) {
        progress->scrollArrowDelay--;
        return;
    }
    first = sArrowTile + ARROW_FIRST_TILE + FRAMES[progress->scrollArrowYPosIdx] * ARROW_TILES;
    for (int i = 0; i < ARROW_TILES; i++) {
        PutArrowTile(printer, first + i, i % 2, i / 2, 1);
    }
    ShowArrow(printer);
    progress->scrollArrowDelay = ARROW_FRAME_TICKS;
    progress->scrollArrowYPosIdx++;
}

/* Puts back the frame's side that it was over. */
void TextPrinter_ClearScrollArrow(TextPrinter *printer)
{
    PutArrowTile(printer, sArrowTile + ARROW_UNDER_TILE, 0, 0, 2);
    PutArrowTile(printer, sArrowTile + ARROW_UNDER_TILE + 1, 1, 0, 2);
    ShowArrow(printer);
}

BOOL TextPrinter_WaitWithScrollArrow(TextPrinter *printer)
{
    TextPrinter_DrawScrollArrow(printer);
    return GoesOn();
}

BOOL TextPrinter_WaitAutoMode(TextPrinter *printer)
{
    TextPrinterSubstruct *progress = Progress(printer);

    if (progress->autoScrollDelay == AUTO_SCROLL_TICKS) {
        return TRUE;
    }
    progress->autoScrollDelay++;
    return sFlags.autoScrollNoWait ? GoesOn() : FALSE;
}

BOOL TextPrinter_Wait(TextPrinter *printer)
{
    return sFlags.autoScroll ? TextPrinter_WaitAutoMode(printer) : GoesOn();
}

static BOOL WaitToGoOn(TextPrinter *printer)
{
    return sFlags.autoScroll ? TextPrinter_WaitAutoMode(printer) : TextPrinter_WaitWithScrollArrow(printer);
}

/* ---- a character --------------------------------------------------------------- */

static u16 LineHeight(const TextPrinter *printer)
{
    return Font_GetAttribute(Progress((TextPrinter *)printer)->fontID, FONTATTR_MAX_LETTER_HEIGHT) + printer->template.lineSpacing;
}

static void SetColor(TextPrinter *printer, u32 color)
{
    TextPrinterTemplate *t = &printer->template;

    if (color == CHAR_CONTROL_SET_COLOR_FROM_CACHE) {
        u8 now = t->cacheColor;

        t->cacheColor = (t->fgColor - 1) / 2 + COLOR_CACHE_OFFSET;
        if (!COLOR_CACHE_IS_VALID(now)) {
            return;
        }
        color = now - COLOR_CACHE_OFFSET;
    } else if (color >= COLOR_CACHE_OFFSET) {
        t->cacheColor = color;
        return;
    }
    /* Colours come in pairs, letter and shadow. */
    t->fgColor = color * 2 + 1;
    t->shadowColor = color * 2 + 2;
    Text_GenerateFontHalfRowLookupTable(t->fgColor, t->bgColor, t->shadowColor);
}

/* An instruction in the text, which has been read past. */
static enum RenderResult Obey(TextPrinter *printer, const charcode_t *order)
{
    TextPrinterTemplate *t = &printer->template;
    u32 value = CharCode_FormatArgParam(order, 0);

    switch (CharCode_FormatArgType(order)) {
    case CHAR_CONTROL_SET_COLOR:
        SetColor(printer, value);
        break;
    case CHAR_CONTROL_SCREEN_INDICATOR:
        Text_RenderScreenIndicator(printer, t->currX, t->currY, value);
        if (printer->textSpeedTop) {
            Window_CopyToVRAM(t->window);
        }
        break;
    case CHAR_CONTROL_PAUSE:
        printer->delayCounter = value;
        printer->state = PAUSED;
        return RENDER_UPDATE;
    case CHAR_CONTROL_CALLBACK:
        printer->callbackParam = value;
        return RENDER_UPDATE;
    case CHAR_CONTROL_CURSOR_X:
        t->currX = value;
        break;
    case CHAR_CONTROL_CURSOR_Y:
        t->currY = value;
        break;
    case CHAR_CONTROL_SET_SIZE:
        t->glyphTable = value == 100 ? 0 : value == 200 ? 0xFFFC : t->glyphTable;
        break;
    case CHAR_CONTROL_MOVE:
        if (value == 0xFE00) {
            printer->state = WAITING_TO_SCROLL;
        } else if (value == 0xFE01) {
            printer->state = WAITING_TO_CLEAR;
        } else {
            break;
        }
        TextPrinter_InitScrollArrowAnim(printer);
        return RENDER_UPDATE;
    }
    return RENDER_REPEAT;
}

static enum RenderResult PrintNext(TextPrinter *printer)
{
    TextPrinterTemplate *t = &printer->template;
    charcode_t c = *t->toPrint.raw;
    const TextGlyph *glyph;

    switch (c) {
    case CHAR_EOS:
        return RENDER_FINISH;
    case CHAR_FORMAT_ARG: {
        const charcode_t *order = t->toPrint.raw;

        t->toPrint.raw = CharCode_SkipFormatArg(order);
        return Obey(printer, order);
    }
    case CHAR_CR:
        t->toPrint.raw++;
        t->currX = t->x;
        t->currY += LineHeight(printer);
        return RENDER_REPEAT;
    case CHAR_PLACEHOLDER_BEGIN:
        t->toPrint.raw += 2;
        return RENDER_REPEAT;
    case CHAR_CONTROL_CLEAR:
    case CHAR_CONTROL_SCROLL:
        t->toPrint.raw++;
        printer->state = c == CHAR_CONTROL_CLEAR ? WAITING_TO_CLEAR : WAITING_TO_SCROLL;
        TextPrinter_InitScrollArrowAnim(printer);
        return RENDER_UPDATE;
    }
    t->toPrint.raw++;
    glyph = Font_TryLoadGlyph(Progress(printer)->fontID, c);
    Window_CopyGlyph(t->window, glyph->gfx, glyph->width, glyph->height, t->currX, t->currY, t->glyphTable);
    t->currX += glyph->width + t->letterSpacing;
    return RENDER_PRINT;
}

/* Letters come `delay` ticks apart, or as fast as they can while the screen is
 * touched, or a button held once one has been pressed. */
static enum RenderResult PrintWhenDue(TextPrinter *printer)
{
    BOOL hurry = (JOY_HELD(PAD_BUTTON_A | PAD_BUTTON_B) && Progress(printer)->speedUp)
        || (sFlags.speedUpOnTouch && gSystem.touchHeld);
    BOOL pressed = JOY_NEW(PAD_BUTTON_A | PAD_BUTTON_B) || (sFlags.speedUpOnTouch && gSystem.touchPressed);

    if (hurry) {
        printer->delayCounter = 0;
        if (printer->textSpeedBottom != 0) {
            sFlags.spedUp = TRUE;
        }
    }
    if (printer->delayCounter != 0 && printer->textSpeedBottom != 0) {
        printer->delayCounter--;
        if (sFlags.canSpeedUp && pressed) {
            Progress(printer)->speedUp = TRUE;
            printer->delayCounter = 0;
        }
        return RENDER_UPDATE;
    }
    printer->delayCounter = printer->textSpeedBottom;
    return PrintNext(printer);
}

/* ---- a tick -------------------------------------------------------------------- */

static void GoOn(TextPrinter *printer)
{
    printer->template.currX = printer->template.x;
    printer->state = PRINTING;
}

enum RenderResult RenderText(TextPrinter *printer)
{
    TextPrinterTemplate *t = &printer->template;

    switch (printer->state) {
    case PRINTING:
        return PrintWhenDue(printer);
    case WAITING_TO_CLEAR:
        if (WaitToGoOn(printer)) {
            TextPrinter_ClearScrollArrow(printer);
            Window_FillTilemap(t->window, t->bgColor);
            t->currY = t->y;
            GoOn(printer);
        }
        return RENDER_UPDATE;
    case WAITING_TO_SCROLL:
        if (WaitToGoOn(printer)) {
            TextPrinter_ClearScrollArrow(printer);
            printer->scrollDistance = LineHeight(printer);
            t->currX = t->x;
            printer->state = SCROLLING;
        }
        return RENDER_UPDATE;
    case SCROLLING:
        if (printer->scrollDistance == 0) {
            printer->state = PRINTING;
            return RENDER_UPDATE;
        } else {
            int step = printer->scrollDistance < SCROLL_STEP ? printer->scrollDistance : SCROLL_STEP;

            Window_Scroll(t->window, SCROLL_DIRECTION_UP, step, t->bgColor | t->bgColor << 4);
            printer->scrollDistance -= step;
            Window_CopyToVRAM(t->window);
            return RENDER_UPDATE;
        }
    case PAUSED:
        if (printer->delayCounter != 0) {
            printer->delayCounter--;
            return RENDER_UPDATE;
        }
        printer->state = PRINTING;
        return RENDER_UPDATE;
    }
    return RENDER_FINISH;
}
