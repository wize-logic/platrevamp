/*
 * hardware_window.c -- the screens' two clip windows.
 *
 * Replaces the decompilation's src/hardware_window.c (engine/own/replaced.txt).
 * Written from include/hardware_window.h, and checked against the original's
 * register writes. Its Request... functions are not here: only the original's
 * fades called them.
 */
#include "hardware_window.h"

#include <nitro.h>

#include "ds_screen.h"
#include "game_scene.h"

static struct own_screen *SceneScreen(enum DSScreen screen)
{
    return &game_scene()->screens[screen == DS_SCREEN_MAIN ? OWN_SCREEN_MAIN : OWN_SCREEN_SUB];
}

static u32 Registers(enum DSScreen screen)
{
    return screen == DS_SCREEN_MAIN ? 0x04000000 : 0x04001000;
}

static struct own_view View(int layers, BOOL applyColorEffect)
{
    return (struct own_view) { .shows = layers & OWN_SHOW_ALL, .blends = applyColorEffect != FALSE };
}

static u8 Mask(int layers, BOOL applyColorEffect)
{
    return (layers & OWN_SHOW_ALL) | (applyColorEffect ? 0x20 : 0);
}

void SetVisibleHardwareWindows(GXWndMask window, enum DSScreen screen)
{
    vu32 *control = (vu32 *)Registers(screen);

    for (int i = 0; i < OWN_CLIPS; i++) {
        SceneScreen(screen)->clips[i].on = window >> i & 1;
    }
    *control = (*control & ~0xE000) | (window & 7) << 13;
}

void SetHardwareWindowMaskInsidePlane(int wnd, BOOL applyColorEffect, enum HardwareWindow windowID, enum DSScreen screen)
{
    SceneScreen(screen)->clips[windowID].inside = View(wnd, applyColorEffect);
    *(vu8 *)(Registers(screen) + 0x048 + windowID) = Mask(wnd, applyColorEffect);
}

void SetHardwareWindowMaskOutsidePlane(int wnd, BOOL applyColorEffect, enum DSScreen screen)
{
    SceneScreen(screen)->outside = View(wnd, applyColorEffect);
    *(vu8 *)(Registers(screen) + 0x04A) = Mask(wnd, applyColorEffect);
}

void SetHardwareWindowDimensions(int left, int top, int right, int bottom, enum HardwareWindow windowID, enum DSScreen screen)
{
    u16 x = (left & 255) << 8 | (right & 255), y = (top & 255) << 8 | (bottom & 255);

    ds_clip_edges(x, y, &SceneScreen(screen)->clips[windowID]);
    *(vu16 *)(Registers(screen) + 0x040 + windowID * 2) = x;
    *(vu16 *)(Registers(screen) + 0x044 + windowID * 2) = y;
}
