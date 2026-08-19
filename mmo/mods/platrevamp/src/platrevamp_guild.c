/*
 * platrevamp_guild.c -- the guild glance on the Poketch.
 *
 * The store is platrevamp_client_guild (s2c 0x80 / 0x81 / 0x88 / 0x86 /
 * 0x89). This file paints the MOTD, who is on, and that the log
 * moved, on stock id 2 (MEMOPAD). Invite, kick, rank and the roster
 * are a widget-layer list or a full-screen application, not this
 * screen.
 */

#include <stdio.h>
#include <string.h>

#include "../../../include/client.h"
#include "../../../include/guildwin.h"

#include "platrevamp_poketch_app.h"

typedef char platrevamp_guild_motd_match[
    (MMO_GUILDWIN_MOTD_ROWS == 2) ? 1 : -1];
typedef char platrevamp_guild_online_match[
    (MMO_GUILDWIN_ONLINE_ROWS == PLATREVAMP_POKETCH_BODY_ROWS - 2) ? 1 : -1];
typedef char platrevamp_guild_cols_match[
    (MMO_GUILDWIN_APP_COLS == PLATREVAMP_POKETCH_COLS) ? 1 : -1];
typedef char platrevamp_guild_app_rows_match[
    (MMO_GUILDWIN_APP_ROWS == PLATREVAMP_POKETCH_ROWS) ? 1 : -1];

static mmo_guildwin sWin;
static int sInGuild;
static int sLogValid;
static int sLogCount;
static int sCount;
static int sOnline[PLATREVAMP_GUILD_MEMBER_MAX];
static char sName[PLATREVAMP_GUILD_MEMBER_MAX][MMO_CHAR_NAME_MAX + 1];
static char sGuildName[MMO_GUILD_NAME_MAX + 1];
static char sTag[MMO_GUILD_TAG_MAX + 1];
static char sMotd[MMO_GUILD_MOTD_MAX + 1];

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

void platrevamp_guild_bind(const platrevamp_guild *g)
{
    int i, n;

    sInGuild = 0;
    sLogValid = 0;
    sLogCount = 0;
    sCount = 0;
    memset(sName, 0, sizeof sName);
    memset(sOnline, 0, sizeof sOnline);
    memset(sGuildName, 0, sizeof sGuildName);
    memset(sTag, 0, sizeof sTag);
    memset(sMotd, 0, sizeof sMotd);
    if (g == NULL || !g->valid || !g->in_guild)
        return;
    sInGuild = 1;
    copy_field(sGuildName, sizeof sGuildName, g->profile.name);
    copy_field(sTag, sizeof sTag, g->profile.tag);
    copy_field(sMotd, sizeof sMotd, g->profile.message);
    sLogValid = g->log_valid;
    sLogCount = g->log_total;
    n = g->member_count;
    if (n < 0)
        n = 0;
    if (n > PLATREVAMP_GUILD_MEMBER_MAX)
        n = PLATREVAMP_GUILD_MEMBER_MAX;
    for (i = 0; i < n; i++) {
        copy_field(sName[i], sizeof sName[i], g->member[i].name);
        sOnline[i] = g->member[i].online;
    }
    sCount = n;
}

static void fill_guild(platrevamp_poketch_rows *rows, void *ctx)
{
    mmo_guildwin_line list[PLATREVAMP_GUILD_MEMBER_MAX];
    mmo_guildwin_view view;
    mmo_guildwin_app app;
    int i;

    (void)ctx;
    if (rows == NULL)
        return;
    memset(&view, 0, sizeof view);
    view.in_guild = sInGuild;
    view.name = sGuildName;
    view.tag = sTag;
    view.motd = sMotd;
    view.log_valid = sLogValid;
    view.log_count = sLogCount;
    memset(list, 0, sizeof list);
    for (i = 0; i < sCount; i++) {
        list[i].name = sName[i];
        list[i].online = sOnline[i];
    }
    mmo_guildwin_render(&sWin, &view, list, sCount, &app);
    memset(rows, 0, sizeof(*rows));
    for (i = 0; i < PLATREVAMP_POKETCH_ROWS && i < MMO_GUILDWIN_APP_ROWS; i++) {
        size_t n = 0;

        while (app.line[i][n] != '\0' && n < PLATREVAMP_POKETCH_COLS) {
            rows->line[i][n] = app.line[i][n];
            n++;
        }
        rows->line[i][n] = '\0';
    }
}

static void on_guild_button(u32 buttonID, u32 buttonState, void *ctx)
{
    int online;
    int i;

    (void)ctx;
    (void)buttonState;
    online = 0;
    for (i = 0; i < sCount; i++) {
        if (sOnline[i])
            online++;
    }
    /* Top half walks toward the start of who is on; bottom half
     * toward the end. The bezel buttons stay the system's: they
     * cycle apps. */
    mmo_guildwin_scroll(&sWin, buttonID == 0 ? -1 : 1, online);
}

BOOL platrevamp_guild_poketch_new(void **app, PoketchSystem *poketchSys,
                               BgConfig *bgConfig, u32 appID)
{
    mmo_guildwin_line list[PLATREVAMP_GUILD_MEMBER_MAX];
    mmo_guildwin_view view;
    mmo_guildwin_app layout;
    BOOL ok;
    int i;

    mmo_guildwin_reset(&sWin);
    ok = platrevamp_poketch_app_start(app, poketchSys, bgConfig, appID,
                                   fill_guild, NULL, on_guild_button);

    printf("platrevamp: poketch app %s (%u)\n", ok ? "started" : "failed", appID);
    if (!ok)
        return ok;
    printf("platrevamp: poketch guild ready\n");
    memset(&view, 0, sizeof view);
    view.in_guild = sInGuild;
    view.name = sGuildName;
    view.tag = sTag;
    view.motd = sMotd;
    view.log_valid = sLogValid;
    view.log_count = sLogCount;
    memset(list, 0, sizeof list);
    for (i = 0; i < sCount; i++) {
        list[i].name = sName[i];
        list[i].online = sOnline[i];
    }
    mmo_guildwin_render(&sWin, &view, list, sCount, &layout);
    for (i = 0; i < MMO_GUILDWIN_APP_ROWS; i++)
        printf("platrevamp: poketch guild row %d [%s]\n", i, layout.line[i]);
    return ok;
}
