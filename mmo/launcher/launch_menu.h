/*
 * launch_menu.h — what a key does to the front door.
 *
 * The SDL loop lives in launcher.c and cannot be driven from outside its
 * process. Everything a key does to the settings is here, SDL-free, so the
 * same function the window calls is the one a script and the suite call.
 * Play and Quit are returned, not performed: starting the game is a fork
 * the menu does not own.
 */

#ifndef PLATREVAMP_LAUNCH_MENU_H
#define PLATREVAMP_LAUNCH_MENU_H

#include "launch_plan.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    MMO_LAUNCH_ROW_TEXT = 0,
    MMO_LAUNCH_ROW_SECRET,
    MMO_LAUNCH_ROW_CHOICE,
    MMO_LAUNCH_ROW_ACTION
};

enum {
    MMO_LAUNCH_R_SESSION = 0,
    MMO_LAUNCH_R_USER,
    MMO_LAUNCH_R_PASS,
    MMO_LAUNCH_R_CHARACTER,
    MMO_LAUNCH_R_ROM,
    MMO_LAUNCH_R_IMPORT,
    MMO_LAUNCH_R_SAVE,
    MMO_LAUNCH_R_START,
    MMO_LAUNCH_R_PACE,
    MMO_LAUNCH_R_SCALE,
    MMO_LAUNCH_R_VIEWPORT,
    MMO_LAUNCH_R_CAMERA,
    MMO_LAUNCH_R_LAYOUT,
    MMO_LAUNCH_R_RS,
    MMO_LAUNCH_R_HD3D,
    MMO_LAUNCH_R_FILTER,
    MMO_LAUNCH_R_FIT,
    MMO_LAUNCH_R_FULLSCREEN,
    MMO_LAUNCH_R_AUDIO,
    MMO_LAUNCH_R_BIND,
    MMO_LAUNCH_R_BUTTONS,
    MMO_LAUNCH_R_PLAY,
    MMO_LAUNCH_R_QUIT,
    MMO_LAUNCH_R_COUNT
};

enum {
    MMO_LAUNCH_KEY_UP = 0,
    MMO_LAUNCH_KEY_DOWN,
    MMO_LAUNCH_KEY_LEFT,
    MMO_LAUNCH_KEY_RIGHT,
    MMO_LAUNCH_KEY_ENTER,
    MMO_LAUNCH_KEY_ESC,
    MMO_LAUNCH_KEY_BACKSPACE
};

enum {
    MMO_LAUNCH_MENU_NONE = 0,
    MMO_LAUNCH_MENU_PLAY,
    MMO_LAUNCH_MENU_QUIT,
    MMO_LAUNCH_MENU_PICK_ROM,
    MMO_LAUNCH_MENU_IMPORT
};

typedef struct mmo_launch_menu {
    mmo_launch_settings *set;
    /* What the import row says, and which of MMO_LAUNCH_IMPORT_* it is. The
     * menu does not read the cartridge folder itself -- it is handed the
     * answer, so the same rows can be pressed by the suite with no folder and
     * no package on disk. */
    char  import[64];
    int   import_state;
    int   sel;
    int   editing;
    char  edit[MMO_LAUNCH_BIND];
    char  status[192];
    int   status_bad;
} mmo_launch_menu;

void mmo_launch_menu_init(mmo_launch_menu *m, mmo_launch_settings *s);

/* Hand the menu what a scan and a package say, so the import row can show it.
 * `value`/`state` come from mmo_launch_import_state. Safe to call every frame. */
void mmo_launch_menu_set_import(mmo_launch_menu *m, const char *value,
                                int state);
void mmo_launch_menu_say(mmo_launch_menu *m, int bad, const char *fmt, ...);

int mmo_launch_menu_kind(int row);
const char *mmo_launch_menu_label(int row);
const char *mmo_launch_menu_value(const mmo_launch_menu *m, int row,
                                  char *scratch, size_t cap);

/* One key, the same ones the window's usage string names. PLAY and QUIT are
 * returned so the caller can fork or exit; everything else is applied here. */
int mmo_launch_menu_key(mmo_launch_menu *m, int key);

/* UTF-8 typed into an open field. Ignored when the menu is not editing. */
void mmo_launch_menu_text(mmo_launch_menu *m, const char *utf8);

/*
 * One script line: up/down/left/right/enter/esc/backspace, or `text ...`
 * for the rest of the line, or `#` / blank which do nothing. Returns the
 * same codes as mmo_launch_menu_key, or -1 for a line this does not know.
 */
int mmo_launch_menu_line(mmo_launch_menu *m, const char *line);

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_LAUNCH_MENU_H */
