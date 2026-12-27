/*
 * render_window.c -- the frames around windows, and what sits in them: the
 * arrow and the dial that ask the player to go on or to wait, signs, and the
 * little portrait of a Pokemon.
 *
 * Replaces the decompilation's src/render_window.c (engine/own/replaced.txt).
 * Written from include/render_window.h and its callers, and checked against
 * the original's results.
 */
#include "render_window.h"

#include <nitro.h>
#include <string.h>

#include "constants/graphics.h"
#include "constants/narc.h"

#include "overlay005/sprite_resource_manager.h"

#include "character_sprite.h"
#include "graphics.h"
#include "gx_layers.h"
#include "heap.h"
#include "pokemon_sprite.h"
#include "render_text.h"
#include "sprite_transfer.h"
#include "sys_task.h"
#include "sys_task_extensions.h"
#include "sys_task_manager.h"

#include "res/graphics/signposts/field_board.naix"
#include "res/graphics/windows/pl_winframe.naix"

#define FRAMES NARC_INDEX_GRAPHIC__PL_WINFRAME
#define SIGNS NARC_INDEX_GRAPHIC__FIELD_BOARD

#define TILE_BYTES 32
#define PALETTE_BYTES 32

static enum PaletteLoadLocation PaletteOf(u8 bgLayer)
{
    return bgLayer < BG_LAYER_SUB_0 ? PAL_LOAD_MAIN_BG : PAL_LOAD_SUB_BG;
}

static void LoadLook(BgConfig *bgConfig, u8 bgLayer, u32 tilesMember, u32 paletteMember, u16 firstTile, u8 palette, u32 heapID)
{
    if (paletteMember != 0) {
        Graphics_LoadTilesToBgLayer(FRAMES, tilesMember, bgConfig, bgLayer, firstTile, 0, FALSE, heapID);
        Graphics_LoadPalette(FRAMES, paletteMember, PaletteOf(bgLayer), palette * PALETTE_BYTES, PALETTE_BYTES, heapID);
    }
}

/* A rectangle of the layer's map, all of one tile. */
static void Fill(const Window *window, u16 tile, int x, int y, int width, int height, u8 palette)
{
    Bg_FillTilemapRect(window->bgConfig, window->bgLayer, tile, x, y, width, height, palette);
}

/* ---- the plain frame --------------------------------------------------- */

static u32 StandardTiles(u8 type)
{
    return type == STANDARD_WINDOW_SYSTEM ? standard_system_NCGR : standard_field_NCGR;
}

void LoadStandardWindowTiles(BgConfig *bgConfig, u8 bgLayer, u16 offset, u8 standardWindowType, u32 heapID)
{
    Graphics_LoadTilesToBgLayer(FRAMES, StandardTiles(standardWindowType), bgConfig, bgLayer, offset, 0, FALSE, heapID);
}

u32 GetStandardWindowPaletteNARCMember(void)
{
    return standard_system_NCLR;
}

void LoadStandardWindowGraphics(BgConfig *bgConfig, u8 bgLayer, u16 tileOffset, u8 palOffset, u8 standardWindowType, u32 heapID)
{
    LoadLook(bgConfig, bgLayer, StandardTiles(standardWindowType),
        standardWindowType == STANDARD_WINDOW_UNDERGROUND ? standard_underground_NCLR : standard_system_NCLR, tileOffset,
        palOffset, heapID);
}

/* Nine tiles: corners, edges, and a middle that the window itself covers. */
static void DrawStandard(const Window *window, u16 tile, u8 palette)
{
    int left = window->tilemapLeft - 1, right = window->tilemapLeft + window->width;
    int top = window->tilemapTop - 1, bottom = window->tilemapTop + window->height;

    Fill(window, tile, left, top, 1, 1, palette);
    Fill(window, tile + 1, left + 1, top, window->width, 1, palette);
    Fill(window, tile + 2, right, top, 1, 1, palette);
    Fill(window, tile + 3, left, top + 1, 1, window->height, palette);
    Fill(window, tile + 5, right, top + 1, 1, window->height, palette);
    Fill(window, tile + 6, left, bottom, 1, 1, palette);
    Fill(window, tile + 7, left + 1, bottom, window->width, 1, palette);
    Fill(window, tile + 8, right, bottom, 1, 1, palette);
}

void Window_DrawStandardFrame(Window *window, u8 skipTransfer, u16 tile, u8 palette)
{
    DrawStandard(window, tile, palette);
    if (!skipTransfer) {
        Window_CopyToVRAM(window);
    }
}

static void Erase(Window *window, int left, int top, int width, int height, u8 skipTransfer)
{
    Fill(window, 0, left, top, width, height, 0);
    if (!skipTransfer) {
        Window_ClearAndCopyToVRAM(window);
    }
}

void Window_EraseStandardFrame(Window *window, u8 skipTransfer)
{
    Erase(window, window->tilemapLeft - 1, window->tilemapTop - 1, window->width + 2, window->height + 2, skipTransfer);
}

/* ---- the message box ----------------------------------------------------- */

/* Its tiles, six across and three down: two columns of left edge, one to
 * repeat, and three of right edge, which the arrow stands on the last of. */
enum {
    BOX_TOP = 0,
    BOX_MIDDLE = 6,
    BOX_BOTTOM = 12,
    BOX_UNDER_ARROW = 10,
};

u32 GetMessageBoxTilesNARCMember(u32 messageBoxFrame)
{
    return message_box_00_NCGR + messageBoxFrame;
}

u32 GetMessageBoxPaletteNARCMember(u32 messageBoxFrame)
{
    return message_box_00_NCLR + messageBoxFrame;
}

void LoadMessageBoxGraphics(BgConfig *bgConfig, u8 bgLayer, u16 tileOffset, u8 palOffset, u8 messageBoxFrame, u32 heapID)
{
    LoadLook(bgConfig, bgLayer, GetMessageBoxTilesNARCMember(messageBoxFrame), GetMessageBoxPaletteNARCMember(messageBoxFrame),
        tileOffset, palOffset, heapID);
}

/* `before` more columns are inside the frame, to the window's left. */
static void DrawBox(const Window *window, u16 tile, u8 palette, int before)
{
    int left = window->tilemapLeft - 2 - before, right = window->tilemapLeft + window->width;
    int top = window->tilemapTop - 1, bottom = window->tilemapTop + window->height;

    for (int column = 0; column < 2; column++) {
        Fill(window, tile + BOX_TOP + column, left + column, top, 1, 1, palette);
        Fill(window, tile + BOX_MIDDLE + column, left + column, top + 1, 1, window->height, palette);
        Fill(window, tile + BOX_BOTTOM + column, left + column, bottom, 1, 1, palette);
    }
    Fill(window, tile + BOX_TOP + 2, left + 2, top, window->width + before, 1, palette);
    Fill(window, tile + BOX_BOTTOM + 2, left + 2, bottom, window->width + before, 1, palette);
    for (int column = 0; column < 3; column++) {
        Fill(window, tile + BOX_TOP + 3 + column, right + column, top, 1, 1, palette);
        Fill(window, tile + BOX_MIDDLE + 3 + column, right + column, top + 1, 1, window->height, palette);
        Fill(window, tile + BOX_BOTTOM + 3 + column, right + column, bottom, 1, 1, palette);
    }
}

/* Two of the frame's tiles, one above the other as often as `rows`: what is
 * under the arrow or the dial, for it to be drawn over. */
static void CopyFrameUnder(const Window *window, u16 tile, u8 *to, int rows)
{
    const u8 *tiles = Bg_GetCharPtr(window->bgLayer);

    for (int i = 0; i < rows; i++) {
        memcpy(to + i * 2 * TILE_BYTES, tiles + (tile + BOX_UNDER_ARROW) * TILE_BYTES, 2 * TILE_BYTES);
    }
}

/* The arrow's three pictures, each on the frame, go after the frame's tiles. */
static void MakeArrow(Window *window, u16 tile)
{
    enum HeapID heapID = BgConfig_GetHeapID(window->bgConfig);
    u8 *tiles = Heap_AllocAtEnd(heapID, SCROLLING_CURSOR_TILE_COUNT * TILE_BYTES);
    NNSG2dCharacterData *arrow;
    void *file;
    Bitmap from, to;

    CopyFrameUnder(window, tile, tiles, SCROLLING_CURSOR_TILE_COUNT / 2);
    file = Graphics_GetCharData(FRAMES, scroll_cursor_NCGR, FALSE, &arrow, heapID);
    from = (Bitmap) { arrow->pRawData, 12, 48 };
    to = (Bitmap) { tiles, 12, 48 };
    Bitmap_BlitRect4bpp(&from, &to, 4, 0, 1, 0, 12, 48, 0);
    Bg_LoadTiles(window->bgConfig, window->bgLayer, tiles, SCROLLING_CURSOR_TILE_COUNT * TILE_BYTES, tile + MESSAGE_BOX_TILE_COUNT);
    TextPrinter_SetScrollArrowBaseTile(tile);
    Heap_Free(file);
    Heap_Free(tiles);
}

void Window_DrawMessageBox(Window *window, u32 tile, u32 palette)
{
    DrawBox(window, tile, palette, 0);
}

void Window_DrawMessageBoxWithScrollCursor(Window *window, u8 skipTransfer, u16 tile, u8 palette)
{
    DrawBox(window, tile, palette, 0);
    if (!skipTransfer) {
        Window_CopyToVRAM(window);
    }
    MakeArrow(window, tile);
}

void Window_EraseMessageBox(Window *window, u8 skipTransfer)
{
    Erase(window, window->tilemapLeft - 2, window->tilemapTop - 1, window->width + 5, window->height + 2, skipTransfer);
}

/* The box's tiles again, with their see-through pixels in a colour. */
void ReplaceTransparentTiles(BgConfig *bgConfig, u8 bgLayer, u16 bgBaseTile, u8 withTile, u8 messageBoxFrame, u32 heapID)
{
    const u32 size = MESSAGE_BOX_TILE_COUNT * TILE_BYTES;
    NNSG2dCharacterData *frame;
    void *file = Graphics_GetCharData(FRAMES, GetMessageBoxTilesNARCMember(messageBoxFrame), FALSE, &frame, heapID);
    const u8 *from = frame->pRawData;
    u8 *tiles = Heap_Alloc(heapID, size);

    for (u32 i = 0; i < size; i++) {
        tiles[i] = from[i] | ((from[i] & 0x0F) == 0 ? withTile : 0) | ((from[i] & 0xF0) == 0 ? withTile << 4 : 0);
    }
    Bg_LoadTiles(bgConfig, bgLayer, tiles, size, bgBaseTile);
    Heap_Free(file);
    Heap_Free(tiles);
}

/* ---- signs ------------------------------------------------------------------ */

/* These two have a picture, which goes to the left of the window. */
static BOOL HasPicture(u8 signpostType)
{
    return signpostType == SIGNPOST_TYPE_MAP || signpostType == SIGNPOST_TYPE_ARROW;
}

void LoadSignpostContentGraphics(BgConfig *bgConfig, u8 bgLayer, u16 baseTile, u8 palette, u8 signpostType, u16 signpostNARCMemberIdx, u32 heapID)
{
    NNSG2dPaletteData *colors;
    void *file;

    /* The frame, and room for the arrow after it. */
    Graphics_LoadTilesToBgLayer(SIGNS, signpost_frame_NCGR, bgConfig, bgLayer, baseTile,
        (SIGNPOST_FRAME_TILE_COUNT + SCROLLING_CURSOR_TILE_COUNT) * TILE_BYTES, FALSE, heapID);
    file = NARC_AllocAndReadWholeMemberByIndexPair(SIGNS, signpost_NCLR, heapID);
    NNS_G2dGetUnpackedPaletteData(file, &colors);
    Bg_LoadPalette(bgLayer, (u8 *)colors->pRawData + signpostType * PALETTE_BYTES, PALETTE_BYTES, palette * PALETTE_BYTES);
    Heap_Free(file);
    if (HasPicture(signpostType)) {
        Graphics_LoadTilesToBgLayer(SIGNS,
            (signpostType == SIGNPOST_TYPE_MAP ? city_map_empty_NCGR : route_map_00_NCGR) + signpostNARCMemberIdx, bgConfig, bgLayer,
            baseTile + SIGNPOST_FRAME_TILE_COUNT + SCROLLING_CURSOR_TILE_COUNT, SIGNPOST_CONTENT_SIZE_TILES * TILE_BYTES, FALSE,
            heapID);
    }
}

void Window_DrawSignpost(Window *window, u8 skipTransfer, u16 baseTile, u8 palette, u8 signpostType)
{
    if (HasPicture(signpostType)) {
        int left = window->tilemapLeft - SIGNPOST_CONTENT_WIDTH_TILES - 1;
        u16 picture = baseTile + SIGNPOST_FRAME_TILE_COUNT + SCROLLING_CURSOR_TILE_COUNT;

        DrawBox(window, baseTile, palette, SIGNPOST_CONTENT_WIDTH_TILES + 1);
        Fill(window, baseTile + BOX_MIDDLE + 2, window->tilemapLeft - 1, window->tilemapTop, 1, window->height, palette);
        for (int i = 0; i < SIGNPOST_CONTENT_SIZE_TILES; i++) {
            Fill(window, picture + i, left + i % SIGNPOST_CONTENT_WIDTH_TILES,
                window->tilemapTop + i / SIGNPOST_CONTENT_WIDTH_TILES, 1, 1, palette);
        }
    } else {
        DrawBox(window, baseTile, palette, 0);
    }
    if (!skipTransfer) {
        Window_CopyToVRAM(window);
    }
    MakeArrow(window, baseTile);
}

/* With a picture, the last column is left as it was. */
void Window_EraseSignpost(Window *window, u8 signpostType, u8 skipTransfer)
{
    int before = HasPicture(signpostType) ? SIGNPOST_CONTENT_WIDTH_TILES + 1 : 0;

    Erase(window, window->tilemapLeft - 2 - before, window->tilemapTop - 1, window->width + (before != 0 ? 11 : 5),
        window->height + 2, skipTransfer);
}

/* ---- the waiting dial ---------------------------------------------------------- */

#define DIAL_TILES 4
#define DIAL_BYTES (DIAL_TILES * TILE_BYTES)
#define DIAL_PICTURES 8
#define DIAL_TICKS 16

struct WaitDial {
    Window *window;
    SysTask *task;
    u16 frameTile;
    u8 tick, picture;
    BOOL ending;
    u8 pictures[DIAL_PICTURES][DIAL_BYTES];
    u8 before[DIAL_BYTES]; /* the arrow, whose tiles it takes */
};

/* The arrow's place, and its tiles. */
static void ShowDialTiles(WaitDial *dial, u8 *tiles)
{
    Bg_LoadTiles(dial->window->bgConfig, dial->window->bgLayer, tiles, DIAL_BYTES, dial->frameTile + MESSAGE_BOX_TILE_COUNT);
}

static void PointAtDial(const Window *window, const u16 tiles[DIAL_TILES])
{
    for (int i = 0; i < DIAL_TILES; i++) {
        Fill(window, tiles[i], window->tilemapLeft + window->width + 1 + i % 2, window->tilemapTop + 2 + i / 2, 1, 1,
            TILEMAP_FILL_VAL_KEEP_PALETTE);
    }
    Bg_CopyTilemapBufferToVRAM(window->bgConfig, window->bgLayer);
}

static void TickDial(SysTask *task, void *data)
{
    WaitDial *dial = data;

    if (!dial->ending && ++dial->tick == DIAL_TICKS) {
        dial->tick = 0;
        dial->picture = (dial->picture + 1) % DIAL_PICTURES;
        ShowDialTiles(dial, dial->pictures[dial->picture]);
    }
}

void *Window_AddWaitDial(Window *window, u32 baseTile)
{
    enum HeapID heapID = BgConfig_GetHeapID(window->bgConfig);
    WaitDial *dial = Heap_Alloc(heapID, sizeof(WaitDial));
    const u16 first = baseTile + MESSAGE_BOX_TILE_COUNT;
    const u16 tiles[DIAL_TILES] = { first, first + 1, first + 2, first + 3 };
    NNSG2dCharacterData *art;
    void *file;
    Bitmap from, to;

    memset(dial, 0, sizeof(*dial));
    dial->window = window;
    dial->frameTile = baseTile;
    memcpy(dial->before, (const u8 *)Bg_GetCharPtr(window->bgLayer) + first * TILE_BYTES, DIAL_BYTES);
    CopyFrameUnder(window, baseTile, dial->pictures[0], DIAL_PICTURES * DIAL_TILES / 2);
    file = Graphics_GetCharData(FRAMES, wait_dial_NCGR, FALSE, &art, heapID);
    from = (Bitmap) { art->pRawData, 16, DIAL_PICTURES * 16 };
    to = (Bitmap) { dial->pictures[0], 16, DIAL_PICTURES * 16 };
    Bitmap_BlitRect4bpp(&from, &to, 0, 0, 0, 0, 16, DIAL_PICTURES * 16, 0);
    Heap_Free(file);

    dial->task = SysTask_ExecuteOnVBlank(TickDial, dial, 0);
    ShowDialTiles(dial, dial->pictures[0]);
    PointAtDial(window, tiles);
    return dial;
}

static void EndDial(SysTask *task, WaitDial *dial)
{
    SysTask_Done(dial->task);
    Heap_Free(dial);
    SysTask_Done(task);
}

static void RemoveDial(SysTask *task, void *data)
{
    WaitDial *dial = data;
    const u16 under = dial->frameTile + BOX_UNDER_ARROW;
    const u16 tiles[DIAL_TILES] = { under, under + 1, under, under + 1 };

    ShowDialTiles(dial, dial->before);
    PointAtDial(dial->window, tiles);
    EndDial(task, dial);
}

static void ForgetDial(SysTask *task, void *data)
{
    EndDial(task, data);
}

void DestroyWaitDial(void *taskData)
{
    ((WaitDial *)taskData)->ending = TRUE;
    SysTask_ExecuteAfterVBlank(RemoveDial, taskData, 0);
}

/* For a window that has gone, or is about to be drawn over. */
void DestroyWaitDialTaskOnly(void *taskData)
{
    ((WaitDial *)taskData)->ending = TRUE;
    SysTask_ExecuteAfterVBlank(ForgetDial, taskData, 0);
}

/* ---- a Pokemon's portrait --------------------------------------------------------- */

#define PORTRAIT_TILES 10
#define PORTRAIT_BYTES (PORTRAIT_TILES * PORTRAIT_TILES * TILE_BYTES)
#define PORTRAIT_FRAMES 2
#define PORTRAIT_RESOURCE 89301
/* The picture of its animation that is the last. */
#define LAST_PICTURE 6

struct Portrait {
    u8 state; /* enum PokemonPreviewState, and first: the caller writes it */
    Window frame;
    SpriteResourceManager sprites;
    ManagedSprite *sprite;
};

static void EndPortrait(SysTask *task, struct Portrait *portrait)
{
    const Window *frame = &portrait->frame;

    Fill(frame, 0, frame->tilemapLeft - 1, frame->tilemapTop - 1, PORTRAIT_TILES + 2, PORTRAIT_TILES + 2, 0);
    Bg_ScheduleTilemapTransfer(frame->bgConfig, frame->bgLayer);
    Sprite_DeleteAndFreeResources(portrait->sprite);
    SpriteResourceManager_Cleanup(&portrait->sprites);
    SysTask_FinishAndFreeParam(task);
}

static void RunPortrait(SysTask *task, void *data)
{
    struct Portrait *portrait = data;

    switch (portrait->state) {
    case PREVIEW_STATE_REMOVE:
        EndPortrait(task, portrait);
        return;
    case PREVIEW_STATE_SET_ANIM:
        Sprite_SetAnim(portrait->sprite->sprite, 1);
        portrait->state = PREVIEW_STATE_WAIT_ANIM;
        break;
    case PREVIEW_STATE_WAIT_ANIM:
        if (Sprite_GetAnimFrame(portrait->sprite->sprite) == LAST_PICTURE) {
            portrait->state = PREVIEW_STATE_WAIT;
        }
        break;
    }
    Sprite_UpdateAnim(portrait->sprite->sprite, FX32_ONE);
    SpriteList_Update(portrait->sprites.spriteList);
}

static struct Portrait *NewPortrait(BgConfig *bgConfig, u8 bgLayer, u8 x, u8 y, enum HeapID heapID)
{
    struct Portrait *portrait = SysTask_GetParam(SysTask_StartAndAllocateParam(RunPortrait, sizeof(struct Portrait), 0, heapID));

    portrait->state = PREVIEW_STATE_WAIT;
    portrait->frame = (Window) {
        .bgConfig = bgConfig, .bgLayer = bgLayer, .tilemapLeft = x, .tilemapTop = y, .width = PORTRAIT_TILES,
        .height = PORTRAIT_TILES
    };
    return portrait;
}

static void MakePortraitSprite(struct Portrait *portrait, enum HeapID heapID)
{
    SpriteResourceManager *sprites = &portrait->sprites;
    SpriteResourceCapacities capacities = { .asArray = { 1, 1, 1, 1, 0, 0 } };
    const SpriteTemplate sprite = {
        .x = (portrait->frame.tilemapLeft + PORTRAIT_TILES / 2) * 8, .y = (portrait->frame.tilemapTop + PORTRAIT_TILES / 2) * 8,
        .vramType = NNS_G2D_VRAM_TYPE_2DMAIN,
        .resources = { PORTRAIT_RESOURCE, PORTRAIT_RESOURCE, PORTRAIT_RESOURCE, PORTRAIT_RESOURCE }
    };

    SpriteResourceManager_SetCapacities(sprites, &capacities, 1, heapID);
    SpriteResourceManager_AddPalette(sprites, FRAMES, pokemon_preview_NCLR, FALSE, 1, NNS_G2D_VRAM_TYPE_2DMAIN, PORTRAIT_RESOURCE);
    SpriteResourceManager_AddCell(sprites, FRAMES, pokemon_preview_cell_NCER, FALSE, PORTRAIT_RESOURCE);
    SpriteResourceManager_AddAnimation(sprites, FRAMES, pokemon_preview_anim_NANR, FALSE, PORTRAIT_RESOURCE);
    SpriteResourceManager_AddTiles(sprites, FRAMES, pokemon_preview_NCGR, FALSE, NNS_G2D_VRAM_TYPE_2DMAIN, PORTRAIT_RESOURCE);
    portrait->sprite = SpriteResourceManager_CreateManagedSprite(sprites, &sprite);
    SpriteList_Update(sprites->spriteList);
    GXLayers_EngineBToggleLayers(GX_PLANEMASK_OBJ, TRUE);
}

/* The sprite was made with a picture of nothing: its tiles and colours are put
 * where that one's are. */
static void ShowPokemon(struct Portrait *portrait, const PokemonSpriteTemplate *pokemon)
{
    static const TileRegion REGIONS[PORTRAIT_FRAMES] = { FRAME_0_REGION, FRAME_1_REGION };
    SpriteResourceManager *sprites = &portrait->sprites;
    enum HeapID heapID = sprites->heapID;
    NNSG2dImageProxy *image;
    u8 *tiles = Heap_Alloc(heapID, PORTRAIT_FRAMES * PORTRAIT_BYTES);
    void *colors;

    for (int i = 0; i < PORTRAIT_FRAMES; i++) {
        CharacterSprite_LoadSpriteRegion(pokemon->narcID, pokemon->character, heapID, &REGIONS[i], tiles + i * PORTRAIT_BYTES);
    }
    DC_FlushRange(tiles, PORTRAIT_FRAMES * PORTRAIT_BYTES);
    image = SpriteTransfer_GetImageProxy(
        SpriteResourceCollection_Find(sprites->resourceCollections[SPRITE_RESOURCE_CHAR], PORTRAIT_RESOURCE));
    GX_LoadOBJ(tiles, NNS_G2dGetImageLocation(image, NNS_G2D_VRAM_TYPE_2DMAIN), PORTRAIT_FRAMES * PORTRAIT_BYTES);
    Heap_Free(tiles);

    colors = CharacterSprite_LoadPalette(pokemon->narcID, pokemon->palette, heapID);
    DC_FlushRange(colors, PALETTE_BYTES);
    GX_LoadOBJPltt(colors,
        NNS_G2dGetImagePaletteLocation(
            SpriteTransfer_GetPaletteProxy(
                SpriteResourceCollection_Find(sprites->resourceCollections[SPRITE_RESOURCE_PLTT], PORTRAIT_RESOURCE), image),
            NNS_G2D_VRAM_TYPE_2DMAIN),
        PALETTE_BYTES);
    Heap_Free(colors);
}

static u8 *DrawPortrait(struct Portrait *portrait, const PokemonSpriteTemplate *pokemon, u8 palette, u16 baseTile)
{
    const Window *frame = &portrait->frame;

    ShowPokemon(portrait, pokemon);
    DrawStandard(frame, baseTile, palette);
    Fill(frame, baseTile + 4, frame->tilemapLeft, frame->tilemapTop, PORTRAIT_TILES, PORTRAIT_TILES, palette);
    Bg_CopyTilemapBufferToVRAM(frame->bgConfig, frame->bgLayer);
    return &portrait->state;
}

u8 *DrawPokemonPreview(BgConfig *bgConfig, u8 bgLayer, u8 x, u8 y, u8 palette, u16 baseTile, u16 species, u8 gender, enum HeapID heapID)
{
    struct Portrait *portrait = NewPortrait(bgConfig, bgLayer, x, y, heapID);
    PokemonSpriteTemplate pokemon;

    MakePortraitSprite(portrait, heapID);
    BuildPokemonSpriteTemplate(&pokemon, species, gender, FACE_FRONT, FALSE, 0, 0);
    return DrawPortrait(portrait, &pokemon, palette, baseTile);
}

u8 *DrawPokemonPreviewFromStruct(BgConfig *bgConfig, u8 bgLayer, u8 x, u8 y, u8 palette, u16 baseTile, Pokemon *mon, enum HeapID heapID)
{
    struct Portrait *portrait = NewPortrait(bgConfig, bgLayer, x, y, heapID);
    PokemonSpriteTemplate pokemon;

    MakePortraitSprite(portrait, heapID);
    Pokemon_BuildSpriteTemplate(&pokemon, mon, FACE_FRONT);
    return DrawPortrait(portrait, &pokemon, palette, baseTile);
}
