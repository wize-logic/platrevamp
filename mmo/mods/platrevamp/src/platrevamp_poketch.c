/* platrevamp_poketch.c — the device is the story's to switch on.
 *
 * ov5_021EA728 loads the Poketch overlay when the save says the device is on
 * and FLAG_POKETCH_HIDDEN is clear; otherwise it loads the unavailable ball.
 * A new save inits the digital watch and leaves the device off, and the
 * Poketch Co president in Jubilife is what turns it on.
 *
 * This file used to switch it on itself, at every join, for a reason that has
 * stopped being one. The window hides the second screen whenever the guest
 * says the lower one is the Poketch (mmo/UI.md), and the guest used to decide
 * that by asking whether a PoketchSystem was running -- so the device had to
 * run for the screen to be hidden. It does not any more: platrevamp_hud.c reads
 * the field instead, and the unavailable placeholder is exactly as much a
 * screen this window never draws as the watch is. So the enable was doing
 * nothing for the picture, and it was doing something to the game.
 *
 * WHAT IT WAS DOING TO THE GAME. `ScrCmd_131`, the command in the middle of
 * JubilifeCity_GivePoketch, runs retail's "the device switches on" task: it
 * exits the unavailable screen -- Heap_Destroy(HEAP_ID_POKETCH_APP) -- and
 * builds a PoketchSystem in its place. With the device already on there is no
 * unavailable screen and there IS a live PoketchSystem holding that heap, so
 * the command destroyed the heap under it and then created a second system
 * over the first. That is the crash a player met when the president finally
 * handed the watch over. The guard is in patches/src/scrcmd.c.patch; this file
 * is the other half, and the half that means the scene plays out.
 *
 * WHY THE SEAT STILL TOUCHES IT AT ALL. There is no local save file (see
 * platrevamp_save.c), so the Poketch block is minted fresh at every join and a
 * device switched on last night is off this morning. The server does hold the
 * story flag the scene sets, so the flag is what the device is read back from
 * -- the same condition retail's own scripts test with GoToIfSet.
 *
 * The six platrevamp apps that used to be re-pointed onto the stock roster are
 * gone with the app-template framework and the poketch_system.c patch that
 * installed them; modern UI is the window's own layer.
 */

#include <stdio.h>

#include "generated/vars_flags.h"

#include "field/field_system.h"
#include "field_system.h"
#include "poketch.h"
#include "savedata.h"

#include "../../../include/client.h"

/* Whether the server's seat says this character has been handed the Poketch.
 * Read off the seat rather than off VarsFlags: the seat lands in the join
 * burst but is written into the block on the first frame that has a field,
 * which is after the field has already asked whether the device is on. */
static int received_poketch(const platrevamp_script_state *st)
{
    unsigned id = FLAG_RECEIVED_POKETCH;

    if (st == NULL || !st->seated)
        return 0;
    if (id >= (unsigned)MMO_SCRIPT_FLAG_MAX)
        return 0;
    return (st->flag[id >> 3] & (1u << (id & 7))) != 0;
}

void platrevamp_poketch_seat(SaveData *save, const platrevamp_script_state *st)
{
    Poketch *poketch;

    if (save == NULL)
        return;

    poketch = SaveData_GetPoketch(save);
    if (poketch == NULL)
        return;

    if (!received_poketch(st)) {
        printf("platrevamp: no poketch on this character yet\n");
        return;
    }

    Poketch_Enable(poketch);
    printf("platrevamp: poketch seated on, vanilla apps\n");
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
