/*
 * display_calls.h -- the DS library's display calls, answered by display.c.
 *
 * Included ahead of every game, client and adapter file, and of the DS's 2D
 * library, which loads for the game what it queues (engine/pc/Makefile),
 * so a caller that sets the display itself reaches the scene without being
 * edited. tools/ds_usage.py reads this list too: a name on it is ours.
 *
 * Not here, because the scene has nothing to say to them yet: textures and
 * picture capture (docs/OWN_ENGINE.md, phase 3), and the calls that only read a
 * setting back.
 */
#ifndef DISPLAY_CALLS_H
#define DISPLAY_CALLS_H

#include <nitro.h>

/* Each once for the main screen and once for the sub. */
#define DISPLAY_LOADS(X) \
    X(LoadBGPltt) X(LoadOBJPltt) X(LoadBGExtPltt) X(LoadOBJExtPltt) X(LoadOBJ) X(LoadOAM) \
    X(LoadBG0Scr) X(LoadBG1Scr) X(LoadBG2Scr) X(LoadBG3Scr) \
    X(LoadBG0Char) X(LoadBG1Char) X(LoadBG2Char) X(LoadBG3Char)

#define DISPLAY_LOAD(name) \
    void own_GX_##name(const void *src, u32 offset, u32 size); \
    void own_GXS_##name(const void *src, u32 offset, u32 size);
DISPLAY_LOADS(DISPLAY_LOAD)
#undef DISPLAY_LOAD

#define DISPLAY_SETTINGS(X) \
    X(SetBlendAlpha, (int top, int under, int topAmount, int underAmount)) \
    X(SetBlendBrightness, (int top, int brightness)) \
    X(SetBlendBrightnessExt, (int top, int under, int topAmount, int underAmount, int brightness)) \
    X(ChangeBlendAlpha, (int topAmount, int underAmount)) \
    X(BlendNone, (void)) \
    X(SetWnd0Position, (int left, int top, int right, int bottom)) \
    X(SetWnd1Position, (int left, int top, int right, int bottom)) \
    X(SetWnd0InsidePlane, (int layers, BOOL blends)) \
    X(SetWnd1InsidePlane, (int layers, BOOL blends)) \
    X(SetWndOBJInsidePlane, (int layers, BOOL blends)) \
    X(SetWndOutsidePlane, (int layers, BOOL blends)) \
    X(SetBG0Priority, (int priority)) \
    X(SetBG1Priority, (int priority)) \
    X(SetBG2Priority, (int priority)) \
    X(SetBG3Priority, (int priority)) \
    X(SetBG0Offset, (int x, int y)) \
    X(SetBG1Offset, (int x, int y)) \
    X(SetBG2Offset, (int x, int y)) \
    X(SetBG3Offset, (int x, int y)) \
    X(SetBG2Affine, (const MtxFx22 *mtx, int centerX, int centerY, int x, int y)) \
    X(SetBG3Affine, (const MtxFx22 *mtx, int centerX, int centerY, int x, int y)) \
    X(SetBGMosaicSize, (int width, int height)) \
    X(SetOBJMosaicSize, (int width, int height))

#define DISPLAY_SETTING(name, args) \
    void own_G2_##name args; \
    void own_G2S_##name args;
DISPLAY_SETTINGS(DISPLAY_SETTING)
#undef DISPLAY_SETTING

void own_GX_SetVisiblePlane(int layers);
void own_GXS_SetVisiblePlane(int layers);
void own_GX_SetVisibleWnd(int windows);
void own_GXS_SetVisibleWnd(int windows);
void own_GX_SetOBJVRamModeChar(GXOBJVRamModeChar layout);
void own_GXS_SetOBJVRamModeChar(GXOBJVRamModeChar layout);
void own_GX_SetMasterBrightness(int brightness);
void own_GXS_SetMasterBrightness(int brightness);
void own_GX_SetDispSelect(GXDispSelect which);
void own_GX_SetGraphicsMode(GXDispMode shown, GXBGMode mode, GXBG0As layer0);
void own_G3X_SetHOffset(int x);
void own_MI_HBlankDmaCopy16(u32 channel, const void *src, void *dest, u32 size);
void own_MI_HBlankDmaCopy32(u32 channel, const void *src, void *dest, u32 size);
void own_MI_StopDma(u32 channel);
void own_NNS_GfdDoVramTransfer(void);

GXRgb *own_main_color(int color);
GXRgb *own_sub_color(int color);

/* display.c itself reaches the DS under these names. */
#ifndef DISPLAY_REACHES_DS

#define GX_LoadBGPltt own_GX_LoadBGPltt
#define GXS_LoadBGPltt own_GXS_LoadBGPltt
#define GX_LoadOBJPltt own_GX_LoadOBJPltt
#define GXS_LoadOBJPltt own_GXS_LoadOBJPltt
#define GX_LoadBGExtPltt own_GX_LoadBGExtPltt
#define GXS_LoadBGExtPltt own_GXS_LoadBGExtPltt
#define GX_LoadOBJExtPltt own_GX_LoadOBJExtPltt
#define GXS_LoadOBJExtPltt own_GXS_LoadOBJExtPltt
#define GX_LoadOBJ own_GX_LoadOBJ
#define GXS_LoadOBJ own_GXS_LoadOBJ
#define GX_LoadOAM own_GX_LoadOAM
#define GXS_LoadOAM own_GXS_LoadOAM
#define GX_LoadBG0Scr own_GX_LoadBG0Scr
#define GX_LoadBG1Scr own_GX_LoadBG1Scr
#define GX_LoadBG2Scr own_GX_LoadBG2Scr
#define GX_LoadBG3Scr own_GX_LoadBG3Scr
#define GXS_LoadBG0Scr own_GXS_LoadBG0Scr
#define GXS_LoadBG1Scr own_GXS_LoadBG1Scr
#define GXS_LoadBG2Scr own_GXS_LoadBG2Scr
#define GXS_LoadBG3Scr own_GXS_LoadBG3Scr
#define GX_LoadBG0Char own_GX_LoadBG0Char
#define GX_LoadBG1Char own_GX_LoadBG1Char
#define GX_LoadBG2Char own_GX_LoadBG2Char
#define GX_LoadBG3Char own_GX_LoadBG3Char
#define GXS_LoadBG0Char own_GXS_LoadBG0Char
#define GXS_LoadBG1Char own_GXS_LoadBG1Char
#define GXS_LoadBG2Char own_GXS_LoadBG2Char
#define GXS_LoadBG3Char own_GXS_LoadBG3Char

#define G2_SetBlendAlpha own_G2_SetBlendAlpha
#define G2S_SetBlendAlpha own_G2S_SetBlendAlpha
#define G2_SetBlendBrightness own_G2_SetBlendBrightness
#define G2S_SetBlendBrightness own_G2S_SetBlendBrightness
#define G2_SetBlendBrightnessExt own_G2_SetBlendBrightnessExt
#define G2S_SetBlendBrightnessExt own_G2S_SetBlendBrightnessExt
#define G2_ChangeBlendAlpha own_G2_ChangeBlendAlpha
#define G2S_ChangeBlendAlpha own_G2S_ChangeBlendAlpha
#define G2_BlendNone own_G2_BlendNone
#define G2S_BlendNone own_G2S_BlendNone
#define G2_SetWnd0Position own_G2_SetWnd0Position
#define G2S_SetWnd0Position own_G2S_SetWnd0Position
#define G2_SetWnd1Position own_G2_SetWnd1Position
#define G2S_SetWnd1Position own_G2S_SetWnd1Position
#define G2_SetWnd0InsidePlane own_G2_SetWnd0InsidePlane
#define G2S_SetWnd0InsidePlane own_G2S_SetWnd0InsidePlane
#define G2_SetWnd1InsidePlane own_G2_SetWnd1InsidePlane
#define G2S_SetWnd1InsidePlane own_G2S_SetWnd1InsidePlane
#define G2_SetWndOutsidePlane own_G2_SetWndOutsidePlane
#define G2S_SetWndOutsidePlane own_G2S_SetWndOutsidePlane
#define G2_SetWndOBJInsidePlane own_G2_SetWndOBJInsidePlane
#define G2S_SetWndOBJInsidePlane own_G2S_SetWndOBJInsidePlane
#define G2_SetBG0Priority own_G2_SetBG0Priority
#define G2_SetBG1Priority own_G2_SetBG1Priority
#define G2_SetBG2Priority own_G2_SetBG2Priority
#define G2_SetBG3Priority own_G2_SetBG3Priority
#define G2S_SetBG0Priority own_G2S_SetBG0Priority
#define G2S_SetBG1Priority own_G2S_SetBG1Priority
#define G2S_SetBG2Priority own_G2S_SetBG2Priority
#define G2S_SetBG3Priority own_G2S_SetBG3Priority
#define G2_SetBG0Offset own_G2_SetBG0Offset
#define G2_SetBG1Offset own_G2_SetBG1Offset
#define G2_SetBG2Offset own_G2_SetBG2Offset
#define G2_SetBG3Offset own_G2_SetBG3Offset
#define G2S_SetBG0Offset own_G2S_SetBG0Offset
#define G2S_SetBG1Offset own_G2S_SetBG1Offset
#define G2S_SetBG2Offset own_G2S_SetBG2Offset
#define G2S_SetBG3Offset own_G2S_SetBG3Offset
#define G2_SetBG2Affine own_G2_SetBG2Affine
#define G2_SetBG3Affine own_G2_SetBG3Affine
#define G2S_SetBG2Affine own_G2S_SetBG2Affine
#define G2S_SetBG3Affine own_G2S_SetBG3Affine
#define G2_SetBGMosaicSize own_G2_SetBGMosaicSize
#define G2S_SetBGMosaicSize own_G2S_SetBGMosaicSize
#define G2_SetOBJMosaicSize own_G2_SetOBJMosaicSize
#define G2S_SetOBJMosaicSize own_G2S_SetOBJMosaicSize

#define GX_SetVisiblePlane own_GX_SetVisiblePlane
#define GXS_SetVisiblePlane own_GXS_SetVisiblePlane
#define GX_SetVisibleWnd own_GX_SetVisibleWnd
#define GXS_SetVisibleWnd own_GXS_SetVisibleWnd
#define GX_SetOBJVRamModeChar own_GX_SetOBJVRamModeChar
#define GXS_SetOBJVRamModeChar own_GXS_SetOBJVRamModeChar
#define GX_SetMasterBrightness own_GX_SetMasterBrightness
#define GXS_SetMasterBrightness own_GXS_SetMasterBrightness
#define GX_SetDispSelect own_GX_SetDispSelect
#define GX_SetGraphicsMode own_GX_SetGraphicsMode
#define G3X_SetHOffset own_G3X_SetHOffset
#define MI_HBlankDmaCopy16 own_MI_HBlankDmaCopy16
#define MI_HBlankDmaCopy32 own_MI_HBlankDmaCopy32
#define MI_StopDma own_MI_StopDma

/* The DS library's queue is vram_transfer.c's. */
#define NNS_GfdDoVramTransfer own_NNS_GfdDoVramTransfer

/* The game writes single colours through these: *HW_BG_A_PLTT_COLOR(0, 0) = c. */
#ifdef POKEPLATINUM_CONSTANTS_GRAPHICS_H
#undef HW_BG_A_PLTT_COLOR
#undef HW_BG_B_PLTT_COLOR
#define HW_BG_A_PLTT_COLOR(palette, color) own_main_color((palette) * SLOTS_PER_PALETTE + (color))
#define HW_BG_B_PLTT_COLOR(palette, color) own_sub_color((palette) * SLOTS_PER_PALETTE + (color))
#endif

#endif /* DISPLAY_REACHES_DS */

#endif /* DISPLAY_CALLS_H */
