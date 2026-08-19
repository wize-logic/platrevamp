/*
 * platrevamp_net.c -- the connection, on the Poketch.
 *
 * The store is the client's coarse status, the last teardown
 * sentence, and the battle hold. This file paints those on stock
 * id 5 (FRIENDSHIPCHECKER). The no-field NET line is the ROM font
 * on the host surface. There is no RTT on the wire this client speaks (0x20 is
 * empty and unanswered; 0xC2 is a session blob, not a ping), so
 * the footer is NONE.
 */

#include <stdio.h>
#include <string.h>

#include "../../../include/client.h"
#include "../../../include/netwin.h"
#include "../../../include/status_channel.h"

#include "platrevamp_poketch_app.h"

typedef char platrevamp_net_reason_match[
    (MMO_NETWIN_REASON_ROWS == PLATREVAMP_POKETCH_BODY_ROWS - 2) ? 1 : -1];
typedef char platrevamp_net_cols_match[
    (MMO_NETWIN_APP_COLS == PLATREVAMP_POKETCH_COLS) ? 1 : -1];
typedef char platrevamp_net_app_rows_match[
    (MMO_NETWIN_APP_ROWS == PLATREVAMP_POKETCH_ROWS) ? 1 : -1];

static int sLatency = -1;
static int sHaveLast;
static char sStatus[32];
static char sReason[PLATREVAMP_STATUS_REASON];
static char sBattle[24];
static char sLast[MMO_NETWIN_APP_ROWS][MMO_NETWIN_APP_COLS + 1];

static void copy_field(char *dst, size_t cap, const char *src)
{
    size_t k;

    if (dst == NULL || cap == 0)
        return;
    if (src == NULL)
        src = "";
    for (k = 0; src[k] != '\0' && k < cap - 1; k++)
        dst[k] = src[k];
    dst[k] = '\0';
}

static void log_rows(const mmo_netwin_app *layout)
{
    int i;

    if (layout == NULL)
        return;
    for (i = 0; i < MMO_NETWIN_APP_ROWS; i++)
        printf("platrevamp: poketch net row %d [%s]\n", i, layout->line[i]);
    memcpy(sLast, layout->line, sizeof sLast);
    sHaveLast = 1;
}

void platrevamp_net_bind(const platrevamp_client *c, uint32_t flags,
                      const char *reason)
{
    platrevamp_status st;
    platrevamp_battle_state battle;

    sLatency = -1;
    sStatus[0] = '\0';
    sReason[0] = '\0';
    sBattle[0] = '\0';
    if (c == NULL)
        return;
    st = platrevamp_client_status(c);
    copy_field(sStatus, sizeof sStatus,
               platrevamp_status_caption((uint32_t)st, flags));
    if ((st == PLATREVAMP_FAILED || st == PLATREVAMP_DISCONNECTED)
        && reason != NULL && reason[0] != '\0')
        copy_field(sReason, sizeof sReason, reason);
    battle = platrevamp_client_battle_state(c);
    if (battle == PLATREVAMP_BATTLE_ENTERING)
        copy_field(sBattle, sizeof sBattle, "BATTLE...");
    else if (battle == PLATREVAMP_BATTLE_ACTIVE)
        copy_field(sBattle, sizeof sBattle, "IN BATTLE - B TO RUN");
}

static void fill_net(platrevamp_poketch_rows *rows, void *ctx)
{
    mmo_netwin_view view;
    mmo_netwin_app app;
    int i;

    (void)ctx;
    if (rows == NULL)
        return;
    memset(&view, 0, sizeof view);
    view.status = sStatus;
    view.latency_ms = sLatency;
    view.reason = sReason;
    view.battle = sBattle;
    mmo_netwin_render(&view, &app);
    /* InitApp can run before the first fail lands, so New() may
     * print CONNECTING / NONE; fill reprints when the bound rows
     * move. */
    if (sHaveLast && memcmp(sLast, app.line, sizeof sLast) != 0)
        log_rows(&app);
    memset(rows, 0, sizeof(*rows));
    for (i = 0; i < PLATREVAMP_POKETCH_ROWS && i < MMO_NETWIN_APP_ROWS; i++) {
        size_t n = 0;

        while (app.line[i][n] != '\0' && n < PLATREVAMP_POKETCH_COLS) {
            rows->line[i][n] = app.line[i][n];
            n++;
        }
        rows->line[i][n] = '\0';
    }
}

BOOL platrevamp_net_poketch_new(void **app, PoketchSystem *poketchSys,
                             BgConfig *bgConfig, u32 appID)
{
    mmo_netwin_view view;
    mmo_netwin_app layout;
    BOOL ok;

    sHaveLast = 0;
    ok = platrevamp_poketch_app_start(app, poketchSys, bgConfig, appID,
                                   fill_net, NULL, NULL);

    printf("platrevamp: poketch app %s (%u)\n", ok ? "started" : "failed", appID);
    if (!ok)
        return ok;
    printf("platrevamp: poketch net ready\n");
    memset(&view, 0, sizeof view);
    view.status = sStatus;
    view.latency_ms = sLatency;
    view.reason = sReason;
    view.battle = sBattle;
    mmo_netwin_render(&view, &layout);
    log_rows(&layout);
    return ok;
}
