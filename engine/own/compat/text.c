/*
 * text.c -- printing text into a window, at once or a letter at a time.
 *
 * Replaces the decompilation's src/text.c (engine/own/replaced.txt). Written
 * from include/text.h and its callers, and checked against the original's
 * results. What a printer does with each character is render_text.c.
 */
#include "text.h"

#include <nitro.h>

#include "constants/graphics.h"
#include "constants/narc.h"

#include "graphics.h"
#include "heap.h"
#include "own_font.h"
#include "sys_task.h"
#include "sys_task_manager.h"
#include "text_colors.h"

#include "res/fonts/pl_font.naix"

/* A letter at a time counts ticks, of which there are two for one in the field
 * at 60 frames a second (engine/pc/src/pc_tick.c). */
extern int pc_tick_counts(void);

#define PRINT_PRIORITY 1
#define NO_CACHED_COLOR 0xFF
#define NOT_PRINTING MAX_TEXT_PRINTERS
/* As far as text is followed when it is printed at once: it may wait for a
 * button that nobody is there to press. */
#define MOST_STEPS 0x400

/* The pictures of the DS's two screens that some messages show at the right of
 * their window. */
#define INDICATOR_WIDTH 24
#define INDICATOR_HEIGHT 32
#define INDICATOR_SIZE (INDICATOR_WIDTH * INDICATOR_HEIGHT / 2)
#define INDICATORS 4

static const FontAttributes *sAttributes;
static SysTask *sPrinters[MAX_TEXT_PRINTERS];
static u8 sColors[OWN_INKS];

void Text_SetFontAttributesPtr(const FontAttributes *fontAttributes)
{
    sAttributes = fontAttributes;
}

/* ---- the printers at work ------------------------------------------------ */

static void Destroy(TextPrinter *printer)
{
    if (printer->iconGfx != NULL) {
        Heap_Free(printer->iconGfx);
    }
    Heap_Free(printer);
}

static void Finish(u8 id)
{
    if (id < MAX_TEXT_PRINTERS && sPrinters[id] != NULL) {
        SysTask *task = sPrinters[id];
        TextPrinter *printer = SysTask_GetParam(task);

        if (printer != NULL) {
            Destroy(printer);
        }
        SysTask_Done(task);
        sPrinters[id] = NULL;
    }
}

void Text_ResetAllPrinters(void)
{
    for (int i = 0; i < MAX_TEXT_PRINTERS; i++) {
        sPrinters[i] = NULL;
    }
}

u8 Text_IsPrinterActive(u8 printerID)
{
    return printerID < MAX_TEXT_PRINTERS && sPrinters[printerID] != NULL;
}

void Text_RemovePrinter(u8 printerID)
{
    Finish(printerID);
}

static enum RenderResult Render(TextPrinter *printer)
{
    enum RenderResult result;

    do {
        result = Font_RenderText(printer->template.fontID, printer);
    } while (result == RENDER_REPEAT);
    return result;
}

static void UseColors(const TextPrinter *printer)
{
    Text_GenerateFontHalfRowLookupTable(printer->template.fgColor, printer->template.bgColor, printer->template.shadowColor);
}

static void RunPrinter(SysTask *task, void *data)
{
    TextPrinter *printer = data;

    /* A callback that answers TRUE holds the text there, and is asked again. */
    if (printer->callbackResult) {
        printer->callbackResult = printer->callback(&printer->template, printer->callbackParam);
        return;
    }
    if (!pc_tick_counts()) {
        return;
    }
    printer->callbackParam = 0;
    UseColors(printer);
    switch (Render(printer)) {
    case RENDER_FINISH:
        Finish(printer->id);
        return;
    case RENDER_PRINT:
        Window_CopyToVRAM(printer->template.window);
        break;
    default:
        break;
    }
    if (printer->callback != NULL) {
        printer->callbackResult = printer->callback(&printer->template, printer->callbackParam);
    }
}

/* ---- starting one ----------------------------------------------------------- */

static u8 Start(TextPrinter *printer)
{
    for (int i = 0; i < MAX_TEXT_PRINTERS; i++) {
        if (sPrinters[i] == NULL) {
            sPrinters[i] = SysTask_CreateOnPrintQueue(RunPrinter, printer, PRINT_PRIORITY);
            return sPrinters[i] != NULL ? i : NOT_PRINTING;
        }
    }
    return NOT_PRINTING;
}

/* Answers with a number to ask after it by, or NOT_PRINTING if it is done. */
u8 Text_AddPrinter(const TextPrinterTemplate *template, u32 renderDelay, TextPrinterCallback callback)
{
    TextPrinter *printer;

    if (sAttributes == NULL) {
        return 0xFF;
    }
    printer = Heap_Alloc(HEAP_ID_SYSTEM, sizeof(TextPrinter));
    if (printer == NULL) {
        return 0xFF;
    }
    *printer = (TextPrinter) { .template = *template, .callback = callback, .active = TRUE };
    printer->template.toPrint.raw = String_GetData(template->toPrint.string);

    if (renderDelay != TEXT_SPEED_INSTANT && renderDelay != TEXT_SPEED_NO_TRANSFER) {
        printer->textSpeedBottom = renderDelay - 1;
        printer->textSpeedTop = TRUE;
        printer->id = Start(printer);
        if (printer->id == NOT_PRINTING) {
            Destroy(printer);
            return NOT_PRINTING;
        }
        return printer->id;
    }

    UseColors(printer);
    for (int i = 0; i < MOST_STEPS && Render(printer) != RENDER_FINISH; i++) {
    }
    if (renderDelay != TEXT_SPEED_NO_TRANSFER) {
        Window_CopyToVRAM(printer->template.window);
    }
    Destroy(printer);
    return NOT_PRINTING;
}

u8 Text_AddPrinterWithParamsColorAndSpacing(Window *window, u32 fontID, const String *string, u32 xOffset, u32 yOffset,
    u32 renderDelay, TextColor color, u32 letterSpacing, u32 lineSpacing, TextPrinterCallback callback)
{
    TextPrinterTemplate template = {
        .toPrint.string = string, .window = window, .fontID = fontID, .x = xOffset, .y = yOffset, .currX = xOffset,
        .currY = yOffset, .letterSpacing = letterSpacing, .lineSpacing = lineSpacing,
        .fgColor = GET_TEXT_FG_COLOR(color), .bgColor = GET_TEXT_BG_COLOR(color),
        .shadowColor = GET_TEXT_SHADOW_COLOR(color), .cacheColor = NO_CACHED_COLOR
    };

    return Text_AddPrinter(&template, renderDelay, callback);
}

u8 Text_AddPrinterWithParamsAndColor(Window *window, u32 fontID, const String *string, u32 xOffset, u32 yOffset,
    u32 renderDelay, TextColor color, TextPrinterCallback callback)
{
    return Text_AddPrinterWithParamsColorAndSpacing(window, fontID, string, xOffset, yOffset, renderDelay, color,
        sAttributes[fontID].letterSpacing, sAttributes[fontID].lineSpacing, callback);
}

u8 Text_AddPrinterWithParams(Window *window, u32 fontID, const String *string, u32 xOffset, u32 yOffset, u32 renderDelay,
    TextPrinterCallback callback)
{
    const FontAttributes *look = &sAttributes[fontID];

    return Text_AddPrinterWithParamsAndColor(window, fontID, string, xOffset, yOffset, renderDelay,
        TEXT_COLOR(look->fgColor, look->shadowColor, look->bgColor), callback);
}

/* ---- colours --------------------------------------------------------------- */

/* Named for the original's way of doing it: this is the colours glyphs are
 * drawn in from now on. */
void Text_GenerateFontHalfRowLookupTable(u8 fgColor, u8 bgColor, u8 shadowColor)
{
    sColors[OWN_INK_NONE] = 0;
    sColors[OWN_INK_LETTER] = fgColor;
    sColors[OWN_INK_SHADOW] = shadowColor;
    sColors[OWN_INK_PAPER] = bgColor;
}

const u8 *Text_Colors(void)
{
    return sColors;
}

void Text_DecompressGlyph(u8 *src, u8 *dst)
{
    own_glyph_tile(src, sColors, dst);
}

/* ---- pictures in text ------------------------------------------------------ */

void Text_RenderScreenIndicator(TextPrinter *printer, u16 unusedX, u16 unusedY, u16 indicator)
{
    Window *window = printer->template.window;

    /* Kept, since a message shows several one after another. */
    if (printer->iconGfx == NULL) {
        NNSG2dCharacterData *tiles;
        void *file;

        printer->iconGfx = Heap_Alloc(HEAP_ID_SYSTEM, INDICATORS * INDICATOR_SIZE);
        file = Graphics_GetCharData(NARC_INDEX_GRAPHIC__PL_FONT, screen_indicators_NCGR, FALSE, &tiles, HEAP_ID_SYSTEM);
        MI_CpuCopy32(tiles->pRawData, printer->iconGfx, INDICATORS * INDICATOR_SIZE);
        Heap_Free(file);
    }
    Window_BlitBitmapRect(window, (u8 *)printer->iconGfx + indicator * INDICATOR_SIZE, 0, 0, INDICATOR_WIDTH, INDICATOR_HEIGHT,
        window->width * 8 - INDICATOR_WIDTH, 0, INDICATOR_WIDTH, INDICATOR_HEIGHT);
}
