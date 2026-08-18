/* platrevamp_poketch.c — the engine Poketch is the second screen.
 *
 * ov5_021EA728 loads the Poketch overlay when the save says the
 * device is on and FLAG_POKETCH_HIDDEN is clear; otherwise it loads
 * the unavailable ball. A new save inits the digital watch and leaves
 * the device off, so a story flag used to decide the lower screen.
 * A session (or BOOT_WORLD) enables it before the field starts, and
 * registers the apps that already match a party monitor and a map.
 * Adding a 26th app id would need the generated enum, an overlay
 * pair, the dispatch table, a text-bank name and the graphics NARC.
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

static const enum PoketchAppID sApps[] = {
    POKETCH_APPID_DIGITALWATCH,
    POKETCH_APPID_PARTYSTATUS,
    POKETCH_APPID_MARKINGMAP,
};

static const char *app_name(enum PoketchAppID id)
{
    switch (id) {
    case POKETCH_APPID_DIGITALWATCH:
        return "watch";
    case POKETCH_APPID_PARTYSTATUS:
        return "party";
    case POKETCH_APPID_MARKINGMAP:
        return "map";
    default:
        return "?";
    }
}

static enum PoketchAppID want_app(void)
{
    const char *env = getenv("PLATREVAMP_POKETCH");

    if (env == NULL || env[0] == '\0' || env[0] == '0')
        return POKETCH_APPID_DIGITALWATCH;
    if (strcmp(env, "party") == 0)
        return POKETCH_APPID_PARTYSTATUS;
    if (strcmp(env, "map") == 0)
        return POKETCH_APPID_MARKINGMAP;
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

void platrevamp_poketch_seat(SaveData *save)
{
    Poketch *poketch;
    VarsFlags *flags;
    enum PoketchAppID want;
    int i, n;

    if (save == NULL)
        return;

    poketch = SaveData_GetPoketch(save);
    flags = SaveData_GetVarsFlags(save);
    if (poketch == NULL || flags == NULL)
        return;

    Poketch_Enable(poketch);
    SystemFlag_ClearPoketchHidden(flags);

    n = 0;
    for (i = 0; i < (int)(sizeof sApps / sizeof sApps[0]); i++) {
        if (Poketch_IsAppRegistered(poketch, sApps[i])
            || Poketch_RegisterApp(poketch, sApps[i]))
            n++;
    }

    want = want_app();
    select_app(poketch, want);

    printf("platrevamp: poketch enabled, %d app(s), current %s\n",
           n, app_name(Poketch_CurrentAppID(poketch)));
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
