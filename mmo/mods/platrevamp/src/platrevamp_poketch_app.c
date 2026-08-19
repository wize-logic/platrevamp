/* platrevamp_poketch_app.c — one Poketch app: ten rows and a callback.
 *
 * origin: engine | platrevamp_poketch_app_new — the SUB_2 window at (2, 2)
 * 24x20, TEXT_COLOR(1, 8, 4), Bg_FillTilesRange fill from
 * pokemon_history/graphics.c, PoketchGraphics_LoadActivePalette for the
 * player's screen colour, and the New/Exit + StateFunc table every
 * stock app uses. The bezel (SUB_0) and the reveal curtain (SUB_1)
 * stay the system's.
 */

#include "platrevamp_poketch_app.h"

#include <nitro.h>
#include <stdio.h>
#include <string.h>

#include "applications/poketch/poketch_button.h"
#include "applications/poketch/poketch_graphics.h"

#include "bg_window.h"
#include "constants/heap.h"
#include "font.h"
#include "heap.h"
#include "poketch_memory.h"
#include "sys_task.h"
#include "sys_task_manager.h"
#include "text.h"
#include "touch_screen.h"

#include "../../../include/charcode.h"

#if (POKETCH_SCREEN_MAX_X - POKETCH_SCREEN_MIN_X + 1) != (PLATREVAMP_POKETCH_WIN_W * 8)
#error poketch window width is not the engine screen
#endif
#if (POKETCH_SCREEN_MAX_Y - POKETCH_SCREEN_MIN_Y + 1) != (PLATREVAMP_POKETCH_WIN_H * 8)
#error poketch window height is not the engine screen
#endif
#if POKETCH_SCREEN_TILE_OFFSET_X != PLATREVAMP_POKETCH_WIN_X \
    || POKETCH_SCREEN_TILE_OFFSET_Y != PLATREVAMP_POKETCH_WIN_Y
#error poketch window origin is not the engine's tile offset
#endif
#if PLATREVAMP_POKETCH_LAYER != BG_LAYER_SUB_2
#error poketch apps own SUB_2 only
#endif
/* HEAP_SIZE_POKETCH_APP is an enum, not a #define. */
typedef char platrevamp_poketch_heap_size_ok[(HEAP_SIZE_POKETCH_APP == 0xC000) ? 1 : -1];

enum {
    STATE_LOAD = 0,
    STATE_UPDATE,
    STATE_SHUTDOWN,
};

typedef struct PoketchListApp {
    u8 state;
    u8 shouldExit;
    u8 gfxReady;
    u8 dirty;
    u8 buttonId;
    u32 appID;
    u32 mem;
    platrevamp_poketch_fill_fn fill;
    platrevamp_poketch_input_fn input;
    void *ctx;
    platrevamp_poketch_rows rows;
    Window window;
    String *string;
    BgConfig *bgConfig;
    PoketchSystem *poketchSys;
    PoketchButtonManager *buttonManager;
    enum ButtonManagerState buttonState;
} PoketchListApp;

typedef BOOL (*StateFunc)(PoketchListApp *);

static void fill_list(platrevamp_poketch_rows *rows, void *ctx);
static BOOL Init(PoketchListApp *app, PoketchSystem *poketchSys, BgConfig *bgConfig, u32 appID,
                 platrevamp_poketch_fill_fn fill, void *ctx, platrevamp_poketch_input_fn input);
static void Free(PoketchListApp *app);
static void Task_Main(SysTask *task, void *appData);
static void ChangeState(PoketchListApp *app, int newState);
static BOOL State_LoadApp(PoketchListApp *app);
static BOOL State_UpdateApp(PoketchListApp *app);
static BOOL State_UnloadApp(PoketchListApp *app);
static void ButtonCallback(u32 buttonID, u32 buttonState, u32 touchState, void *appData);
static void set_line(platrevamp_poketch_rows *rows, int i, const char *s);
static void refill(PoketchListApp *app);
static BOOL gfx_open(PoketchListApp *app);
static void gfx_close(PoketchListApp *app);
static void paint(PoketchListApp *app);

/* Two halves of the engine screen rect. Top scrolls older, bottom
 * newer, for an app that installs an input callback. The bezel
 * buttons (x 224-255) stay the system's: they cycle apps. */
static const TouchScreenRect sScreenHitBox[] = {
    { .rect = {
          .top = POKETCH_SCREEN_MIN_Y,
          .bottom = 95,
          .left = POKETCH_SCREEN_MIN_X,
          .right = POKETCH_SCREEN_MAX_X,
      } },
    { .rect = {
          .top = 96,
          .bottom = POKETCH_SCREEN_MAX_Y,
          .left = POKETCH_SCREEN_MIN_X,
          .right = POKETCH_SCREEN_MAX_X,
      } },
};

static void set_line(platrevamp_poketch_rows *rows, int i, const char *s)
{
    size_t n;

    if (rows == NULL || i < 0 || i >= PLATREVAMP_POKETCH_ROWS) {
        return;
    }
    if (s == NULL) {
        s = "";
    }
    n = strlen(s);
    if (n > PLATREVAMP_POKETCH_COLS) {
        n = PLATREVAMP_POKETCH_COLS;
    }
    memcpy(rows->line[i], s, n);
    rows->line[i][n] = '\0';
}

static void fill_list(platrevamp_poketch_rows *rows, void *ctx)
{
    char footer[PLATREVAMP_POKETCH_COLS + 1];
    u32 taps = ctx != NULL ? *(const u32 *)ctx : 0;
    int i;

    memset(rows, 0, sizeof(*rows));
    set_line(rows, 0, "TEMPLATE");
    set_line(rows, 1, "layer SUB_2");
    set_line(rows, 2, "rect 2,2 24x20");
    set_line(rows, 3, "text 1,8,4");
    set_line(rows, 4, "color player");
    set_line(rows, 5, "heap 0xC000");
    set_line(rows, 6, "mem one app");
    set_line(rows, 7, "");
    set_line(rows, 8, "");
    i = 0;
    footer[i++] = 't';
    footer[i++] = 'a';
    footer[i++] = 'p';
    footer[i++] = 's';
    footer[i++] = ' ';
    if (taps == 0) {
        footer[i++] = '0';
    } else {
        char digits[10];
        int d = 0;
        u32 n = taps;

        while (n > 0 && d < 10) {
            digits[d++] = (char)('0' + (n % 10));
            n /= 10;
        }
        while (d > 0 && i < PLATREVAMP_POKETCH_COLS) {
            footer[i++] = digits[--d];
        }
    }
    footer[i] = '\0';
    set_line(rows, 9, footer);
}

static void refill(PoketchListApp *app)
{
    memset(&app->rows, 0, sizeof(app->rows));
    if (app->fill != NULL) {
        app->fill(&app->rows, app->ctx);
    }
}

static BOOL gfx_open(PoketchListApp *app)
{
    static const BgTemplate bgTemplate = {
        .x = 0,
        .y = 0,
        .bufferSize = 0x800,
        .baseTile = 0,
        .screenSize = BG_SCREEN_SIZE_256x256,
        .colorMode = GX_BG_COLORMODE_16,
        .screenBase = GX_BG_SCRBASE_0x7000,
        .charBase = GX_BG_CHARBASE_0x00000,
        .bgExtPltt = GX_BG_EXTPLTT_01,
        .priority = 2,
        .areaOver = 0,
        .mosaic = FALSE,
    };
    GXSDispCnt dispCnt;

    if (app->bgConfig == NULL) {
        app->bgConfig = PoketchGraphics_GetBgConfig();
    }
    if (app->bgConfig == NULL) {
        return FALSE;
    }

    Bg_InitFromTemplate(app->bgConfig, PLATREVAMP_POKETCH_LAYER, &bgTemplate, BG_TYPE_STATIC);
    Bg_FillTilesRange(app->bgConfig, PLATREVAMP_POKETCH_LAYER, PLATREVAMP_POKETCH_TEXT_BG, 1, 0);
    Bg_FillTilemapRect(app->bgConfig, PLATREVAMP_POKETCH_LAYER, 0, 0, 0, POKETCH_WIDTH_TILES, POKETCH_HEIGHT_TILES, 0);
    PoketchGraphics_LoadActivePalette(0, 0);

    Window_Add(app->bgConfig, &app->window, PLATREVAMP_POKETCH_LAYER,
               PLATREVAMP_POKETCH_WIN_X, PLATREVAMP_POKETCH_WIN_Y,
               PLATREVAMP_POKETCH_WIN_W, PLATREVAMP_POKETCH_WIN_H,
               0, 1);
    Window_PutToTilemap(&app->window);

    app->string = String_Init(PLATREVAMP_POKETCH_COLS + 1, HEAP_ID_POKETCH_APP);
    if (app->string == NULL) {
        Window_Remove(&app->window);
        Bg_FreeTilemapBuffer(app->bgConfig, PLATREVAMP_POKETCH_LAYER);
        return FALSE;
    }

    dispCnt = GXS_GetDispCnt();
    GXS_SetVisiblePlane(dispCnt.visiblePlane | GX_PLANEMASK_BG2);

    app->gfxReady = 1;
    return TRUE;
}

static void gfx_close(PoketchListApp *app)
{
    if (!app->gfxReady) {
        return;
    }
    if (app->string != NULL) {
        String_Free(app->string);
        app->string = NULL;
    }
    Window_Remove(&app->window);
    if (app->bgConfig != NULL) {
        Bg_FreeTilemapBuffer(app->bgConfig, PLATREVAMP_POKETCH_LAYER);
    }
    app->gfxReady = 0;
}

static void paint(PoketchListApp *app)
{
    mmo_charcode buf[PLATREVAMP_POKETCH_COLS + 1];
    int row;

    if (!app->gfxReady || app->string == NULL) {
        return;
    }

    Window_FillTilemap(&app->window, PLATREVAMP_POKETCH_TEXT_BG);
    for (row = 0; row < PLATREVAMP_POKETCH_ROWS; row++) {
        mmo_utf8_to_charcode(app->rows.line[row], buf, PLATREVAMP_POKETCH_COLS + 1);
        String_CopyChars(app->string, (const charcode_t *)buf);
        Text_AddPrinterWithParamsAndColor(&app->window, FONT_SYSTEM, app->string,
                                          0, (u32)(row * PLATREVAMP_POKETCH_LINE_PX),
                                          TEXT_SPEED_NO_TRANSFER,
                                          TEXT_COLOR(PLATREVAMP_POKETCH_TEXT_FG,
                                                     PLATREVAMP_POKETCH_TEXT_SHADOW,
                                                     PLATREVAMP_POKETCH_TEXT_BG),
                                          NULL);
    }
    Window_LoadTiles(&app->window);
    Bg_CopyTilemapBufferToVRAM(app->bgConfig, PLATREVAMP_POKETCH_LAYER);
}

static void ButtonCallback(u32 buttonID, u32 buttonState, u32 touchState, void *appData)
{
    PoketchListApp *app = appData;

    (void)touchState;
    app->buttonId = (u8)buttonID;
    app->buttonState = buttonState;
}

static BOOL Init(PoketchListApp *app, PoketchSystem *poketchSys, BgConfig *bgConfig, u32 appID,
                 platrevamp_poketch_fill_fn fill, void *ctx, platrevamp_poketch_input_fn input)
{
    memset(app, 0, sizeof(*app));
    app->appID = appID;
    app->poketchSys = poketchSys;
    app->bgConfig = bgConfig;
    app->fill = fill != NULL ? fill : fill_list;
    app->input = input;
    app->ctx = ctx != NULL ? ctx : &app->mem;
    app->state = STATE_LOAD;
    app->buttonState = BUTTON_MANAGER_STATE_NULL;

    if (PoketchMemory_Read32(appID, &app->mem, sizeof(app->mem)) == FALSE) {
        app->mem = 0;
    }

    app->buttonManager = PoketchButtonManager_New(sScreenHitBox, 2, ButtonCallback, app, HEAP_ID_POKETCH_APP);
    if (app->buttonManager == NULL) {
        return FALSE;
    }

    refill(app);
    return TRUE;
}

static void Free(PoketchListApp *app)
{
    PoketchMemory_Write32(app->appID, &app->mem, sizeof(app->mem));
    gfx_close(app);
    if (app->buttonManager != NULL) {
        PoketchButtonManager_Free(app->buttonManager);
        app->buttonManager = NULL;
    }
    Heap_Free(app);
}

static void ChangeState(PoketchListApp *app, int newState)
{
    if (app->shouldExit == FALSE) {
        app->state = (u8)newState;
    } else {
        app->state = STATE_SHUTDOWN;
    }
}

static BOOL State_LoadApp(PoketchListApp *app)
{
    if (!gfx_open(app)) {
        PoketchSystem_NotifyAppLoaded(app->poketchSys);
        ChangeState(app, STATE_SHUTDOWN);
        return FALSE;
    }
    paint(app);
    PoketchSystem_NotifyAppLoaded(app->poketchSys);
    ChangeState(app, STATE_UPDATE);
    return FALSE;
}

static BOOL State_UpdateApp(PoketchListApp *app)
{
    platrevamp_poketch_rows prev;

    if (app->shouldExit) {
        ChangeState(app, STATE_SHUTDOWN);
        return FALSE;
    }

    if (app->buttonState == BUTTON_MANAGER_STATE_TAP
        || app->buttonState == BUTTON_MANAGER_STATE_REPEAT) {
        if (app->input != NULL) {
            app->input(app->buttonId, app->buttonState, app->ctx);
        } else if (app->buttonState == BUTTON_MANAGER_STATE_TAP) {
            app->mem++;
        }
        app->buttonState = BUTTON_MANAGER_STATE_NULL;
    }

    prev = app->rows;
    refill(app);
    if (memcmp(&prev, &app->rows, sizeof prev) != 0) {
        app->dirty = 1;
    }

    if (app->dirty) {
        paint(app);
        app->dirty = 0;
    }
    return FALSE;
}

static BOOL State_UnloadApp(PoketchListApp *app)
{
    gfx_close(app);
    return TRUE;
}

static void Task_Main(SysTask *task, void *appData)
{
    static const StateFunc stateFuncs[] = {
        State_LoadApp,
        State_UpdateApp,
        State_UnloadApp,
    };
    PoketchListApp *app = appData;

    if (app->state >= (sizeof(stateFuncs) / sizeof(stateFuncs[0]))) {
        return;
    }

    if (app->buttonManager != NULL) {
        PoketechSystem_UpdateButtonManager(app->poketchSys, app->buttonManager);
    }

    if (stateFuncs[app->state](app)) {
        PoketchSystem *sys = app->poketchSys;

        Free(app);
        SysTask_Done(task);
        PoketchSystem_NotifyAppUnloaded(sys);
    }
}

BOOL platrevamp_poketch_app_start(void **app, PoketchSystem *poketchSys, BgConfig *bgConfig, u32 appID,
                               platrevamp_poketch_fill_fn fill, void *ctx,
                               platrevamp_poketch_input_fn input)
{
    PoketchListApp *list;

    if (app == NULL) {
        return FALSE;
    }

    list = Heap_Alloc(HEAP_ID_POKETCH_APP, sizeof(PoketchListApp));
    if (list == NULL) {
        return FALSE;
    }

    if (Init(list, poketchSys, bgConfig, appID, fill, ctx, input)
        && SysTask_Start(Task_Main, list, 1) != NULL) {
        *app = list;
        return TRUE;
    }

    if (list->buttonManager != NULL) {
        PoketchButtonManager_Free(list->buttonManager);
    }
    Heap_Free(list);
    return FALSE;
}

BOOL platrevamp_poketch_app_new(void **app, PoketchSystem *poketchSys, BgConfig *bgConfig, u32 appID)
{
    BOOL ok = platrevamp_poketch_app_start(app, poketchSys, bgConfig, appID, fill_list, NULL, NULL);

    printf("platrevamp: poketch app %s (%u)\n", ok ? "started" : "failed", appID);
    return ok;
}

void platrevamp_poketch_app_exit(void *app)
{
    if (app != NULL) {
        ((PoketchListApp *)app)->shouldExit = TRUE;
    }
}
