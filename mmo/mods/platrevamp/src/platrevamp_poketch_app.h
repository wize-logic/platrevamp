#ifndef PLATREVAMP_POKETCH_APP_H
#define PLATREVAMP_POKETCH_APP_H

/* The skeleton every custom Poketch app copies. A caller supplies ten
 * rows and a fill callback; this owns the New/Exit pair, the LOAD /
 * UPDATE / SHUTDOWN task, the button manager and the SUB_2 text window.
 *
 * The look is four measurements, not a taste:
 *   (a) never draw the device — SUB_0 is the bezel, SUB_1 the curtain;
 *   (b) the window is tile (2, 2) 24x20 on SUB_2, the same rectangle
 *       POKETCH_SCREEN_MIN/MAX hit-tests;
 *   (c) TEXT_COLOR(1, 8, 4);
 *   (d) the palette is the player's, via PoketchGraphics_LoadActivePalette.
 *
 * Allocate only from HEAP_ID_POKETCH_APP. PoketchMemory holds one app's
 * state at a time. Do not keep a pointer across an app change. */

#include "applications/poketch/poketch_system.h"

#include "bg_window.h"

#define PLATREVAMP_POKETCH_ROWS      10
#define PLATREVAMP_POKETCH_BODY_ROWS 8
#define PLATREVAMP_POKETCH_COLS      24
#define PLATREVAMP_POKETCH_LINE_PX   16

#define PLATREVAMP_POKETCH_LAYER BG_LAYER_SUB_2
#define PLATREVAMP_POKETCH_WIN_X 2
#define PLATREVAMP_POKETCH_WIN_Y 2
#define PLATREVAMP_POKETCH_WIN_W 24
#define PLATREVAMP_POKETCH_WIN_H 20

#define PLATREVAMP_POKETCH_TEXT_FG     1
#define PLATREVAMP_POKETCH_TEXT_SHADOW 8
#define PLATREVAMP_POKETCH_TEXT_BG     4

typedef struct platrevamp_poketch_rows {
    char line[PLATREVAMP_POKETCH_ROWS][PLATREVAMP_POKETCH_COLS + 1];
} platrevamp_poketch_rows;

typedef void (*platrevamp_poketch_fill_fn)(platrevamp_poketch_rows *rows, void *ctx);
typedef void (*platrevamp_poketch_input_fn)(u32 buttonID, u32 buttonState, void *ctx);

/* Generic constructor: fill is called again every update. ctx must
 * outlive the app (the app's own `mem` is fine; a pointer into another
 * app is not). NULL fill installs the reference list. NULL input keeps
 * the tap counter. Two screen-half hitboxes: top is button 0, bottom
 * is button 1. */
BOOL platrevamp_poketch_app_start(void **app, PoketchSystem *poketchSys, BgConfig *bgConfig, u32 appID,
                               platrevamp_poketch_fill_fn fill, void *ctx,
                               platrevamp_poketch_input_fn input);

/* PoketchAppInitFunction / PoketchAppShutdownFunction for the reference
 * list. platrevamp_poketch_take re-points a stock id at this pair. */
BOOL platrevamp_poketch_app_new(void **app, PoketchSystem *poketchSys, BgConfig *bgConfig, u32 appID);
void platrevamp_poketch_app_exit(void *app);

/* Walking chat log on DIGITALWATCH. Same Exit. */
BOOL platrevamp_chat_poketch_new(void **app, PoketchSystem *poketchSys, BgConfig *bgConfig, u32 appID);

/* Friends list on CALCULATOR. Same Exit. */
BOOL platrevamp_friends_poketch_new(void **app, PoketchSystem *poketchSys, BgConfig *bgConfig, u32 appID);

/* Guild glance on MEMOPAD: MOTD and who is on. Same Exit. */
BOOL platrevamp_guild_poketch_new(void **app, PoketchSystem *poketchSys, BgConfig *bgConfig, u32 appID);

/* Who is on this map on PEDOMETER: names from the crowd. Same Exit. */
BOOL platrevamp_map_poketch_new(void **app, PoketchSystem *poketchSys, BgConfig *bgConfig, u32 appID);

/* Connection on FRIENDSHIPCHECKER: status, last disconnect, battle. Same Exit. */
BOOL platrevamp_net_poketch_new(void **app, PoketchSystem *poketchSys, BgConfig *bgConfig, u32 appID);

/* Party glance on PARTYSTATUS: name, level, current HP. Same Exit. */
BOOL platrevamp_party_poketch_new(void **app, PoketchSystem *poketchSys, BgConfig *bgConfig, u32 appID);

#endif /* PLATREVAMP_POKETCH_APP_H */
