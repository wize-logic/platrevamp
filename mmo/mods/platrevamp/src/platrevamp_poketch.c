/* platrevamp_poketch.c — the Poketch is enabled and left alone.
 *
 * ov5_021EA728 loads the Poketch overlay when the save says the device is
 * on and FLAG_POKETCH_HIDDEN is clear; otherwise it loads the unavailable
 * ball. A new save inits the digital watch and leaves the device off, so a
 * story flag used to decide the lower screen. A session (or BOOT_WORLD)
 * enables it before the field starts, and that is now ALL this file does.
 *
 * The six platrevamp apps that used to be re-pointed onto the stock roster —
 * chat on the watch, friends on the calculator, and the rest — are gone
 * with the app-template framework and the poketch_system.c patch that
 * installed them. Modern UI is the window's own layer (mmo/UI.md); the one
 * poketch behaviour kept is on the window's side of the page: whenever the
 * guest says the lower screen is the Poketch, the window draws no second
 * screen at all. The device still runs (vanilla, the watch), because a
 * running PoketchSystem is exactly how the guest knows to say so, and
 * because a headless run keeps the console's own screen.
 */

#include <stdio.h>

#include "field/field_system.h"
#include "field_system.h"
#include "poketch.h"
#include "savedata.h"
#include "system_flags.h"
#include "vars_flags.h"

void platrevamp_poketch_seat(SaveData *save)
{
    Poketch *poketch;
    VarsFlags *flags;

    if (save == NULL)
        return;

    poketch = SaveData_GetPoketch(save);
    flags = SaveData_GetVarsFlags(save);
    if (poketch == NULL || flags == NULL)
        return;

    Poketch_Enable(poketch);
    SystemFlag_ClearPoketchHidden(flags);
    printf("platrevamp: poketch enabled, vanilla apps\n");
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
    printf("platrevamp: poketch %s, system %s\n",
           (poketch != NULL && Poketch_IsEnabled(poketch)) ? "on" : "off",
           sys != NULL ? "live" : "unavailable");
    reported = 1;
}
