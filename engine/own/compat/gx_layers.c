/*
 * gx_layers.c -- the game's GXLayers_* calls, answered by own_scene.
 *
 * Replaces the decompilation's src/gx_layers.c (engine/own/replaced.txt).
 * Written from include/gx_layers.h and its callers, and checked against the
 * original's register writes. Every write to a DS register here goes when the
 * 2D renderer reads the scene itself.
 */
#include "gx_layers.h"

#include <nitro.h>

#include "constants/graphics.h"

#include "game_scene.h"
#include "system.h"

/* The layers the game believes are showing. DisableEngine*Layers clears this
 * and leaves the picture alone until the next call, so it is not always what
 * the scene holds. */
static u32 sRemembered[OWN_SCREENS];

static void SetLayers(enum own_screen_id id, u32 layers)
{
    sRemembered[id] = layers;
    if (id == OWN_SCREEN_MAIN) {
        GX_SetVisiblePlane(layers & OWN_SHOW_ALL);
    } else {
        GXS_SetVisiblePlane(layers & OWN_SHOW_ALL);
    }
}

/*
 * A toggle, not a show or hide, and the game's screens were built on it: the
 * whole mask flips, or nothing does. Enabling does nothing once any of the
 * mask is showing, disabling does nothing while none of it is, so disabling
 * two layers with one showing swaps them. Only 1 counts as enable.
 */
static void ToggleLayers(enum own_screen_id id, u32 layers, u8 enable)
{
    BOOL anyShown = (sRemembered[id] & layers) != 0;

    if (anyShown != (enable == TRUE)) {
        SetLayers(id, sRemembered[id] ^ layers);
    }
}

void GXLayers_EngineASetLayers(int layers)
{
    SetLayers(OWN_SCREEN_MAIN, layers);
}

void GXLayers_EngineBSetLayers(int layers)
{
    SetLayers(OWN_SCREEN_SUB, layers);
}

void GXLayers_DisableEngineALayers(void)
{
    sRemembered[OWN_SCREEN_MAIN] = 0;
}

void GXLayers_DisableEngineBLayers(void)
{
    sRemembered[OWN_SCREEN_SUB] = 0;
}

void GXLayers_EngineAToggleLayers(u8 layerMask, u8 enable)
{
    ToggleLayers(OWN_SCREEN_MAIN, layerMask, enable);
}

void GXLayers_EngineBToggleLayers(u8 layerMask, u8 enable)
{
    ToggleLayers(OWN_SCREEN_SUB, layerMask, enable);
}

int GXLayers_EngineAGetLayers(void)
{
    return sRemembered[OWN_SCREEN_MAIN];
}

void GXLayers_TurnBothDispOn(void)
{
    game_scene()->screens[OWN_SCREEN_MAIN].lit = true;
    game_scene()->screens[OWN_SCREEN_SUB].lit = true;
    GX_DispOn();
    GXS_DispOn();
}

/* The game says which screen holds the 3D picture, and that is the main one. */
void GXLayers_SwapDisplay(void)
{
    GX_SetDispSelect(gSystem.whichScreenIs3D == DS_SCREEN_MAIN ? GX_DISP_SELECT_MAIN_SUB : GX_DISP_SELECT_SUB_MAIN);
}

/* Video memory banks have no equivalent of ours: this goes with the DS memory. */
void GXLayers_SetBanks(const GXBanks *banks)
{
    /* All given back first, so no bank is asked for while another use holds it. */
    GX_ResetBankForBG();
    GX_ResetBankForBGExtPltt();
    GX_ResetBankForSubBG();
    GX_ResetBankForSubBGExtPltt();
    GX_ResetBankForOBJ();
    GX_ResetBankForOBJExtPltt();
    GX_ResetBankForSubOBJ();
    GX_ResetBankForSubOBJExtPltt();
    GX_ResetBankForTex();
    GX_ResetBankForTexPltt();

    GX_SetBankForBG(banks->unk_00);
    GX_SetBankForBGExtPltt(banks->unk_04);
    GX_SetBankForSubBG(banks->unk_08);
    GX_SetBankForSubBGExtPltt(banks->unk_0C);
    GX_SetBankForOBJ(banks->unk_10);
    GX_SetBankForOBJExtPltt(banks->unk_14);
    GX_SetBankForSubOBJ(banks->unk_18);
    GX_SetBankForSubOBJExtPltt(banks->unk_1C);
    GX_SetBankForTex(banks->unk_20);
    GX_SetBankForTexPltt(banks->unk_24);

    game_scene_use_layer_colors(OWN_SCREEN_MAIN, banks->unk_04 != GX_VRAM_BGEXTPLTT_NONE);
    game_scene_use_layer_colors(OWN_SCREEN_SUB, banks->unk_0C != GX_VRAM_SUB_BGEXTPLTT_NONE);
    game_scene_use_sprite_deep_colors(OWN_SCREEN_MAIN, banks->unk_14 != GX_VRAM_OBJEXTPLTT_NONE);
    game_scene_use_sprite_deep_colors(OWN_SCREEN_SUB, banks->unk_1C != GX_VRAM_SUB_OBJEXTPLTT_NONE);
}
