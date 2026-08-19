/* platrevamp_poketch.c — the engine Poketch is the second screen.
 *
 * ov5_021EA728 loads the Poketch overlay when the save says the
 * device is on and FLAG_POKETCH_HIDDEN is clear; otherwise it loads
 * the unavailable ball. A new save inits the digital watch and leaves
 * the device off, so a story flag used to decide the lower screen.
 * A session (or BOOT_WORLD) enables it before the field starts, and
 * registers the six-id roster. Cycle order is app-id order:
 * Poketch_IncrementAppID walks appRegistry by index. Adding a 26th
 * app id would need the generated enum, an overlay pair, the dispatch
 * table, a text-bank name and the graphics NARC.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "applications/poketch/poketch_system.h"
#include "field/field_system.h"
#include "field_system.h"
#include "field_task.h"
#include "poketch.h"
#include "savedata.h"
#include "system_flags.h"
#include "vars_flags.h"

#include "platrevamp_poketch_app.h"

/* Roster in cycle order. Chat wants 0 (boot app). Party keeps 4
 * and is taken as a glance over the server store. 1 / 2 / 3 / 5
 * follow so Increment walks chat → friends → guild → map → party
 * → net. Compile-time equals pin the enum. */
static const enum PoketchAppID sRoster[] = {
    POKETCH_APPID_DIGITALWATCH,
    POKETCH_APPID_CALCULATOR,
    POKETCH_APPID_MEMOPAD,
    POKETCH_APPID_PEDOMETER,
    POKETCH_APPID_PARTYSTATUS,
    POKETCH_APPID_FRIENDSHIPCHECKER,
};

typedef char platrevamp_poketch_watch_is_0[(POKETCH_APPID_DIGITALWATCH == 0) ? 1 : -1];
typedef char platrevamp_poketch_calc_is_1[(POKETCH_APPID_CALCULATOR == 1) ? 1 : -1];
typedef char platrevamp_poketch_memo_is_2[(POKETCH_APPID_MEMOPAD == 2) ? 1 : -1];
typedef char platrevamp_poketch_pedo_is_3[(POKETCH_APPID_PEDOMETER == 3) ? 1 : -1];
typedef char platrevamp_poketch_party_is_4[(POKETCH_APPID_PARTYSTATUS == 4) ? 1 : -1];
typedef char platrevamp_poketch_friend_is_5[(POKETCH_APPID_FRIENDSHIPCHECKER == 5) ? 1 : -1];

static int we_take(enum PoketchAppID id)
{
    return id >= POKETCH_APPID_DIGITALWATCH
        && id <= POKETCH_APPID_FRIENDSHIPCHECKER;
}

static const char *app_name(enum PoketchAppID id)
{
    switch (id) {
    case POKETCH_APPID_DIGITALWATCH:
        return "chat";
    case POKETCH_APPID_CALCULATOR:
        return "friends";
    case POKETCH_APPID_MEMOPAD:
        return "guild";
    case POKETCH_APPID_PEDOMETER:
        return "map";
    case POKETCH_APPID_PARTYSTATUS:
        return "party";
    case POKETCH_APPID_FRIENDSHIPCHECKER:
        return "net";
    default:
        return "?";
    }
}

static enum PoketchAppID want_app(void)
{
    const char *env = getenv("PLATREVAMP_POKETCH");

    if (env == NULL || env[0] == '\0' || env[0] == '0')
        return POKETCH_APPID_DIGITALWATCH;
    if (strcmp(env, "watch") == 0 || strcmp(env, "chat") == 0)
        return POKETCH_APPID_DIGITALWATCH;
    if (strcmp(env, "friends") == 0)
        return POKETCH_APPID_CALCULATOR;
    if (strcmp(env, "guild") == 0)
        return POKETCH_APPID_MEMOPAD;
    if (strcmp(env, "map") == 0)
        return POKETCH_APPID_PEDOMETER;
    if (strcmp(env, "party") == 0)
        return POKETCH_APPID_PARTYSTATUS;
    if (strcmp(env, "net") == 0)
        return POKETCH_APPID_FRIENDSHIPCHECKER;
    return POKETCH_APPID_DIGITALWATCH;
}

static void select_app(Poketch *poketch, enum PoketchAppID want)
{
    int guard;

    if (!Poketch_IsAppRegistered(poketch, want))
        return;
    for (guard = 0; guard < POKETCH_APPID_MAX; guard++) {
        if (Poketch_CurrentAppID(poketch) == want)
            return;
        Poketch_IncrementAppID(poketch);
    }
}

/* Walk IncrementAppID once around and print the ids it lands on.
 * That walk, not sAppOverlayIDs, is the order a player sees. */
static void report_cycle(Poketch *poketch)
{
    enum PoketchAppID start, id;
    char buf[64];
    int i, pos;

    start = Poketch_CurrentAppID(poketch);
    pos = 0;
    for (i = 0; i < POKETCH_APPID_MAX; i++) {
        id = (enum PoketchAppID)Poketch_IncrementAppID(poketch);
        if (pos > 0 && pos < (int)sizeof buf - 1)
            buf[pos++] = ',';
        if (pos < (int)sizeof buf - 2)
            pos += snprintf(buf + pos, sizeof buf - (size_t)pos, "%d", (int)id);
        if (id == start)
            break;
    }
    buf[pos < (int)sizeof buf ? pos : (int)sizeof buf - 1] = '\0';
    printf("platrevamp: poketch cycle %s\n", buf);
}

/* Re-point every roster id we take. */
void platrevamp_poketch_take(PoketchSystem *poketchSys)
{
    enum PoketchAppID id;

    if (poketchSys == NULL)
        return;

    id = PoketchSystem_CurrentAppID(poketchSys);
    if (!we_take(id))
        return;

    if (id == POKETCH_APPID_DIGITALWATCH)
        PoketchSystem_SetAppFunctions(platrevamp_chat_poketch_new, platrevamp_poketch_app_exit);
    else if (id == POKETCH_APPID_CALCULATOR)
        PoketchSystem_SetAppFunctions(platrevamp_friends_poketch_new, platrevamp_poketch_app_exit);
    else if (id == POKETCH_APPID_MEMOPAD)
        PoketchSystem_SetAppFunctions(platrevamp_guild_poketch_new, platrevamp_poketch_app_exit);
    else if (id == POKETCH_APPID_PEDOMETER)
        PoketchSystem_SetAppFunctions(platrevamp_map_poketch_new, platrevamp_poketch_app_exit);
    else if (id == POKETCH_APPID_PARTYSTATUS)
        PoketchSystem_SetAppFunctions(platrevamp_party_poketch_new, platrevamp_poketch_app_exit);
    else if (id == POKETCH_APPID_FRIENDSHIPCHECKER)
        PoketchSystem_SetAppFunctions(platrevamp_net_poketch_new, platrevamp_poketch_app_exit);
    else
        PoketchSystem_SetAppFunctions(platrevamp_poketch_app_new, platrevamp_poketch_app_exit);
    printf("platrevamp: poketch take %s (%d)\n", app_name(id), (int)id);
}

void platrevamp_poketch_seat(SaveData *save)
{
    Poketch *poketch;
    VarsFlags *flags;
    enum PoketchAppID want;
    char roster[32];
    int i, n, pos;

    if (save == NULL)
        return;

    poketch = SaveData_GetPoketch(save);
    flags = SaveData_GetVarsFlags(save);
    if (poketch == NULL || flags == NULL)
        return;

    Poketch_Enable(poketch);
    SystemFlag_ClearPoketchHidden(flags);

    n = 0;
    pos = 0;
    roster[0] = '\0';
    for (i = 0; i < (int)(sizeof sRoster / sizeof sRoster[0]); i++) {
        if (Poketch_IsAppRegistered(poketch, sRoster[i])
            || Poketch_RegisterApp(poketch, sRoster[i])) {
            if (pos > 0 && pos < (int)sizeof roster - 1)
                roster[pos++] = ',';
            if (pos < (int)sizeof roster - 2)
                pos += snprintf(roster + pos, sizeof roster - (size_t)pos,
                                "%d", (int)sRoster[i]);
            n++;
        }
    }
    roster[pos < (int)sizeof roster ? pos : (int)sizeof roster - 1] = '\0';
    printf("platrevamp: poketch roster %s\n", roster);

    report_cycle(poketch);

    want = want_app();
    select_app(poketch, want);

    printf("platrevamp: poketch enabled, %d app(s), current %s\n",
           n, app_name(Poketch_CurrentAppID(poketch)));
    printf("platrevamp: poketch template %s\n",
           (platrevamp_poketch_app_new != NULL && platrevamp_poketch_app_exit != NULL)
               ? "ready"
               : "missing");
}

void platrevamp_poketch_report(FieldSystem *fs)
{
    Poketch *poketch;
    PoketchSystem *sys;
    static int reported;

    if (reported || fs == NULL || fs->saveData == NULL)
        return;
    if (!FieldSystem_IsRunningFieldMap(fs))
        return;

    poketch = SaveData_GetPoketch(fs->saveData);
    sys = FieldSystem_GetPoketchSystem();
    printf("platrevamp: poketch %s, app %s (%d), system %s\n",
           (poketch != NULL && Poketch_IsEnabled(poketch)) ? "on" : "off",
           poketch != NULL
               ? app_name(Poketch_CurrentAppID(poketch))
               : "-",
           poketch != NULL ? (int)Poketch_CurrentAppID(poketch) : -1,
           sys != NULL ? "live" : "unavailable");
    reported = 1;
}
