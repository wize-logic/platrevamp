/*
 * screen_fade.c -- fades both screens, together or one after the other.
 *
 * Replaces the decompilation's src/screen_fade.c (engine/own/replaced.txt).
 * Written from include/screen_fade.h and its callers, and checked against what
 * the original puts on the screens. RequestEnable/DisableScreenHBlank are not
 * here: only the original's own fades called them.
 */
#include "screen_fade.h"

#include <nitro.h>

#include "constants/colors.h"
#include "constants/graphics.h"

#include "brightness_controller.h"
#include "fade.h"
#include "game_scene.h"

/* A fade counts ticks (engine/pc/src/pc_tick.c). */
extern int pc_tick_counts(void);

static struct {
    BOOL running;
    int count;
    BOOL together;
    struct Fade fades[DS_SCREEN_MAX]; /* in the order they run */
    BOOL over[DS_SCREEN_MAX];
    u16 closedTo;
} sManager;

static enum own_screen_id SceneId(enum DSScreen screen)
{
    return screen == DS_SCREEN_MAIN ? OWN_SCREEN_MAIN : OWN_SCREEN_SUB;
}

/* ---- running them ----------------------------------------------------- */

/* A colour of COLOR_SAVED opens from whatever the screens were last closed to. */
void StartScreenFade(enum FadeMode mode, enum FadeType typeMain, enum FadeType typeSub, u16 color, int steps, int framesPerStep, enum HeapID heapID)
{
    BOOL subFirst = mode == FADE_SUB_THEN_MAIN || mode == FADE_SUB_ONLY;

    GF_ASSERT(steps > 0);
    if (color == COLOR_SAVED) {
        color = sManager.closedTo;
    }
    sManager.running = TRUE;
    sManager.together = mode == FADE_BOTH_SCREENS;
    sManager.count = mode == FADE_MAIN_ONLY || mode == FADE_SUB_ONLY ? 1 : 2;

    for (int i = 0; i < sManager.count; i++) {
        enum DSScreen screen = (i == 0) == subFirst ? DS_SCREEN_SUB : DS_SCREEN_MAIN;

        sManager.over[i] = FALSE;
        sManager.fades[i] = (struct Fade) {
            .type = screen == DS_SCREEN_MAIN ? typeMain : typeSub, .screen = screen, .color = color, .steps = steps,
            .framesPerStep = framesPerStep > 0 ? framesPerStep : 1
        };
        Fade_Begin(&sManager.fades[i]);
    }
}

void ExecScreenFade(void)
{
    BOOL allOver = TRUE;

    if (!sManager.running || !pc_tick_counts()) {
        return;
    }
    for (int i = 0; i < sManager.count; i++) {
        if (!sManager.over[i]) {
            sManager.over[i] = Fade_Run(&sManager.fades[i]);
            allOver = allOver && sManager.over[i] && (sManager.together || i == sManager.count - 1);
            if (!sManager.together) {
                break;
            }
        }
    }
    if (allOver) {
        sManager.running = FALSE;
        for (int i = 0; i < sManager.count; i++) {
            Fade_End(&sManager.fades[i]);
            /* Where both fade, the main screen's is the one that counts. */
            if ((sManager.count == 1 || sManager.fades[i].screen == DS_SCREEN_MAIN) && Fade_Closes(sManager.fades[i].type)) {
                sManager.closedTo = sManager.fades[i].color;
            }
        }
    }
}

BOOL IsScreenFadeDone(void)
{
    return !sManager.running;
}

/* Stops where it is. */
void FinishScreenFade(void)
{
    if (sManager.running) {
        sManager.running = FALSE;
        for (int i = 0; i < sManager.count; i++) {
            Fade_Stop(&sManager.fades[i]);
        }
    }
}

/* ---- the screens' colour ------------------------------------------------ */

void ResetVisibleHardwareWindows(enum DSScreen screen)
{
    SetVisibleHardwareWindows(GX_WNDMASK_NONE, screen);
}

void SetScreenMasterBrightness(enum DSScreen screen, int brightness)
{
    if (screen == DS_SCREEN_MAIN) {
        GX_SetMasterBrightness(brightness);
    } else {
        GXS_SetMasterBrightness(brightness);
    }
}

void ResetScreenMasterBrightness(enum DSScreen screen)
{
    SetScreenMasterBrightness(screen, BRIGHTNESS_NORMAL);
}

/* All of it one colour: white, or else black. */
void SetScreenColorBrightness(enum DSScreen screen, u16 color)
{
    SetScreenMasterBrightness(screen, color == COLOR_WHITE ? BRIGHTNESS_WHITE : BRIGHTNESS_BLACK);
}

void SetColorBrightness(u16 color)
{
    sManager.closedTo = color;
    SetScreenColorBrightness(DS_SCREEN_MAIN, color);
    SetScreenColorBrightness(DS_SCREEN_SUB, color);
}

void SetScreenBackdrop(enum DSScreen screen, u16 color)
{
    if (screen == DS_SCREEN_MAIN) {
        GX_LoadBGPltt(&color, 0, sizeof(color));
    } else {
        GXS_LoadBGPltt(&color, 0, sizeof(color));
    }
}

void SetScreenBackgroundColor(u16 color)
{
    SetScreenBackdrop(DS_SCREEN_MAIN, color);
    SetScreenBackdrop(DS_SCREEN_SUB, color);
}

void SetupScreenFadeRegisters(enum DSScreen screen, u16 color)
{
    Fade_Cover(screen, color);
}
