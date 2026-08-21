#ifndef PLATREVAMP_LAUNCH_GUI_H
#define PLATREVAMP_LAUNCH_GUI_H

/*
 * The person-facing window: raylib + raygui, laid out as retail logingui.
 * Headless paths (--shot, --script, --play) never call this; they stay
 * on launch_menu.c.
 */

#include "launch_plan.h"

#ifdef __cplusplus
extern "C" {
#endif

struct launch_gui_host {
    mmo_launch_settings *set;
    char                *status;
    int                 *status_bad;
    char                *conn;
    unsigned             conn_colour;
    /* Return 0 if the session ran, -1 if it would not start. */
    int                (*play)(void *ctx);
    void                 *ctx;
    /* A player's own cartridge, in the window rather than in a terminal.
     * `import_value` is what the row shows and `import_state` one of
     * MMO_LAUNCH_IMPORT_*; both are refreshed by `import_poll` so a cartridge
     * dropped in while this window is open is noticed without a restart.
     * `import` fills the package and is offered only in the READY state.
     * All three may be NULL in a host that does not do imports. */
    const char          *import_value;
    const int           *import_state;
    void               (*import_poll)(void *ctx);
    int                (*import)(void *ctx);
};

/* Drop the login window once the game window is mapped, so the compositor
 * has one focused surface. No-op if this process never opened a window. */
void launch_gui_hide_for_session(void);

int launch_gui_run(struct launch_gui_host *host);

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_LAUNCH_GUI_H */
