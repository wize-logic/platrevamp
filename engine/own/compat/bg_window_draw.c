/*
 * bg_window_draw.c -- the drawing half of the game's bg_window.c, answered by
 * own_canvas: Bitmap_* and the Window_* functions that touch pixels.
 *
 * The other half, layers and tilemaps, is bg_window.c beside this. Written from
 * include/bg_window.h and its callers, and checked against the original's
 * output.
 */
#include "bg_window.h"

#include <nitro.h>
#include <string.h>

#include "constants/graphics.h"

#include "own_canvas.h"

/* A width one to three pixels past a tile's edge does not count that tile when
 * it steps down a row. Harmless to a picture one tile high, which is what the
 * game has of such widths, and kept for the rest. */
static struct own_canvas CanvasOf(const u8 *pixels, int width, int height, BOOL deep)
{
    return (struct own_canvas) { (u8 *)pixels, width, height, (width + width % 8) / 8, deep };
}

/* How deep the window's pixels are. The layer says, and text alone goes by the
 * window's own colorMode instead: a contest has a window where they differ. */
static BOOL IsDeep(const Window *window)
{
    return window->bgConfig->bgs[window->bgLayer].tileSize != TILE_SIZE_4BPP;
}

static struct own_canvas WindowCanvas(const Window *window)
{
    return CanvasOf(window->pixels, window->width * 8, window->height * 8, IsDeep(window));
}

/* The source's size says how its tiles are laid out and is no limit: the
 * place-name sign and the message arrow are drawn from past it. */
static void Blit(struct own_canvas src, const struct own_canvas *dest, u16 srcX, u16 srcY, u16 destX, u16 destY,
    u16 width, u16 height, u16 transparent)
{
    src.width = srcX + width;
    src.height = srcY + height;
    own_canvas_copy(dest, destX, destY, &src, srcX, srcY, width, height,
        transparent == 0xFFFF ? OWN_NO_CLEAR : transparent);
}

void Bitmap_BlitRect4bpp(const Bitmap *src, const Bitmap *dest, u16 srcX, u16 srcY, u16 destX, u16 destY, u16 width,
    u16 height, u16 transparent)
{
    struct own_canvas from = CanvasOf(src->pixels, src->width, src->height, FALSE);
    struct own_canvas to = CanvasOf(dest->pixels, dest->width, dest->height, FALSE);

    Blit(from, &to, srcX, srcY, destX, destY, width, height, transparent);
}

void Bitmap_BlitRect8bpp(const Bitmap *src, const Bitmap *dest, u16 srcX, u16 srcY, u16 destX, u16 destY, u16 width,
    u16 height, u16 transparent)
{
    struct own_canvas from = CanvasOf(src->pixels, src->width, src->height, TRUE);
    struct own_canvas to = CanvasOf(dest->pixels, dest->width, dest->height, TRUE);

    Blit(from, &to, srcX, srcY, destX, destY, width, height, transparent);
}

void Bitmap_FillRect4bpp(const Bitmap *bitmap, u16 x, u16 y, u16 width, u16 height, u8 fillVal)
{
    struct own_canvas canvas = CanvasOf(bitmap->pixels, bitmap->width, bitmap->height, FALSE);

    own_canvas_fill(&canvas, x, y, width, height, fillVal);
}

void Bitmap_FillRect8bpp(const Bitmap *bitmap, u16 x, u16 y, u16 width, u16 height, u8 fillVal)
{
    struct own_canvas canvas = CanvasOf(bitmap->pixels, bitmap->width, bitmap->height, TRUE);

    own_canvas_fill(&canvas, x, y, width, height, fillVal);
}

/* Fills the window's pixels, for all its name. */
void Window_FillTilemap(Window *window, u8 val)
{
    if (IsDeep(window)) {
        memset(window->pixels, val, window->width * window->height * 64);
    } else {
        /* One colour, or two side by side: both are asked for. */
        memset(window->pixels, val | val << 4, window->width * window->height * 32);
    }
}

void Window_BlitBitmapRect(Window *window, void *src, u16 srcX, u16 srcY, u16 srcWidth, u16 srcHeight, u16 destX,
    u16 destY, u16 destWidth, u16 destHeight)
{
    Window_BlitBitmapRectWithTransparency(window, src, srcX, srcY, srcWidth, srcHeight, destX, destY, destWidth,
        destHeight, 0);
}

void Window_BlitBitmapRectWithTransparency(Window *window, void *src, u16 srcX, u16 srcY, u16 srcWidth, u16 srcHeight,
    u16 destX, u16 destY, u16 destWidth, u16 destHeight, u16 transparent)
{
    struct own_canvas to = WindowCanvas(window);
    struct own_canvas from = CanvasOf(src, srcWidth, srcHeight, to.deep);

    Blit(from, &to, srcX, srcY, destX, destY, destWidth, destHeight, transparent);
}

void Window_FillRectWithColor(Window *window, u8 color, u16 x, u16 y, u16 width, u16 height)
{
    struct own_canvas canvas = WindowCanvas(window);

    own_canvas_fill(&canvas, x, y, width, height, color);
}

static void CopyGlyphRow(const struct own_canvas *to, const struct own_canvas *glyph, int row, int width, int x, int y,
    int firstColor)
{
    for (int i = 0; i < width && x + i < to->width && y < to->height; i++) {
        int index = own_canvas_get(glyph, i, row);

        if (index != 0) {
            own_canvas_put(to, x + i, y, firstColor + index);
        }
    }
}

/*
 * A glyph is two tiles across however narrow it is, in 4 bits a pixel, and its
 * colour 0 is see-through. An 8-bit window shows it in the window's own
 * palette. Each bit of `table` doubles a row, which is how tall text is made.
 *
 * Two things the original did are left out. Doubled rows that passed the bottom
 * of the window were written past the end of its memory, and the see-through
 * pixels of a doubled row took the background of the row above.
 */
void Window_CopyGlyph(Window *window, const u8 *glyphPixels, u16 srcWidth, u16 srcHeight, u16 destX, u16 destY,
    u16 table)
{
    BOOL deep = window->colorMode == BG_COLOR_MODE_8BPP;
    struct own_canvas to = CanvasOf(window->pixels, window->width * 8, window->height * 8, deep);
    struct own_canvas glyph = CanvasOf(glyphPixels, 16, srcHeight, FALSE);
    int firstColor = deep ? window->palette * 16 : 0;

    for (int row = 0, y = destY; row < srcHeight; row++, y++) {
        CopyGlyphRow(&to, &glyph, row, srcWidth, destX, y, firstColor);
        if (table >> row & 1) {
            y++;
            CopyGlyphRow(&to, &glyph, row, srcWidth, destX, y, firstColor);
        }
    }
}

void Window_Scroll(Window *window, u8 direction, u8 distance, u8 fillVal)
{
    struct own_canvas canvas = WindowCanvas(window);

    /* Nothing asks for the other two, and the original ignored them. */
    if (direction == SCROLL_DIRECTION_UP || direction == SCROLL_DIRECTION_DOWN) {
        own_canvas_scroll(&canvas, direction == SCROLL_DIRECTION_DOWN ? distance : -distance, fillVal);
    }
}
