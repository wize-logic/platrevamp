/*
 * platrevamp_chat.c -- paint the chat window.
 *
 * The walking log lives on the Poketch (id 0, SUB_2, stock bezel).
 * Compose is the re-hosted engine keyboard in the same window; the log
 * moves to the host RGB strip on the upper screen while a line is
 * being typed. A battle, a map change and the lobby have no device,
 * so the framebuffer path still paints both the log and the keyboard.
 *
 * The 16-line ring and the ten-row layout live in chatwin.c. This file
 * binds them to the device and to the host surfaces.
 */

#include <nitro.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "constants/charcode.h"

#include "charcode.h"
#include "field_system.h"
#include "field_task.h"
#include "font.h"
#include "render_text.h"

#include "pc_video.h"

#include "../../../include/charcode.h"
#include "../../../include/chatwin.h"
#include "../../../include/osk.h"

#include "platrevamp_poketch_app.h"

/* pc/patches/src/field_system.c.patch — NULL when no map is loaded. */
extern FieldSystem *pc_lab_field_system(void);

typedef char platrevamp_chat_charcode_width_check[sizeof(mmo_charcode) == sizeof(charcode_t) ? 1 : -1];

extern BOOL Font_HasManager(enum Font font);

/* Which palette index a decompressed glyph calls the letter is the last
 * text printer's choice, not a constant. platrevamp_font.c holds the reason
 * this has to be set before reading one from outside a printer. */
extern void platrevamp_glyph_colors(void);
extern int platrevamp_font_draw_latin1(uint32_t *surf, int x, int y, const char *s,
                                    uint32_t fg);

#define LINE_H 14
#define PAD_X  4
#define CHAT_SNAP 16

static mmo_chatwin *sWin;
static const osk_state *sOsk;
static mmo_chatwin_line sLine[CHAT_SNAP];
static char sSender[CHAT_SNAP][32];
static char sText[CHAT_SNAP][MMO_CHATWIN_LINE];
static int sN;

static int chat_on_device(void)
{
    FieldSystem *fs = pc_lab_field_system();

    if (fs == NULL || !FieldSystem_IsRunningFieldMap(fs))
        return 0;
    return FieldSystem_GetPoketchSystem() != NULL;
}

void platrevamp_chat_bind(mmo_chatwin *w, const mmo_chatwin_line *log, int n,
                       const osk_state *osk)
{
    int i;

    sWin = w;
    sOsk = osk;
    if (n < 0)
        n = 0;
    if (n > CHAT_SNAP)
        n = CHAT_SNAP;
    sN = n;
    memset(sLine, 0, sizeof sLine);
    memset(sSender, 0, sizeof sSender);
    memset(sText, 0, sizeof sText);
    if (log == NULL) {
        sN = 0;
        return;
    }
    for (i = 0; i < sN; i++) {
        const char *who = log[i].sender != NULL ? log[i].sender : "";
        const char *text = log[i].text != NULL ? log[i].text : "";
        size_t k;

        sLine[i].type = log[i].type;
        for (k = 0; who[k] != '\0' && k < sizeof sSender[i] - 1; k++)
            sSender[i][k] = who[k];
        for (k = 0; text[k] != '\0' && k < sizeof sText[i] - 1; k++)
            sText[i][k] = text[k];
        sLine[i].sender = sSender[i];
        sLine[i].text = sText[i];
    }
}

static void fill_chat(platrevamp_poketch_rows *rows, void *ctx)
{
    mmo_chatwin_app app;
    int i;

    (void)ctx;
    if (rows == NULL)
        return;
    memset(&app, 0, sizeof app);
    mmo_chatwin_render_app(sWin, sLine, sN, &app, sOsk);
    memset(rows, 0, sizeof(*rows));
    for (i = 0; i < PLATREVAMP_POKETCH_ROWS && i < MMO_CHATWIN_APP_ROWS; i++) {
        size_t n = 0;
        while (app.line[i][n] != '\0' && n < PLATREVAMP_POKETCH_COLS) {
            rows->line[i][n] = app.line[i][n];
            n++;
        }
        rows->line[i][n] = '\0';
    }
}

static void on_chat_button(u32 buttonID, u32 buttonState, void *ctx)
{
    (void)ctx;
    (void)buttonState;
    if (sWin == NULL)
        return;
    if (mmo_chatwin_composing(sWin))
        return;
    mmo_chatwin_scroll(sWin, buttonID == 0 ? 1 : -1, sN);
}

BOOL platrevamp_chat_poketch_new(void **app, PoketchSystem *poketchSys, BgConfig *bgConfig, u32 appID)
{
    BOOL ok = platrevamp_poketch_app_start(app, poketchSys, bgConfig, appID,
                                        fill_chat, NULL, on_chat_button);

    printf("platrevamp: poketch app %s (%u)\n", ok ? "started" : "failed", appID);
    if (ok)
        printf("platrevamp: poketch chat ready\n");
    return ok;
}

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

static int DrawLatin1(uint32_t *surf, int x, int y, const char *s, uint32_t fg)
{
    if (s == NULL || !Font_HasManager(FONT_SYSTEM))
        return x;
    return platrevamp_font_draw_latin1(surf, x, y, s, fg);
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

    /* Composing on the device: the Poketch app owns the keyboard and
     * the log is the upper strip. Composing with no device: this
     * function still paints the log on the upper strip; draw_osk paints
     * the keys. Walking: the device owns the log whenever the field
     * is up; the framebuffer path stays for everything else. */
    upper = mmo_chatwin_composing(w);
    if (!upper && chat_on_device())
        return;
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
