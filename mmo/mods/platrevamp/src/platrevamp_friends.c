/*
 * platrevamp_friends.c -- the friends list on the Poketch.
 *
 * The store is platrevamp_client_friends (s2c 0x63 / 0x64 / 0x65 / 0x66).
 * This file paints eight rows of name and online state on stock id 1
 * (CALCULATOR). Add and remove are a widget-layer list, not this
 * screen.
 */

#include <stdio.h>
#include <string.h>

#include "../../../include/client.h"
#include "../../../include/friendswin.h"

#include "platrevamp_poketch_app.h"

typedef char platrevamp_friends_rows_match[
    (MMO_FRIENDSWIN_ROWS == PLATREVAMP_POKETCH_BODY_ROWS) ? 1 : -1];
typedef char platrevamp_friends_cols_match[
    (MMO_FRIENDSWIN_APP_COLS == PLATREVAMP_POKETCH_COLS) ? 1 : -1];
typedef char platrevamp_friends_app_rows_match[
    (MMO_FRIENDSWIN_APP_ROWS == PLATREVAMP_POKETCH_ROWS) ? 1 : -1];

static mmo_friendswin sWin;
static int sCount;
static int sOnline[PLATREVAMP_FRIEND_MAX];
static char sName[PLATREVAMP_FRIEND_MAX][MMO_CHAR_NAME_MAX + 1];

void platrevamp_friends_bind(const platrevamp_friends *f)
{
    int i, n;

    sCount = 0;
    memset(sName, 0, sizeof sName);
    memset(sOnline, 0, sizeof sOnline);
    if (f == NULL || !f->valid)
        return;
    n = f->count;
    if (n < 0)
        n = 0;
    if (n > PLATREVAMP_FRIEND_MAX)
        n = PLATREVAMP_FRIEND_MAX;
    for (i = 0; i < n; i++) {
        size_t k;
        const char *who = f->entry[i].name;

        for (k = 0; who[k] != '\0' && k < sizeof sName[i] - 1; k++)
            sName[i][k] = who[k];
        sName[i][k] = '\0';
        sOnline[i] = f->entry[i].online;
    }
    sCount = n;
}

static void fill_friends(platrevamp_poketch_rows *rows, void *ctx)
{
    mmo_friendswin_line list[PLATREVAMP_FRIEND_MAX];
    mmo_friendswin_app app;
    int i;

    (void)ctx;
    if (rows == NULL)
        return;
    memset(list, 0, sizeof list);
    for (i = 0; i < sCount; i++) {
        list[i].name = sName[i];
        list[i].online = sOnline[i];
    }
    mmo_friendswin_render(&sWin, list, sCount, &app);
    memset(rows, 0, sizeof(*rows));
    for (i = 0; i < PLATREVAMP_POKETCH_ROWS && i < MMO_FRIENDSWIN_APP_ROWS; i++) {
        size_t n = 0;

        while (app.line[i][n] != '\0' && n < PLATREVAMP_POKETCH_COLS) {
            rows->line[i][n] = app.line[i][n];
            n++;
        }
        rows->line[i][n] = '\0';
    }
}

static void on_friends_button(u32 buttonID, u32 buttonState, void *ctx)
{
    (void)ctx;
    (void)buttonState;
    /* Top half walks toward the start of the list; bottom half toward
     * the end. The bezel buttons stay the system's: they cycle apps. */
    mmo_friendswin_scroll(&sWin, buttonID == 0 ? -1 : 1, sCount);
}

BOOL platrevamp_friends_poketch_new(void **app, PoketchSystem *poketchSys,
                                 BgConfig *bgConfig, u32 appID)
{
    mmo_friendswin_line list[PLATREVAMP_FRIEND_MAX];
    mmo_friendswin_app layout;
    BOOL ok;
    int i;

    mmo_friendswin_reset(&sWin);
    ok = platrevamp_poketch_app_start(app, poketchSys, bgConfig, appID,
                                   fill_friends, NULL, on_friends_button);

    printf("platrevamp: poketch app %s (%u)\n", ok ? "started" : "failed", appID);
    if (!ok)
        return ok;
    printf("platrevamp: poketch friends ready\n");
    memset(list, 0, sizeof list);
    for (i = 0; i < sCount; i++) {
        list[i].name = sName[i];
        list[i].online = sOnline[i];
    }
    mmo_friendswin_render(&sWin, list, sCount, &layout);
    for (i = 0; i < MMO_FRIENDSWIN_APP_ROWS; i++)
        printf("platrevamp: poketch friends row %d [%s]\n", i, layout.line[i]);
    return ok;
}
