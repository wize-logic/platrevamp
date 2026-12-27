/* platrevamp_playtime.c — the play-time clock, which the port never winds.
 *
 * The engine counts play time off hardware timer 3: `Timer_Start` arms it,
 * `PlayTime_Start` (the CONTINUE and NEW GAME applications, game_start.c)
 * takes a timestamp, and `PlayTime_IncrementTimer` on every frame of main.c
 * adds the seconds since. The port fires no timer interrupt and the timer
 * registers read a constant, so the difference is 0 for the life of the
 * process: every session, online or offline, reports 0 seconds played
 * (measured 2026-09-09, paced and unpaced, 900 and 7200 frames).
 *
 * That is one number on the trainer card online, and it is the whole of the
 * way back online offline: the front door offers a save to the server only
 * when its play time is past the copy the server handed over
 * (mmo_launch_import_offer), because "played since" is the one thing a
 * launcher with no save parser can read about a file. A clock that never
 * moves is a box that never appears -- which is exactly what the owner
 * reported, twice, with a save they had played and saved.
 *
 * So the mod winds it, from the host's own clock (mmo_plat_seconds; the C
 * library's time() is the DS stack's in this binary and answers 0), from the
 * first frame a field system exists -- which is after the point both
 * applications call PlayTime_Start, and before anything a player would count
 * as playing. Wall seconds, not frames, for the same reason the cartridge
 * counts wall seconds: a paused emulator, a headless run at 600 frames a
 * second and a played one all agree on what a minute is. If the port ever
 * fires its timers this should go, or the minutes come twice.
 */

#include "field/field_system.h"

#include "play_time.h"
#include "save_player.h"
#include "savedata.h"

#include "../../../include/endpoint.h"
#include "../../../include/platform.h"

/* The port's one supported accessor for the live field system; NULL when no
 * map is loaded. */
extern FieldSystem *pc_lab_field_system(void);

static int s_armed;
static int s_stopped;
static long s_last;

void platrevamp_playtime_tick(void)
{
    SaveData *save = SaveData_Ptr();
    long now;

    if (save == NULL || s_stopped)
        return;
    if (!s_armed) {
        const char *v;

        if (pc_lab_field_system() == NULL)
            return;
        /* PLATREVAMP_PLAYTIME=0 stops the clock: the trainer card shows it, so
         * a run compared frame by frame (tools/ref_frames.py) came out
         * differently on a slow machine. */
        v = platrevamp_dev_env("PLATREVAMP_PLAYTIME");
        s_stopped = v != NULL && v[0] == '0';
        s_armed = 1;
        s_last = mmo_plat_seconds();
        return;
    }
    now = mmo_plat_seconds();
    if (now > s_last) {
        PlayTime *pt = SaveData_GetPlayTime(save);

        if (pt != NULL)
            PlayTime_Increment(pt, (u32)(now - s_last));
        s_last = now;
    }
}
