/*
 * brightness_controller.c -- lightening and darkening some of a screen's layers
 * over time.
 *
 * Replaces the decompilation's src/brightness_controller.c
 * (engine/own/replaced.txt). Written from include/brightness_controller.h and
 * its callers, and checked against the original's results.
 */
#include "brightness_controller.h"

#include <nitro.h>
#include <stdlib.h>
#include <string.h>

#include "game_scene.h"

/* A transition counts ticks, of which there are two for one in the field at 60
 * frames a second (engine/pc/src/pc_tick.c). */
extern int pc_tick_counts(void);

static struct Transition {
    BOOL running;
    int step, steps;
    int from, to;
    int layers;
} sTransitions[OWN_SCREENS];

static void ShowBrightness(enum own_screen_id id, int brightness, int layers)
{
    if (id == OWN_SCREEN_MAIN) {
        G2_SetBlendBrightness(layers, brightness);
    } else {
        G2S_SetBlendBrightness(layers, brightness);
    }
}

/* A transition of no steps is over before it starts, and shows nothing. */
void BrightnessController_StartTransition(u8 stepCount, s16 targetBrightness, s16 startBrightness, int planeMask, u32 screenSelect)
{
    for (int id = 0; id < OWN_SCREENS; id++) {
        if (!(screenSelect >> id & 1)) {
            continue;
        }
        sTransitions[id] = (struct Transition) {
            .running = stepCount != 0, .steps = stepCount, .from = startBrightness, .to = targetBrightness,
            .layers = planeMask
        };
        if (stepCount != 0) {
            ShowBrightness(id, startBrightness, planeMask);
        }
    }
}

void BrightnessController_SetScreenBrightness(s16 brightness, int planeMask, u32 screenSelect)
{
    for (int id = 0; id < OWN_SCREENS; id++) {
        if (screenSelect >> id & 1) {
            sTransitions[id].running = FALSE;
            ShowBrightness(id, brightness, planeMask);
        }
    }
}

void BrightnessController_ResetAllControllers(void)
{
    memset(sTransitions, 0, sizeof(sTransitions));
}

void BrightnessController_ResetScreenController(u32 screenSelect)
{
    for (int id = 0; id < OWN_SCREENS; id++) {
        if (screenSelect >> id & 1) {
            memset(&sTransitions[id], 0, sizeof(sTransitions[id]));
        }
    }
}

void BrightnessController_Update(void)
{
    if (!pc_tick_counts()) {
        return;
    }
    for (int id = 0; id < OWN_SCREENS; id++) {
        struct Transition *t = &sTransitions[id];

        if (!t->running) {
            continue;
        }
        t->step++;
        ShowBrightness(id, t->from + (t->to - t->from) * t->step / t->steps, t->layers);
        t->running = t->step < t->steps && t->from != t->to;
    }
}

BOOL BrightnessController_IsTransitionComplete(u32 screenSelect)
{
    for (int id = 0; id < OWN_SCREENS; id++) {
        if ((screenSelect >> id & 1) && sTransitions[id].running) {
            return FALSE;
        }
    }
    return TRUE;
}
