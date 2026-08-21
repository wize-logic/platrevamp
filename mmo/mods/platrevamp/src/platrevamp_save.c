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
 * A boot with no PLATREVAMP_SERVER is still the port's, and still
 * uses the named (or default) file.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../include/platform.h"

void platrevamp_save_session_prepare(void)
{
    const char *server;
    const char *save;
    static int done;

    if (done)
        return;
    done = 1;

    server = getenv("PLATREVAMP_SERVER");
    if (server == NULL || server[0] == '\0')
        return;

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
