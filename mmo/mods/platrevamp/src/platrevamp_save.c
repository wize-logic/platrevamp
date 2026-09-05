/* platrevamp_save.c — a session does not use a player .sav.
 *
 * The engine's backup chip is a whole-image file ($PC_SAVE, default
 * <rom>.sav). A session's party, bag, money, flags and tile are the
 * server's; loading that file at boot would seat a local player, and
 * writing it would leave one behind. The launcher already forces
 * PC_SAVE=none when a server is set. This file does the same inside
 * the process, before the card is first asked, so a fused binary
 * started by hand cannot keep or load a player save either.
 *
 * The RAM save image still exists: every SaveData_Get* reads it.
 * A session mints a new one and seats the server's blocks into it.
 * A boot with no PLATREVAMP_SESSION is still the port's, and still
 * uses the named (or default) file.
 *
 * THE ONE EXCEPTION IS THE EXPORT, and it is an exception to the writing
 * half only. $PLATREVAMP_EXPORT is a handoff file the front door made and
 * cleared for this session alone (launch_plan.c, mmo_launch_export_open);
 * the card is pointed at it so that Menu > Continue Offline can run the
 * engine's own save out to a real file on its way out. Nothing loads it:
 * the launcher guarantees the name is empty before the game starts and
 * refuses to name one it could not clear, so the chip still comes up
 * erased and the session is still nobody's saved game.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../include/platform.h"

void platrevamp_save_session_prepare(void)
{
    const char *session;
    const char *save;
    static int done;

    if (done)
        return;
    done = 1;

    session = getenv("PLATREVAMP_SESSION");
    if (session == NULL || session[0] == '\0' || session[0] == '0')
        return;

    /* Stated here rather than in the plan, so a plan still names no player
     * save and there is one place that decides what a session's card is. */
    {
        const char *exp = getenv("PLATREVAMP_EXPORT");

        if (exp != NULL && exp[0] != '\0') {
            if (mmo_plat_setenv("PC_SAVE", exp, 1) == 0) {
                printf("platrevamp: session is server-sided; an offline copy"
                       " would go to %s\n", exp);
                return;
            }
            fprintf(stderr, "platrevamp: cannot point PC_SAVE at %s\n", exp);
        }
    }

    save = getenv("PC_SAVE");
    if (save != NULL && strcmp(save, "none") == 0) {
        printf("platrevamp: session is server-sided; no player save file\n");
        return;
    }

    if (save != NULL && save[0] != '\0')
        printf("platrevamp: session is server-sided; dropped player save %s\n", save);
    else
        printf("platrevamp: session is server-sided; no player save file\n");

    if (mmo_plat_setenv("PC_SAVE", "none", 1) != 0)
        fprintf(stderr, "platrevamp: cannot drop PC_SAVE for a session\n");
}
