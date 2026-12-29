/*
 * display.c -- the DS library's display calls, told to the scene.
 *
 * The game's screens call the library themselves in some 200 files. Every one
 * of those calls comes here instead (display_calls.h): it goes to the scene,
 * and on to the registers and memory the DS renderer still reads.
 */
#include <nitro.h>
#include <stdlib.h>

#include "ds_screen.h"
#include "game_scene.h"
#include "pc_hblank.h"
#include "pc_mi.h"

#define MAIN OWN_SCREEN_MAIN
#define SUB OWN_SCREEN_SUB

static struct own_screen *Screen(enum own_screen_id id)
{
    return &game_scene()->screens[id];
}

/* ---- memory ----------------------------------------------------------- */

static u16 Control(enum own_screen_id id, int layer)
{
    return *(vu16 *)((id == MAIN ? 0x04000008 : 0x04001008) + layer * 2);
}

static void Map(enum own_screen_id id, int layer, const void *src, u32 offset, u32 size)
{
    game_scene_load_map(id, Control(id, layer) >> 8 & 31, src, offset, size);
}

static void Tiles(enum own_screen_id id, int layer, const void *src, u32 offset, u32 size)
{
    game_scene_load_tiles(id, Control(id, layer) >> 2 & 15, src, offset, size);
}

#define LOAD(name, tell) \
    void own_GX_##name(const void *src, u32 offset, u32 size) \
    { \
        const enum own_screen_id id = MAIN; \
        GX_##name(src, offset, size); \
        tell; \
    } \
    void own_GXS_##name(const void *src, u32 offset, u32 size) \
    { \
        const enum own_screen_id id = SUB; \
        GXS_##name(src, offset, size); \
        tell; \
    }

LOAD(LoadBGPltt, game_scene_load_colors(id, src, offset / 2, size / 2))
LOAD(LoadBGExtPltt, game_scene_load_layer_colors(id, src, offset / 2, size / 2))
LOAD(LoadOBJPltt, game_scene_load_sprite_colors(id, src, offset / 2, size / 2))
LOAD(LoadOBJ, game_scene_load_sprite_tiles(id, src, offset, size))
LOAD(LoadBG0Scr, Map(id, 0, src, offset, size))
LOAD(LoadBG1Scr, Map(id, 1, src, offset, size))
LOAD(LoadBG2Scr, Map(id, 2, src, offset, size))
LOAD(LoadBG3Scr, Map(id, 3, src, offset, size))
LOAD(LoadBG0Char, Tiles(id, 0, src, offset, size))
LOAD(LoadBG1Char, Tiles(id, 1, src, offset, size))
LOAD(LoadBG2Char, Tiles(id, 2, src, offset, size))
LOAD(LoadBG3Char, Tiles(id, 3, src, offset, size))

LOAD(LoadOBJExtPltt, game_scene_load_sprite_deep_colors(id, src, offset / 2, size / 2))
LOAD(LoadOAM, game_scene_load_sprites(id, src, offset, size))

/* Into tiles found with Bg_GetCharPtr. A set can start every 0x4000 bytes and
 * reach over the next three, and the game may show any of those. */
static void TilesWritten(enum own_screen_id id, u32 bank, u32 at, u32 size)
{
    for (int set = 0; set < GAME_TILE_SETS; set++) {
        u32 start = bank + set * 0x4000;
        u32 from = MATH_MAX(at, start), to = MATH_MIN(at + size, start + GAME_TILE_SET_BYTES);

        if (from < to) {
            game_scene_load_tiles(id, set, (const void *)from, from - start, to - from);
        }
    }
}

/*
 * Some twenty files write the palettes or the tiles, or clear whole banks, by
 * address. The port's memory calls say so here after they have written.
 */
static void Written(u32 at, u32 size)
{
    static const struct {
        u32 at, size;
        enum own_screen_id id;
        void (*load)(enum own_screen_id id, const void *src, u32 first, u32 count);
    } PALETTES[] = {
        { HW_BG_PLTT, HW_BG_PLTT_SIZE, MAIN, game_scene_load_colors },
        { HW_DB_BG_PLTT, HW_DB_BG_PLTT_SIZE, SUB, game_scene_load_colors },
        { HW_OBJ_PLTT, HW_OBJ_PLTT_SIZE, MAIN, game_scene_load_sprite_colors },
        { HW_DB_OBJ_PLTT, HW_DB_OBJ_PLTT_SIZE, SUB, game_scene_load_sprite_colors },
    };
    static const struct {
        u32 at, size;
        enum own_screen_id id;
        void (*load)(enum own_screen_id id, const void *src, u32 offset, u32 size);
    } SPRITES[] = {
        { HW_OBJ_VRAM, HW_OBJ_VRAM_SIZE, MAIN, game_scene_load_sprite_tiles },
        { HW_DB_OBJ_VRAM, HW_DB_OBJ_VRAM_SIZE, SUB, game_scene_load_sprite_tiles },
        { HW_OAM, HW_OAM_SIZE, MAIN, game_scene_load_sprites },
        { HW_DB_OAM, HW_DB_OAM_SIZE, SUB, game_scene_load_sprites },
    };
    static const struct {
        u32 at, size;
        void (*clear)(enum own_screen_id id);
        enum own_screen_id id;
    } BANKS[] = {
        { HW_BG_VRAM, HW_BG_VRAM_SIZE, game_scene_clear_layers, MAIN },
        { HW_DB_BG_VRAM, HW_DB_BG_VRAM_SIZE, game_scene_clear_layers, SUB },
        { HW_OBJ_VRAM, HW_OBJ_VRAM_SIZE, game_scene_clear_sprites, MAIN },
        { HW_DB_OBJ_VRAM, HW_DB_OBJ_VRAM_SIZE, game_scene_clear_sprites, SUB },
    };

    for (int i = 0; i < NELEMS(PALETTES); i++) {
        u32 from = MATH_MAX(at, PALETTES[i].at), to = MATH_MIN(at + size, PALETTES[i].at + PALETTES[i].size);

        if (from < to) {
            PALETTES[i].load(PALETTES[i].id, (const void *)from, (from - PALETTES[i].at) / 2, (to - from) / 2);
        }
    }
    for (int i = 0; i < NELEMS(SPRITES); i++) {
        u32 from = MATH_MAX(at, SPRITES[i].at), to = MATH_MIN(at + size, SPRITES[i].at + SPRITES[i].size);

        if (from < to) {
            SPRITES[i].load(SPRITES[i].id, (const void *)from, from - SPRITES[i].at, to - from);
        }
    }
    for (int i = 0; i < NELEMS(BANKS); i++) {
        if (at <= BANKS[i].at && at + size >= BANKS[i].at + BANKS[i].size && *(vu32 *)BANKS[i].at == 0) {
            BANKS[i].clear(BANKS[i].id);
            return;
        }
    }
    if (at >= HW_BG_VRAM && at < HW_BG_VRAM + HW_BG_VRAM_SIZE) {
        TilesWritten(MAIN, HW_BG_VRAM, at, size);
    } else if (at >= HW_DB_BG_VRAM && at < HW_DB_BG_VRAM + HW_DB_BG_VRAM_SIZE) {
        TilesWritten(SUB, HW_DB_BG_VRAM, at, size);
    }
}

/* Each colour that has been pointed at, which the game may write at any time. */
static u8 sPointedAt[OWN_SCREENS][256];

static GXRgb *Color(enum own_screen_id id, int color)
{
    sPointedAt[id][color & 255] = TRUE;
    return (GXRgb *)(id == MAIN ? HW_BG_PLTT : HW_DB_BG_PLTT) + color;
}

GXRgb *own_main_color(int color)
{
    return Color(MAIN, color);
}

GXRgb *own_sub_color(int color)
{
    return Color(SUB, color);
}

void display_settle(enum own_screen_id id)
{
    for (int i = 0; i < 256; i++) {
        if (sPointedAt[id][i]) {
            game_scene_load_colors(id, Color(id, i), i, 1);
        }
    }
    /* The wireless icon writes the first sprites through a pointer. No one else
     * does: render_oam.c keeps the first four and the first turn for it. */
    game_scene_load_sprites(id, (const void *)(id == MAIN ? HW_OAM : HW_DB_OAM), 0, 4 * sizeof(GXOamAttr));
}

/* ---- blending ----------------------------------------------------------- */

/* The amounts outlast a change of what they are for. */
static struct Blend {
    enum own_blend_mode mode;
    u32 top, under;
    int topAmount, underAmount, brightness;
} sBlends[OWN_SCREENS];

static int Sixteenths(int amount)
{
    return MATH_MIN(amount & 31, OWN_FULL);
}

static void ShowBlend(enum own_screen_id id)
{
    const struct Blend *b = &sBlends[id];

    Screen(id)->blend = (struct own_blend) {
        .mode = b->mode, .top = b->top & 63, .under = b->under & 63,
        .top_amount = Sixteenths(b->topAmount), .under_amount = Sixteenths(b->underAmount),
        .strength = Sixteenths(b->brightness)
    };
}

static void Mix(enum own_screen_id id, int top, int under, int topAmount, int underAmount)
{
    sBlends[id].mode = OWN_BLEND_MIX;
    sBlends[id].top = top;
    sBlends[id].under = under;
    sBlends[id].topAmount = topAmount;
    sBlends[id].underAmount = underAmount;
    ShowBlend(id);
}

static void Brighten(enum own_screen_id id, int top, int under, int brightness)
{
    sBlends[id].mode = brightness < 0 ? OWN_BLEND_DARKEN : OWN_BLEND_LIGHTEN;
    sBlends[id].top = top;
    sBlends[id].under = under;
    sBlends[id].brightness = abs(brightness);
    ShowBlend(id);
}

static void ChangeAmounts(enum own_screen_id id, int topAmount, int underAmount)
{
    sBlends[id].topAmount = topAmount;
    sBlends[id].underAmount = underAmount;
    ShowBlend(id);
}

static void NoBlend(enum own_screen_id id)
{
    sBlends[id].mode = OWN_BLEND_NONE;
    sBlends[id].top = sBlends[id].under = 0;
    ShowBlend(id);
}

/* ---- the rest of a screen ------------------------------------------------ */

static void Clip(enum own_screen_id id, int clip, int left, int top, int right, int bottom)
{
    ds_clip_edges((left & 255) << 8 | (right & 255), (top & 255) << 8 | (bottom & 255), &Screen(id)->clips[clip]);
}

static struct own_view View(int layers, BOOL blends)
{
    return (struct own_view) { .shows = layers & OWN_SHOW_ALL, .blends = blends || (layers & 0x20) };
}

/* X(a call, its arguments, what it is passed on as, what the scene is told). */
#define SET(name, args, pass, tell) \
    void own_G2_##name args \
    { \
        const enum own_screen_id id = MAIN; \
        G2_##name pass; \
        tell; \
    } \
    void own_G2S_##name args \
    { \
        const enum own_screen_id id = SUB; \
        G2S_##name pass; \
        tell; \
    }

SET(SetBlendAlpha, (int top, int under, int topAmount, int underAmount), (top, under, topAmount, underAmount),
    Mix(id, top, under, topAmount, underAmount))
SET(SetBlendBrightness, (int top, int brightness), (top, brightness), Brighten(id, top, 0, brightness))
SET(SetBlendBrightnessExt, (int top, int under, int topAmount, int underAmount, int brightness),
    (top, under, topAmount, underAmount, brightness),
    (ChangeAmounts(id, topAmount, underAmount), Brighten(id, top, under, brightness)))
SET(ChangeBlendAlpha, (int topAmount, int underAmount), (topAmount, underAmount),
    ChangeAmounts(id, topAmount, underAmount))
SET(BlendNone, (void), (), NoBlend(id))

SET(SetWnd0Position, (int left, int top, int right, int bottom), (left, top, right, bottom),
    Clip(id, 0, left, top, right, bottom))
SET(SetWnd1Position, (int left, int top, int right, int bottom), (left, top, right, bottom),
    Clip(id, 1, left, top, right, bottom))
SET(SetWnd0InsidePlane, (int layers, BOOL blends), (layers, blends), Screen(id)->clips[0].inside = View(layers, blends))
SET(SetWnd1InsidePlane, (int layers, BOOL blends), (layers, blends), Screen(id)->clips[1].inside = View(layers, blends))
SET(SetWndOBJInsidePlane, (int layers, BOOL blends), (layers, blends),
    Screen(id)->sprite_clip.inside = View(layers, blends))
SET(SetWndOutsidePlane, (int layers, BOOL blends), (layers, blends), Screen(id)->outside = View(layers, blends))

SET(SetBG0Priority, (int priority), (priority), Screen(id)->layers[0].priority = priority & 3)
SET(SetBG1Priority, (int priority), (priority), Screen(id)->layers[1].priority = priority & 3)
SET(SetBG2Priority, (int priority), (priority), Screen(id)->layers[2].priority = priority & 3)
SET(SetBG3Priority, (int priority), (priority), Screen(id)->layers[3].priority = priority & 3)
SET(SetBG0Offset, (int x, int y), (x, y), game_scene_scroll(id, 0, x, y))
SET(SetBG1Offset, (int x, int y), (x, y), game_scene_scroll(id, 1, x, y))
SET(SetBG2Offset, (int x, int y), (x, y), game_scene_scroll(id, 2, x, y))
SET(SetBG3Offset, (int x, int y), (x, y), game_scene_scroll(id, 3, x, y))
SET(SetBG2Affine, (const MtxFx22 *mtx, int centerX, int centerY, int x, int y), (mtx, centerX, centerY, x, y),
    game_scene_turn(id, 2, mtx, centerX, centerY, x, y))
SET(SetBG3Affine, (const MtxFx22 *mtx, int centerX, int centerY, int x, int y), (mtx, centerX, centerY, x, y),
    game_scene_turn(id, 3, mtx, centerX, centerY, x, y))
SET(SetBGMosaicSize, (int width, int height), (width, height), game_scene_mosaic_size(id, width + 1, height + 1))
SET(SetOBJMosaicSize, (int width, int height), (width, height),
    (Screen(id)->sprite_mosaic_x = (width & 15) + 1, Screen(id)->sprite_mosaic_y = (height & 15) + 1))

#define SET_SCREEN(name, args, pass, tell) \
    void own_GX_##name args \
    { \
        const enum own_screen_id id = MAIN; \
        GX_##name pass; \
        tell; \
    } \
    void own_GXS_##name args \
    { \
        const enum own_screen_id id = SUB; \
        GXS_##name pass; \
        tell; \
    }

SET_SCREEN(SetVisiblePlane, (int layers), (layers), Screen(id)->shows = layers & OWN_SHOW_ALL)
SET_SCREEN(SetVisibleWnd, (int windows), (windows),
    (Screen(id)->clips[0].on = windows & 1, Screen(id)->clips[1].on = windows >> 1 & 1,
        Screen(id)->sprite_clip.on = windows >> 2 & 1))
SET_SCREEN(SetOBJVRamModeChar, (GXOBJVRamModeChar layout), (layout), game_scene_sprite_layout(id, layout))
SET_SCREEN(SetMasterBrightness, (int brightness), (brightness),
    Screen(id)->brightness = MATH_CLAMP(brightness, -OWN_FULL, OWN_FULL) * (OWN_BRIGHTEST / OWN_FULL))

void own_GX_SetDispSelect(GXDispSelect which)
{
    GX_SetDispSelect(which);
    game_scene()->top = which == GX_DISP_SELECT_MAIN_SUB ? MAIN : SUB;
}

void own_GX_SetGraphicsMode(GXDispMode shown, GXBGMode mode, GXBG0As layer0)
{
    GX_SetGraphicsMode(shown, mode, layer0);
    game_scene_show_3d(layer0 == GX_BG0_AS_3D);
}

void own_G3X_SetHOffset(int x)
{
    G3X_SetHOffset(x);
    game_scene_scroll(MAIN, 0, x, Screen(MAIN)->layers[0].scroll_y);
}

/* ---- row by row ------------------------------------------------------------ */

/*
 * The DS changes a picture on its way down the screen in two ways: a callback
 * after each row, whose calls come here like any other, and a table of register
 * values copied in a row at a time, which is read below as what it says.
 */
static struct {
    const u8 *src;
    u32 dest, size;
} sTable;

static void TableStarts(u32 channel, const void *src, void *dest, u32 size)
{
    if (channel == 0) {
        sTable.src = src;
        sTable.dest = (u32)dest;
        sTable.size = size;
    }
}

void own_MI_HBlankDmaCopy16(u32 channel, const void *src, void *dest, u32 size)
{
    MI_HBlankDmaCopy16(channel, src, dest, size);
    TableStarts(channel, src, dest, size);
}

void own_MI_HBlankDmaCopy32(u32 channel, const void *src, void *dest, u32 size)
{
    MI_HBlankDmaCopy32(channel, src, dest, size);
    TableStarts(channel, src, dest, size);
}

void own_MI_StopDma(u32 channel)
{
    MI_StopDma(channel);
    if (channel == 0) {
        sTable.src = NULL;
    }
}

/* One row of the table: scrolling is 4 bytes a layer from 0x10, and turning 16
 * each for layers 2 and 3 from 0x20. */
static void ShowTableRow(int row)
{
    const u8 *src = sTable.src + row * sTable.size;
    enum own_screen_id id = sTable.dest & 0x1000 ? SUB : MAIN;
    u32 at = sTable.dest & 0xFFF;

    for (u32 done = 0; done < sTable.size;) {
        const s16 *half = (const s16 *)(src + done);
        const s32 *word = (const s32 *)(src + done);

        if (at + done >= 0x10 && at + done < 0x20) {
            int layer = (at + done - 0x10) / 4;

            game_scene_scroll(id, layer, half[0],
                sTable.size - done >= 4 ? half[1] : Screen(id)->layers[layer].scroll_y);
            done += 4;
        } else if ((at + done == 0x20 || at + done == 0x30) && sTable.size - done >= 16) {
            /* Where the next row starts, and not the screen as a whole. */
            game_scene_set_turn(id, at + done == 0x20 ? 2 : 3, &(struct own_transform) {
                .xx = half[0], .xy = half[1], .yx = half[2], .yy = half[3],
                .x0 = (word[2] << 4 >> 4) - half[1] * (row + 1), .y0 = (word[3] << 4 >> 4) - half[3] * (row + 1)
            });
            done += 16;
        } else {
            return;
        }
    }
}

/* Before what follows each row: the scene still says how that row looks. */
static void RowDone(int row)
{
    if (row == PC_HBLANK_NONE) {
        game_scene_no_rows();
    } else if (row == PC_HBLANK_BEGIN) {
        game_scene_rows_begin();
    } else if (row == PC_HBLANK_END) {
        game_scene_rows_end();
    } else {
        game_scene_row(row);
        if (sTable.src != NULL) {
            ShowTableRow(row);
        }
    }
}

void display_install(void)
{
    pc_mi_on_display_write = Written;
    pc_hblank_on_row = RowDone;
}
