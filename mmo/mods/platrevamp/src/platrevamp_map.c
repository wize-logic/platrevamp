/*
 * platrevamp_map.c -- who is on this map, on the Poketch.
 *
 * The store is platrevamp_client_live_entities (the crowd PresenceService
 * already drives). This file paints those names on stock id 3
 * (PEDOMETER). The local player is not a crowd slot, so an empty
 * map is HERE / NONE.
 */

#include <stdio.h>
#include <string.h>

#include "../../../include/client.h"
#include "../../../include/entity.h"
#include "../../../include/mapwin.h"

#include "platrevamp_poketch_app.h"

typedef char platrevamp_map_rows_match[
    (MMO_MAPWIN_ROWS == PLATREVAMP_POKETCH_BODY_ROWS) ? 1 : -1];
typedef char platrevamp_map_cols_match[
    (MMO_MAPWIN_APP_COLS == PLATREVAMP_POKETCH_COLS) ? 1 : -1];
typedef char platrevamp_map_app_rows_match[
    (MMO_MAPWIN_APP_ROWS == PLATREVAMP_POKETCH_ROWS) ? 1 : -1];
typedef char platrevamp_map_crowd_fit[
    (PLATREVAMP_ENTITY_NETID_CEIL >= MMO_MAPWIN_ROWS) ? 1 : -1];

static mmo_mapwin sWin;
static int sCount;
static int sLogged;
static char sName[PLATREVAMP_ENTITY_NETID_CEIL][PLATREVAMP_ENTITY_NAME_MAX];

static void log_rows(const mmo_mapwin_app *layout)
{
    int i;

    if (layout == NULL)
        return;
    for (i = 0; i < MMO_MAPWIN_APP_ROWS; i++)
        printf("platrevamp: poketch map row %d [%s]\n", i, layout->line[i]);
    sLogged = sCount;
}

void platrevamp_map_bind(const platrevamp_event *evs, int n)
{
    int i;

    sCount = 0;
    memset(sName, 0, sizeof sName);
    if (evs == NULL || n <= 0)
        return;
    if (n > PLATREVAMP_ENTITY_NETID_CEIL)
        n = PLATREVAMP_ENTITY_NETID_CEIL;
    for (i = 0; i < n; i++) {
        size_t k;
        const char *who = evs[i].entity.name;

        for (k = 0; who[k] != '\0' && k < sizeof sName[i] - 1; k++)
            sName[i][k] = who[k];
        sName[i][k] = '\0';
    }
    sCount = n;
}

static void fill_map(platrevamp_poketch_rows *rows, void *ctx)
{
    mmo_mapwin_line list[PLATREVAMP_ENTITY_NETID_CEIL];
    mmo_mapwin_app app;
    int i;

    (void)ctx;
    if (rows == NULL)
        return;
    memset(list, 0, sizeof list);
    for (i = 0; i < sCount; i++)
        list[i].name = sName[i];
    mmo_mapwin_render(&sWin, list, sCount, &app);
    /* InitApp runs before the join-burst crowd is seated, so New()
     * prints HERE / NONE; fill reprints when the bound count moves. */
    if (sCount != sLogged)
        log_rows(&app);
    memset(rows, 0, sizeof(*rows));
    for (i = 0; i < PLATREVAMP_POKETCH_ROWS && i < MMO_MAPWIN_APP_ROWS; i++) {
        size_t n = 0;

        while (app.line[i][n] != '\0' && n < PLATREVAMP_POKETCH_COLS) {
            rows->line[i][n] = app.line[i][n];
            n++;
        }
        rows->line[i][n] = '\0';
    }
}

static void on_map_button(u32 buttonID, u32 buttonState, void *ctx)
{
    (void)ctx;
    (void)buttonState;
    /* Top half walks toward the start of the list; bottom half toward
     * the end. The bezel buttons stay the system's: they cycle apps. */
    mmo_mapwin_scroll(&sWin, buttonID == 0 ? -1 : 1, sCount);
}

BOOL platrevamp_map_poketch_new(void **app, PoketchSystem *poketchSys,
                             BgConfig *bgConfig, u32 appID)
{
    mmo_mapwin_line list[PLATREVAMP_ENTITY_NETID_CEIL];
    mmo_mapwin_app layout;
    BOOL ok;
    int i;

    mmo_mapwin_reset(&sWin);
    ok = platrevamp_poketch_app_start(app, poketchSys, bgConfig, appID,
                                   fill_map, NULL, on_map_button);

    printf("platrevamp: poketch app %s (%u)\n", ok ? "started" : "failed", appID);
    if (!ok)
        return ok;
    printf("platrevamp: poketch map ready\n");
    memset(list, 0, sizeof list);
    for (i = 0; i < sCount; i++)
        list[i].name = sName[i];
    mmo_mapwin_render(&sWin, list, sCount, &layout);
    log_rows(&layout);
    return ok;
}
