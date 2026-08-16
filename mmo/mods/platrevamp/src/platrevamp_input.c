/*
 * platrevamp_input.c -- who decides what a button means.
 *
 * THE WALL. A DS has twelve buttons and no way to rebind them, so the only
 * remapping the cartridge could offer was at the pad level: the options screen's
 * BUTTON MODE row, whose three settings (normal, START behaves as X, L behaves
 * as A) are applied to every frame's key words in src/system.c's
 * ApplyButtonModeToInput, and whose value lives in the save file. On a console
 * that was the whole of the input settings surface.
 *
 * Here it is the second one. This client's window binds physical keys to pad
 * bits (viewer/view_input.c) and the front door writes that map into
 * launcher.cfg, so a player who wants L to confirm binds their L key to `a` and
 * is done. With the pad-level row still live there are two places a control
 * setting is stored -- one in launcher.cfg, one inside a 512 KB save -- and they
 * compose silently: rebinding `a` in the launcher and then setting L IS A
 * in-game leaves both keys confirming and neither L nor R reaching the game at
 * all, because that mode clears them.
 *
 * SO THE SAVE STOPS DECIDING IT. The host does, through PLATREVAMP_BUTTON_MODE,
 * which the launcher writes from its own `button-mode` setting beside the key
 * map. The engine's three accessors are patched onto this file:
 * Options_ButtonMode reports what the host chose, Options_SetButtonMode no
 * longer writes the save's two bits, and Options_SetSystemButtonMode ignores the
 * SaveData it is handed. The options row therefore still draws, still shows the
 * mode in force, and a change made there does not survive leaving the screen --
 * which is visible, unlike a setting that fights the launcher's.
 *
 * WHY THE MODE IS KEPT AT ALL rather than pinned to normal. The keyboard map
 * subsumes it and the retail client, which has no pad-level remap of any kind,
 * is the evidence that an MMO client does not need one. The gamepad is the
 * exception: viewer/view_input.c maps a controller POSITIONALLY and does not
 * rebind, so on a pad the DS-level modes are the only remap there is.
 *
 * The bit in the save is left alone rather than zeroed. It is two bits of a
 * struct that is memcpy'd into a fixed-size save block, no other code reads it,
 * and a save this client wrote should still mean what it meant if it is ever
 * opened by the base game.
 */

#include <nitro.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants/game_options.h"

/* The launcher's spelling, which is also the config file's. The engine's own
 * names are numbers in an enum nobody types. */
static const struct {
    const char *name;
    int mode;
} MODES[] = {
    { "normal", OPTIONS_BUTTON_MODE_NORMAL },
    { "start-is-x", OPTIONS_BUTTON_MODE_START_IS_X },
    { "l-is-a", OPTIONS_BUTTON_MODE_L_IS_A },
};

#define MODES_N ((int)(sizeof MODES / sizeof MODES[0]))

const char *platrevamp_button_mode_name(int mode)
{
    int i;

    for (i = 0; i < MODES_N; i++) {
        if (MODES[i].mode == mode) {
            return MODES[i].name;
        }
    }

    return "unknown";
}

/*
 * Read once, because it is read on every frame the pad is read on and because a
 * value that changed underneath the game would be a control scheme changing
 * mid-battle. A name this file does not know is refused rather than guessed at:
 * it says so and falls back to normal, which is what the cartridge shipped and
 * the one answer that cannot silently swallow a button.
 */
int platrevamp_button_mode(void)
{
    static int mode = -1;
    const char *v;
    int i;

    if (mode >= 0) {
        return mode;
    }

    mode = OPTIONS_BUTTON_MODE_NORMAL;
    v = getenv("PLATREVAMP_BUTTON_MODE");

    if (v != NULL && v[0] != '\0') {
        for (i = 0; i < MODES_N; i++) {
            if (strcmp(v, MODES[i].name) == 0) {
                mode = MODES[i].mode;
                break;
            }
        }

        if (i == MODES_N) {
            fprintf(stderr,
                    "platrevamp: PLATREVAMP_BUTTON_MODE=%s is not a button mode"
                    " (normal, start-is-x, l-is-a); using normal\n",
                    v);
            fflush(stderr);
        }
    }

    if (getenv("PLATREVAMP_INPUT_REPORT") != NULL) {
        fprintf(stderr, "platrevamp: button mode %s, from the host\n",
                platrevamp_button_mode_name(mode));
        fflush(stderr);
    }

    return mode;
}
