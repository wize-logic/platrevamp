/*
 * platrevamp_chat.c -- paint the chat window into the host surfaces.
 *
 * The engine's own Window/BG text is a heap, a layer and a palette slot
 * owned by whichever screen built them, so a map change or a battle
 * tears it down. A chat window has to outlive both, so the glyphs are
 * the engine's (Font_TryLoadGlyph, the same path a nameplate uses) and
 * the surface is the host RGB framebuffer, painted after the engine
 * renderer and before publish.
 *
 * Two-screen layout, measured against what already lives on each:
 * the overworld and the nameplates own the upper screen; the OSK
 * already owns the lower (touch) screen when a field is open. So the
 * log sits on the lower screen while walking, and moves to a strip
 * along the bottom of the upper screen while composing — the lower
 * screen is then the field. START opens and closes compose.
 */

#include <nitro.h>
#include <stdint.h>
#include <string.h>

#include "constants/charcode.h"

#include "charcode.h"
#include "font.h"
#include "render_text.h"

#include "pc_video.h"

#include "../../../include/charcode.h"
#include "../../../include/chatwin.h"
#include "../../../include/osk.h"

typedef char platrevamp_chat_charcode_width_check[sizeof(mmo_charcode) == sizeof(charcode_t) ? 1 : -1];

extern BOOL Font_HasManager(enum Font font);

/* Which palette index a decompressed glyph calls the letter is the last
 * text printer's choice, not a constant. platrevamp_font.c holds the reason
 * this has to be set before reading one from outside a printer. */
extern void platrevamp_glyph_colors(void);

#define LINE_H 14
#define PAD_X  4

static void FillRect(uint32_t *surf, int x, int y, int w, int h, uint32_t color)
{
    int px, py;

    for (py = y; py < y + h; py++) {
        if (py < 0 || py >= PC_VIDEO_HEIGHT)
            continue;
        for (px = x; px < x + w; px++) {
            if (px < 0 || px >= PC_VIDEO_WIDTH)
                continue;
            surf[py * PC_VIDEO_WIDTH + px] = color;
        }
    }
}

static uint32_t GlyphPixel(const TextGlyph *g, int x, int y)
{
    const u8 *tile = g->gfx + (y / 8) * 0x40 + (x / 8) * 0x20;
    u32 row = *(const u32 *)(tile + (y % 8) * 4);

    return (row >> ((x % 8) * 4)) & 0xF;
}

static void BlitGlyph(uint32_t *surf, const TextGlyph *g, int x, int y,
                      uint32_t fg)
{
    int gx, gy;
    uint32_t shadow = 0x00303038u;

    for (gy = 0; gy < g->height && gy < 16; gy++) {
        for (gx = 0; gx < g->width && gx < 16; gx++) {
            uint32_t v = GlyphPixel(g, gx, gy);
            int px = x + gx;
            int py = y + gy;

            if (v == 0 || px < 0 || px >= PC_VIDEO_WIDTH
                || py < 0 || py >= PC_VIDEO_HEIGHT)
                continue;
            surf[py * PC_VIDEO_WIDTH + px] = (v == 1) ? fg : shadow;
        }
    }
}

static int DrawLatin1(uint32_t *surf, int x, int y, const char *s, uint32_t fg)
{
    uint8_t utf16[MMO_CHATWIN_LINE * 2];
    mmo_charcode text[MMO_CHATWIN_LINE + 1];
    mmo_charcode_result r;
    size_t n = 0;
    int i, cx = x;

    if (s == NULL || !Font_HasManager(FONT_SYSTEM))
        return x;
    platrevamp_glyph_colors();
    while (s[n] != '\0' && n < MMO_CHATWIN_LINE) {
        utf16[n * 2] = (uint8_t)s[n];
        utf16[n * 2 + 1] = 0;
        n++;
    }
    r = mmo_utf16le_to_charcode(utf16, n * 2, text, MMO_CHATWIN_LINE + 1);
    for (i = 0; i < (int)r.written; i++) {
        const TextGlyph *g = Font_TryLoadGlyph(FONT_SYSTEM, text[i]);

        if (cx + g->width >= PC_VIDEO_WIDTH - PAD_X)
            break;
        BlitGlyph(surf, g, cx, y, fg);
        cx += g->width;
    }
    return cx;
}

void platrevamp_chat_draw(const mmo_chatwin *w, const mmo_chatwin_line *log, int n,
                       const osk_state *osk)
{
    uint32_t *surf;
    mmo_chatwin_row row;
    int i, vis, y, panel_y, upper;

    (void)osk;
    if (w == NULL || !mmo_chatwin_visible(w))
        return;

    /* Walking: log on the lower (touch) screen. Composing: the lower
     * screen is the field, so the last few lines move to a strip at
     * the bottom of the upper screen. */
    upper = mmo_chatwin_composing(w);
    surf = pc_video_surface(upper ? pc_video_upper_engine()
                                  : (pc_video_upper_engine() == PC_VIDEO_MAIN
                                         ? PC_VIDEO_SUB
                                         : PC_VIDEO_MAIN));
    if (surf == NULL)
        return;

    vis = mmo_chatwin_visible_count(w, n);
    panel_y = PC_VIDEO_HEIGHT - vis * LINE_H - 16;
    if (panel_y < 0)
        panel_y = 0;
    FillRect(surf, 0, panel_y, PC_VIDEO_WIDTH, PC_VIDEO_HEIGHT - panel_y,
             0x00101820u);

    y = panel_y + 2;
    for (i = 0; i < vis; i++) {
        if (!mmo_chatwin_get_row(w, log, n, i, &row))
            continue;
        DrawLatin1(surf, PAD_X, y, row.text, mmo_chatwin_color(row.type));
        y += LINE_H;
    }

    DrawLatin1(surf, PAD_X, PC_VIDEO_HEIGHT - 14,
               upper ? "ENTER SENDS  START CLOSES" : "START TO TALK",
               0x00A0A0A8u);
}
