/*
 * bg_window.c -- the game's background layers and windows, but for the drawing
 * (bg_window_draw.c).
 *
 * Replaces the decompilation's src/bg_window.c (engine/own/replaced.txt).
 * Written from include/bg_window.h and its callers, and checked against the
 * original's results. Every change goes to two places: the scene
 * (game_scene.h), and the DS registers and video memory the DS renderer reads.
 * The second goes when the first is what is drawn.
 */
#include "bg_window.h"

#include <nitro.h>

#include "constants/graphics.h"

#include "game_scene.h"
#include "gx_layers.h"
#include "heap.h"
#include "math_util.h"
#include "own_unpack.h"

#define FIRST_SUB_LAYER BG_LAYER_SUB_0
#define NO_LAYER 0xFF

#define KEEP_PALETTE TILEMAP_FILL_VAL_KEEP_PALETTE
#define WITH_PALETTE TILEMAP_FILL_VAL_INCLUDES_PALETTE

/* ---- where a layer lives ------------------------------------------- */

static enum own_screen_id ScreenOf(u8 bgLayer)
{
    return bgLayer < FIRST_SUB_LAYER ? OWN_SCREEN_MAIN : OWN_SCREEN_SUB;
}

static struct own_layer *SceneLayer(u8 bgLayer)
{
    return &game_scene()->screens[ScreenOf(bgLayer)].layers[bgLayer % OWN_LAYERS];
}

static u32 Registers(u8 bgLayer)
{
    return ScreenOf(bgLayer) == OWN_SCREEN_MAIN ? 0x04000000 : 0x04001000;
}

static vu16 *Control(u8 bgLayer)
{
    return (vu16 *)(Registers(bgLayer) + 0x008 + bgLayer % OWN_LAYERS * 2);
}

static BOOL IsAffine(const Background *bg)
{
    return bg->type != BG_TYPE_STATIC;
}

static BOOL IsDeep(const Background *bg)
{
    return bg->colorMode == BG_COLOR_MODE_8BPP;
}

/* A plain affine map's cells are a byte each. */
static BOOL HasByteCells(const Background *bg)
{
    return bg->type == BG_TYPE_AFFINE;
}

static int Columns(u8 screenSize)
{
    switch (screenSize) {
    case BG_SCREEN_SIZE_128x128:
        return 16;
    case BG_SCREEN_SIZE_256x256:
    case BG_SCREEN_SIZE_256x512:
        return 32;
    case BG_SCREEN_SIZE_512x256:
    case BG_SCREEN_SIZE_512x512:
        return 64;
    case BG_SCREEN_SIZE_1024x1024:
        return 128;
    }
    return 0;
}

static int Rows(u8 screenSize)
{
    switch (screenSize) {
    case BG_SCREEN_SIZE_128x128:
        return 16;
    case BG_SCREEN_SIZE_256x256:
    case BG_SCREEN_SIZE_512x256:
        return 32;
    case BG_SCREEN_SIZE_256x512:
    case BG_SCREEN_SIZE_512x512:
        return 64;
    case BG_SCREEN_SIZE_1024x1024:
        return 128;
    }
    return 0;
}

static u32 CellIndex(const Background *bg, int x, int y)
{
    int cols = Columns(bg->screenSize);

    return IsAffine(bg) ? y * cols + x : own_block_index(cols, x, y);
}

/* ---- telling the scene and the DS ---------------------------------- */

/* The scene's half of the control register just written. */
static void ShowControl(const BgConfig *bgConfig, u8 bgLayer)
{
    static const u8 TEXT_COLS[] = { 32, 64, 32, 64 }, TEXT_ROWS[] = { 32, 32, 64, 64 };
    const Background *bg = &bgConfig->bgs[bgLayer];
    u16 control = *Control(bgLayer);
    int size = control >> 14;
    struct game_layer shape = { 0 };
    struct own_layer *l = SceneLayer(bgLayer);

    shape.kind = !IsAffine(bg) ? GAME_MAP_BLOCKS : HasByteCells(bg) ? GAME_MAP_BYTES : GAME_MAP_ROWS;
    shape.cols = IsAffine(bg) ? 16 << size : TEXT_COLS[size];
    shape.rows = IsAffine(bg) ? 16 << size : TEXT_ROWS[size];
    shape.deep = IsAffine(bg) || (control & 0x80);
    shape.tiles = control >> 2 & 15;
    shape.map = control >> 8 & 31;
    shape.colors = bgLayer % OWN_LAYERS + (!IsAffine(bg) && bgLayer % OWN_LAYERS < 2 && (control & 0x2000) ? 2 : 0);
    game_scene_layer(ScreenOf(bgLayer), bgLayer % OWN_LAYERS, &shape);

    l->priority = control & 3;
    l->wraps = !IsAffine(bg) || (control & 0x2000);
    l->transform = IsAffine(bg) ? game_scene_transform(ScreenOf(bgLayer), bgLayer % OWN_LAYERS) : NULL;
}

static void SetControl(BgConfig *bgConfig, u8 bgLayer, u8 screenSize, u8 colorMode, u8 screenBase, u8 charBase, u8 extra)
{
    const Background *bg = &bgConfig->bgs[bgLayer];
    u16 kept = *Control(bgLayer) & 0x43; /* priority and mosaic */
    u16 control = screenSize << 14 | extra << 13 | screenBase << 8 | charBase << 2;

    if (!IsAffine(bg)) {
        control |= colorMode << 7;
    }
    *Control(bgLayer) = control | kept;
    ShowControl(bgConfig, bgLayer);
}

static void ShowOffset(const Background *bg, u8 bgLayer)
{
    game_scene_scroll(ScreenOf(bgLayer), bgLayer % OWN_LAYERS, bg->xOffset, bg->yOffset);
    *(vu32 *)(Registers(bgLayer) + 0x010 + bgLayer % OWN_LAYERS * 4)
        = (bg->xOffset & 511) | (bg->yOffset & 511) << 16;
}

static void ShowTransform(const Background *bg, u8 bgLayer, const MtxFx22 *mtx, int centerX, int centerY)
{
    if (bgLayer % OWN_LAYERS < 2) {
        return;
    }
    game_scene_turn(ScreenOf(bgLayer), bgLayer % OWN_LAYERS, mtx, centerX, centerY, bg->xOffset, bg->yOffset);
    G2x_SetBGyAffine_(Registers(bgLayer) + 0x020 + (bgLayer % OWN_LAYERS - 2) * 0x10, mtx, centerX, centerY, bg->xOffset,
        bg->yOffset);
}

static void LoadMap(u8 bgLayer, const void *src, u32 offset, u32 size)
{
    static void (*const LOAD[BG_LAYER_MAX])(const void *, u32, u32) = {
        GX_LoadBG0Scr, GX_LoadBG1Scr, GX_LoadBG2Scr, GX_LoadBG3Scr,
        GXS_LoadBG0Scr, GXS_LoadBG1Scr, GXS_LoadBG2Scr, GXS_LoadBG3Scr
    };

    LOAD[bgLayer](src, offset, size);
}

static void LoadTiles(u8 bgLayer, const void *src, u32 offset, u32 size)
{
    static void (*const LOAD[BG_LAYER_MAX])(const void *, u32, u32) = {
        GX_LoadBG0Char, GX_LoadBG1Char, GX_LoadBG2Char, GX_LoadBG3Char,
        GXS_LoadBG0Char, GXS_LoadBG1Char, GXS_LoadBG2Char, GXS_LoadBG3Char
    };

    LOAD[bgLayer](src, offset, size);
}

/* ---- setting up ---------------------------------------------------- */

BgConfig *BgConfig_New(enum HeapID heapID)
{
    BgConfig *bgConfig = Heap_Alloc(heapID, sizeof(BgConfig));

    memset(bgConfig, 0, sizeof(*bgConfig));
    bgConfig->heapID = heapID;
    return bgConfig;
}

enum HeapID BgConfig_GetHeapID(BgConfig *bgConfig)
{
    return bgConfig->heapID;
}

void SetScreenGraphicsModes(const GraphicsModes *graphicsModes, u8 screen)
{
    if (screen == DS_SCREEN_MAIN) {
        GX_SetGraphicsMode(graphicsModes->displayMode, graphicsModes->mainBgMode, graphicsModes->bg0As2DOr3D);
        GXLayers_DisableEngineALayers();
    } else {
        GXS_SetGraphicsMode(graphicsModes->subBgMode);
        GXLayers_DisableEngineBLayers();
    }
}

void SetAllGraphicsModes(const GraphicsModes *graphicsModes)
{
    SetScreenGraphicsModes(graphicsModes, DS_SCREEN_MAIN);
    SetScreenGraphicsModes(graphicsModes, DS_SCREEN_SUB);
}

/* The DS's number for a size. */
static u8 HardwareSize(u8 screenSize, BOOL affine)
{
    static const u8 TEXT[] = { 0, 0, 2, 1, 3, 0 }, AFFINE[] = { 0, 1, 0, 0, 2, 3 };

    return (affine ? AFFINE : TEXT)[screenSize];
}

void Bg_InitFromTemplate(BgConfig *bgConfig, u8 bgLayer, const BgTemplate *bgTemplate, u8 bgType)
{
    Background *bg = &bgConfig->bgs[bgLayer];
    BOOL affine = bgType != BG_TYPE_STATIC;

    Bg_ToggleLayer(bgLayer, TRUE);

    *bg = (Background) {
        .type = bgType, .screenSize = bgTemplate->screenSize, .colorMode = bgTemplate->colorMode,
        .tileSize = !affine && bgTemplate->colorMode == BG_COLOR_MODE_4BPP ? 32 : 64,
        .xScale = FX32_ONE, .yScale = FX32_ONE
    };
    SetControl(bgConfig, bgLayer, HardwareSize(bgTemplate->screenSize, affine), bgTemplate->colorMode,
        bgTemplate->screenBase, bgTemplate->charBase,
        affine ? bgTemplate->areaOver : bgLayer % OWN_LAYERS < 2 ? bgTemplate->bgExtPltt : 0);
    Bg_SetPriority(bgLayer, bgTemplate->priority);
    game_scene_mosaic(ScreenOf(bgLayer), bgLayer % OWN_LAYERS, bgTemplate->mosaic);
    if (bgTemplate->mosaic) {
        *Control(bgLayer) |= 0x40;
    } else {
        *Control(bgLayer) &= ~0x40;
    }

    if (bgTemplate->bufferSize != 0) {
        bg->tilemapBuffer = Heap_Alloc(bgConfig->heapID, bgTemplate->bufferSize);
        MI_CpuClear16(bg->tilemapBuffer, bgTemplate->bufferSize);
        bg->bufferSize = bgTemplate->bufferSize;
        bg->baseTile = bgTemplate->baseTile;
    }
    bg->xOffset = bgTemplate->x;
    bg->yOffset = bgTemplate->y;
    Bg_SetOffset(bgConfig, bgLayer, BG_OFFSET_UPDATE_SET_X, bgTemplate->x);
}

void Bg_SetControlParam(BgConfig *bgConfig, u8 bgLayer, enum BgControlParam bgControlParam, u8 val)
{
    u16 control = *Control(bgLayer);
    u8 screenSize = control >> 14, screenBase = control >> 8 & 31, charBase = control >> 2 & 15;

    switch (bgControlParam) {
    case BG_CONTROL_PARAM_COLOR_MODE:
        bgConfig->bgs[bgLayer].colorMode = val;
        break;
    case BG_CONTROL_PARAM_SCREEN_BASE:
        screenBase = val;
        break;
    case BG_CONTROL_PARAM_CHAR_BASE:
        charBase = val;
        break;
    case BG_CONTROL_PARAM_SCREEN_SIZE:
        break; /* the original left it as it was, and nothing asks */
    }
    SetControl(bgConfig, bgLayer, screenSize, bgConfig->bgs[bgLayer].colorMode, screenBase, charBase, control >> 13 & 1);
}

void Bg_FreeTilemapBuffer(BgConfig *bgConfig, u8 bgLayer)
{
    Background *bg = &bgConfig->bgs[bgLayer];

    if (bg->tilemapBuffer != NULL) {
        Heap_Free(bg->tilemapBuffer);
        bg->tilemapBuffer = NULL;
    }
}

void Bg_SetPriority(u8 bgLayer, u8 priority)
{
    *Control(bgLayer) = (*Control(bgLayer) & ~3) | priority;
    SceneLayer(bgLayer)->priority = priority;
}

void Bg_ToggleLayer(u8 bgLayer, u8 enable)
{
    if (ScreenOf(bgLayer) == OWN_SCREEN_MAIN) {
        GXLayers_EngineAToggleLayers(1 << bgLayer, enable);
    } else {
        GXLayers_EngineBToggleLayers(1 << bgLayer % OWN_LAYERS, enable);
    }
}

/* ---- moving a layer ------------------------------------------------- */

static void UpdateOffset(Background *bg, u8 op, int val)
{
    switch (op) {
    case BG_OFFSET_UPDATE_SET_X:
        bg->xOffset = val;
        break;
    case BG_OFFSET_UPDATE_ADD_X:
        bg->xOffset += val;
        break;
    case BG_OFFSET_UPDATE_SUB_X:
        bg->xOffset -= val;
        break;
    case BG_OFFSET_UPDATE_SET_Y:
        bg->yOffset = val;
        break;
    case BG_OFFSET_UPDATE_ADD_Y:
        bg->yOffset += val;
        break;
    case BG_OFFSET_UPDATE_SUB_Y:
        bg->yOffset -= val;
        break;
    }
}

static void PlaceLayer(const Background *bg, u8 bgLayer, const MtxFx22 *mtx, int centerX, int centerY)
{
    if (IsAffine(bg)) {
        ShowTransform(bg, bgLayer, mtx, centerX, centerY);
    } else {
        ShowOffset(bg, bgLayer);
    }
}

void Bg_SetOffset(BgConfig *bgConfig, u8 bgLayer, u8 bgOffsetUpdateOp, int val)
{
    static const MtxFx22 PLAIN = { FX32_ONE, 0, 0, FX32_ONE };

    UpdateOffset(&bgConfig->bgs[bgLayer], bgOffsetUpdateOp, val);
    PlaceLayer(&bgConfig->bgs[bgLayer], bgLayer, &PLAIN, 0, 0);
}

int Bg_GetXOffset(BgConfig *bgConfig, enum BgLayer bgLayer)
{
    return bgConfig->bgs[bgLayer].xOffset;
}

int Bg_GetYOffset(BgConfig *bgConfig, enum BgLayer bgLayer)
{
    return bgConfig->bgs[bgLayer].yOffset;
}

int Bg_GetXOffset2(BgConfig *bgConfig, u8 bgLayer)
{
    return bgConfig->bgs[bgLayer].xOffset;
}

void Bg_SetAffineParams(BgConfig *bgConfig, u8 bgLayer, const MtxFx22 *mtx, int centerX, int centerY)
{
    ShowTransform(&bgConfig->bgs[bgLayer], bgLayer, mtx, centerX, centerY);
}

u16 Bg_GetRotation(BgConfig *bgConfig, u8 bgLayer)
{
    return bgConfig->bgs[bgLayer].rotation;
}

u8 Bg_GetPriority(BgConfig *bgConfig, u8 bgLayer)
{
    return *Control(bgLayer) & 3;
}

/* ---- changes that wait for the end of the frame --------------------- */

void Bg_ScheduleTilemapTransfer(BgConfig *bgConfig, u8 bgLayer)
{
    bgConfig->bufferTransferScheduled |= 1 << bgLayer;
}

void Bg_ScheduleScroll(BgConfig *bgConfig, u8 bgLayer, u8 bgOffsetUpdateOp, int val)
{
    UpdateOffset(&bgConfig->bgs[bgLayer], bgOffsetUpdateOp, val);
    bgConfig->scrollScheduled |= 1 << bgLayer;
}

void Bg_ScheduleAffineRotation(BgConfig *bgConfig, u8 bgLayer, u8 bgAffineUpdateOp, u16 val)
{
    Background *bg = &bgConfig->bgs[bgLayer];

    switch (bgAffineUpdateOp) {
    case BG_AFFINE_UPDATE_SET_ROTATION:
        bg->rotation = val;
        break;
    case BG_AFFINE_UPDATE_ADD_ROTATION:
        bg->rotation += val;
        break;
    case BG_AFFINE_UPDATE_SUB_ROTATION:
        bg->rotation -= val;
        break;
    }
    bgConfig->scrollScheduled |= 1 << bgLayer;
}

void Bg_ScheduleAffineScale(BgConfig *bgConfig, u8 bgLayer, u8 bgAffineUpdateOp, fx32 val)
{
    Background *bg = &bgConfig->bgs[bgLayer];

    switch (bgAffineUpdateOp) {
    case BG_AFFINE_UPDATE_SET_X_SCALE:
        bg->xScale = val;
        break;
    case BG_AFFINE_UPDATE_ADD_X_SCALE:
        bg->xScale += val;
        break;
    case BG_AFFINE_UPDATE_SUB_X_SCALE:
        bg->xScale -= val;
        break;
    case BG_AFFINE_UPDATE_SET_Y_SCALE:
        bg->yScale = val;
        break;
    case BG_AFFINE_UPDATE_ADD_Y_SCALE:
        bg->yScale += val;
        break;
    case BG_AFFINE_UPDATE_SUB_Y_SCALE:
        bg->yScale -= val;
        break;
    }
    bgConfig->scrollScheduled |= 1 << bgLayer;
}

void Bg_ScheduleAffineRotationCenter(BgConfig *bgConfig, u8 bgLayer, u8 bgAffineUpdateOp, int val)
{
    Background *bg = &bgConfig->bgs[bgLayer];

    switch (bgAffineUpdateOp) {
    case BG_AFFINE_UPDATE_SET_X_CENTER:
        bg->xCenter = val;
        break;
    case BG_AFFINE_UPDATE_ADD_X_CENTER:
        bg->xCenter += val;
        break;
    case BG_AFFINE_UPDATE_SUB_X_CENTER:
        bg->xCenter -= val;
        break;
    case BG_AFFINE_UPDATE_SET_Y_CENTER:
        bg->yCenter = val;
        break;
    case BG_AFFINE_UPDATE_ADD_Y_CENTER:
        bg->yCenter += val;
        break;
    case BG_AFFINE_UPDATE_SUB_Y_CENTER:
        bg->yCenter -= val;
        break;
    }
    bgConfig->scrollScheduled |= 1 << bgLayer;
}

void Bg_RunScheduledUpdates(BgConfig *bgConfig)
{
    for (int i = 0; i < BG_LAYER_MAX; i++) {
        const Background *bg = &bgConfig->bgs[i];

        if (bgConfig->scrollScheduled & 1 << i) {
            MtxFx22 mtx;

            if (IsAffine(bg)) {
                CreateAffineTransformationMatrix(&mtx, bg->rotation, bg->xScale, bg->yScale, AFFINE_MODE_MAX_360);
            }
            PlaceLayer(bg, i, &mtx, bg->xCenter, bg->yCenter);
        }
        if (bgConfig->bufferTransferScheduled & 1 << i) {
            Bg_CopyTilemapBufferToVRAM(bgConfig, i);
        }
    }
    bgConfig->scrollScheduled = 0;
    bgConfig->bufferTransferScheduled = 0;
}

/* ---- tiles and colours ---------------------------------------------- */

/* A size of 0 means the data is compressed and knows its own. */
static void LoadMaybePacked(BgConfig *bgConfig, u8 bgLayer, const void *src, u32 size, u32 offset,
    void (*load)(u8, const void *, u32, u32))
{
    if (src == NULL && size == 0) {
        return; /* a layer already taken down */
    }
    if (size == 0) {
        u32 unpackedSize = MI_GetUncompressedSize(src);
        void *unpacked = Heap_AllocAtEnd(bgConfig->heapID, unpackedSize);

        MI_UncompressLZ8(src, unpacked);
        load(bgLayer, unpacked, offset, unpackedSize);
        Heap_FreeExplicit(bgConfig->heapID, unpacked);
    } else {
        load(bgLayer, src, offset, size);
    }
}

/* Counted by the layer's colours, not its tileSize: the two part ways on an
 * affine layer that asks for 16 colours. */
void Bg_LoadTiles(BgConfig *bgConfig, u8 bgLayer, void *src, u32 size, u32 tileStart)
{
    LoadMaybePacked(bgConfig, bgLayer, src, size, tileStart * (IsDeep(&bgConfig->bgs[bgLayer]) ? 64 : 32), LoadTiles);
}

void Bg_LoadTilesToVRAM(BgConfig *bgConfig, u8 bgLayer, void *src, u32 size, u32 offset)
{
    LoadMaybePacked(bgConfig, bgLayer, src, size, offset, LoadTiles);
}

static void FillTiles(u8 bgLayer, u32 word, u32 size, u32 offset, enum HeapID heapID)
{
    u32 *buffer = Heap_AllocAtEnd(heapID, size);

    MI_CpuFillFast(buffer, word, size);
    LoadTiles(bgLayer, buffer, offset, size);
    Heap_FreeExplicit(heapID, buffer);
}

void Bg_ClearTilesRange(u8 bgLayer, u32 size, u32 offset, enum HeapID heapID)
{
    FillTiles(bgLayer, 0, size, offset, heapID);
}

void Bg_FillTilesRange(BgConfig *bgConfig, u32 bgLayer, u32 fillVal, u32 numTiles, u32 offset)
{
    u32 tileSize = bgConfig->bgs[bgLayer].tileSize;

    if (tileSize == 32) {
        fillVal |= fillVal << 4;
    }
    fillVal |= fillVal << 8;
    fillVal |= fillVal << 16;
    FillTiles(bgLayer, fillVal, numTiles * tileSize, offset * tileSize, bgConfig->heapID);
}

void Bg_LoadPalette(u8 bgLayer, void *src, u16 size, u16 offset)
{
    if (ScreenOf(bgLayer) == OWN_SCREEN_MAIN) {
        GX_LoadBGPltt(src, offset, size);
    } else {
        GXS_LoadBGPltt(src, offset, size);
    }
}

/* The colour behind every layer. */
void Bg_MaskPalette(u8 bgLayer, u16 mask)
{
    Bg_LoadPalette(bgLayer, &mask, sizeof(mask), 0);
}

void *Bg_GetCharPtr(u8 bgLayer)
{
    static void *(*const GET[BG_LAYER_MAX])(void) = {
        G2_GetBG0CharPtr, G2_GetBG1CharPtr, G2_GetBG2CharPtr, G2_GetBG3CharPtr,
        G2S_GetBG0CharPtr, G2S_GetBG1CharPtr, G2S_GetBG2CharPtr, G2S_GetBG3CharPtr
    };

    return bgLayer < BG_LAYER_MAX ? GET[bgLayer]() : NULL;
}

/* ---- tilemaps -------------------------------------------------------- */

void *Bg_GetTilemapBuffer(BgConfig *bgConfig, u8 bgLayer)
{
    return bgConfig->bgs[bgLayer].tilemapBuffer;
}

void Bg_CopyTilemapBufferToVRAM(BgConfig *bgConfig, u8 bgLayer)
{
    const Background *bg = &bgConfig->bgs[bgLayer];

    Bg_CopyTilemapBufferRangeToVRAM(bgConfig, bgLayer, bg->tilemapBuffer, bg->bufferSize, bg->baseTile);
}

void Bg_CopyTilemapBufferRangeToVRAM(BgConfig *bgConfig, u8 bgLayer, void *src, u32 size, u32 offset)
{
    const Background *bg = &bgConfig->bgs[bgLayer];

    /* A compressed map is the whole of it, and the layer keeps it. */
    if (size == 0 && bg->tilemapBuffer != NULL) {
        MI_UncompressLZ8(src, bg->tilemapBuffer);
        LoadMap(bgLayer, bg->tilemapBuffer, bg->baseTile * 2, bg->bufferSize);
        return;
    }
    LoadMaybePacked(bgConfig, bgLayer, src, size, offset * 2, LoadMap);
}

void Bg_LoadTilemapBuffer(BgConfig *bgConfig, u8 bgLayer, void *src, u32 size)
{
    void *buffer = bgConfig->bgs[bgLayer].tilemapBuffer;

    if (size == 0) {
        MI_UncompressLZ8(src, buffer);
    } else {
        MI_CpuCopy8(src, buffer, size);
    }
}

/* A source map: cells of the layer's own kind, `width` of them to a row, or in
 * the DS's blocks when it is larger than one block. */
struct cells {
    const void *cells;
    int width, height;
    BOOL blocks;
};

static u32 SourceIndex(const struct cells *src, int x, int y)
{
    return src->blocks ? own_block_index(src->width, x, y) : y * src->width + x;
}

static void CopyCells(Background *bg, int destX, int destY, int width, int height, const struct cells *src, int srcX,
    int srcY)
{
    int cols = Columns(bg->screenSize), rows = Rows(bg->screenSize);

    if (bg->tilemapBuffer == NULL) {
        return;
    }
    for (int y = 0; y < height && destY + y < rows && srcY + y < src->height; y++) {
        for (int x = 0; x < width && destX + x < cols && srcX + x < src->width; x++) {
            u32 to = CellIndex(bg, destX + x, destY + y), from = SourceIndex(src, srcX + x, srcY + y);

            if (HasByteCells(bg)) {
                ((u8 *)bg->tilemapBuffer)[to] = ((const u8 *)src->cells)[from];
            } else {
                ((u16 *)bg->tilemapBuffer)[to] = ((const u16 *)src->cells)[from];
            }
        }
    }
}

void Bg_LoadToTilemapRect(BgConfig *bgConfig, u8 bgLayer, const void *src, u8 destX, u8 destY, u8 destWidth, u8 destHeight)
{
    Bg_CopyToTilemapRect(bgConfig, bgLayer, destX, destY, destWidth, destHeight, src, 0, 0, destWidth, destHeight);
}

void Bg_CopyToTilemapRect(BgConfig *bgConfig, u8 bgLayer, u8 destX, u8 destY, u8 destWidth, u8 destHeight,
    const void *src, u8 srcX, u8 srcY, u8 srcWidth, u8 srcHeight)
{
    struct cells from = { src, srcWidth, srcHeight, FALSE };

    CopyCells(&bgConfig->bgs[bgLayer], destX, destY, destWidth, destHeight, &from, srcX, srcY);
}

void Bg_CopyRectToTilemapRect(BgConfig *bgConfig, u8 bgLayer, u8 destX, u8 destY, u8 destWidth, u8 destHeight,
    const void *src, u8 srcX, u8 srcY, u8 srcWidth, u8 srcHeight)
{
    struct cells from = { src, srcWidth, srcHeight, TRUE };

    CopyCells(&bgConfig->bgs[bgLayer], destX, destY, destWidth, destHeight, &from, srcX, srcY);
}

/* `palette` also takes KEEP_PALETTE and WITH_PALETTE. */
void Bg_FillTilemapRect(BgConfig *bgConfig, u8 bgLayer, u16 fillVal, u8 x, u8 y, u8 width, u8 height, u8 palette)
{
    const Background *bg = &bgConfig->bgs[bgLayer];
    int cols = Columns(bg->screenSize), rows = Rows(bg->screenSize);

    if (bg->tilemapBuffer == NULL) {
        return;
    }
    for (int row = y; row < y + height && row < rows; row++) {
        for (int col = x; col < x + width && col < cols; col++) {
            u32 at = CellIndex(bg, col, row);

            if (HasByteCells(bg)) {
                ((u8 *)bg->tilemapBuffer)[at] = fillVal;
            } else {
                u16 *cell = &((u16 *)bg->tilemapBuffer)[at];

                *cell = palette == KEEP_PALETTE ? (*cell & 0xF000) + fillVal
                    : palette == WITH_PALETTE   ? fillVal
                                                : (palette << 12) + fillVal;
            }
        }
    }
}

void Bg_ChangeTilemapRectPalette(BgConfig *bgConfig, u8 bgLayer, u8 x, u8 y, u8 width, u8 height, u8 palette)
{
    const Background *bg = &bgConfig->bgs[bgLayer];
    int cols = Columns(bg->screenSize), rows = Rows(bg->screenSize);

    if (bg->tilemapBuffer == NULL) {
        return;
    }
    for (int row = y; row < y + height && row < rows; row++) {
        for (int col = x; col < x + width && col < cols; col++) {
            u16 *cell = &((u16 *)bg->tilemapBuffer)[CellIndex(bg, col, row)];

            *cell = (*cell & 0x0FFF) | palette << 12;
        }
    }
}

void Bg_ScheduleFillTilemap(BgConfig *bgConfig, u8 bgLayer, u16 fillVal)
{
    const Background *bg = &bgConfig->bgs[bgLayer];

    if (bg->tilemapBuffer != NULL) {
        MI_CpuFill16(bg->tilemapBuffer, fillVal, bg->bufferSize);
        Bg_ScheduleTilemapTransfer(bgConfig, bgLayer);
    }
}

void Bg_FillTilemap(BgConfig *bgConfig, u8 bgLayer, u16 fillVal)
{
    const Background *bg = &bgConfig->bgs[bgLayer];

    if (bg->tilemapBuffer != NULL) {
        MI_CpuFill16(bg->tilemapBuffer, fillVal, bg->bufferSize);
        Bg_CopyTilemapBufferToVRAM(bgConfig, bgLayer);
    }
}

void Bg_ClearTilemap(BgConfig *bgConfig, u8 bgLayer)
{
    Bg_FillTilemap(bgConfig, bgLayer, 0);
}

static BOOL ColorIsAmong(u8 color, BOOL deep, const u16 *colors)
{
    if (!deep) {
        return (*colors >> color & 1) != 0;
    }
    while (*colors != 0xFFFF) {
        if (*colors++ == color) {
            return TRUE;
        }
    }
    return FALSE;
}

/*
 * Is the layer's pixel under a point of the screen, before any scrolling, one
 * of these colours? A 16-colour layer gives a bit for each; a 256-colour one
 * lists them, up to 0xFFFF. (The original never got past the first of a list,
 * and hung if that was not the pixel's.)
 */
u8 Bg_DoesPixelAtXYMatchVal(BgConfig *bgConfig, u8 bgLayer, u16 x, u16 y, u16 *src)
{
    const Background *bg = &bgConfig->bgs[bgLayer];
    const u8 *tiles = Bg_GetCharPtr(bgLayer);
    u8 pixels[OWN_TILE_BYTES];
    struct own_cell cell = { 0 };
    u32 at;
    int px = x & 7, py = y & 7;

    if (bg->tilemapBuffer == NULL) {
        return FALSE;
    }
    at = CellIndex(bg, x / 8, y / 8);
    if (HasByteCells(bg)) {
        cell.tile = ((const u8 *)bg->tilemapBuffer)[at];
    } else {
        cell = own_unpack_cell(((const u16 *)bg->tilemapBuffer)[at]);
    }
    own_unpack_tile(tiles + cell.tile * (IsDeep(bg) ? 64 : 32), IsDeep(bg), pixels);
    px = cell.flip_x ? 7 - px : px;
    py = cell.flip_y ? 7 - py : py;
    return ColorIsAmong(pixels[py * 8 + px], IsDeep(bg), src);
}

/* ---- windows ---------------------------------------------------------- */

Window *Window_New(enum HeapID heapID, u8 numWindows)
{
    Window *windows = Heap_Alloc(heapID, numWindows * sizeof(Window));

    for (int i = 0; i < numWindows; i++) {
        Window_Init(&windows[i]);
    }
    return windows;
}

void Window_Init(Window *window)
{
    *window = (Window) { .bgLayer = NO_LAYER };
}

u8 Window_IsInUse(Window *window)
{
    return window->bgConfig != NULL && window->bgLayer != NO_LAYER && window->pixels != NULL;
}

void Window_Add(BgConfig *bgConfig, Window *window, u8 bgLayer, u8 tilemapLeft, u8 tilemapTop, u8 width, u8 height,
    u8 palette, u16 baseTile)
{
    const Background *bg = &bgConfig->bgs[bgLayer];
    void *pixels;

    if (bg->tilemapBuffer == NULL) {
        return;
    }
    pixels = Heap_Alloc(bgConfig->heapID, width * height * bg->tileSize);
    if (pixels == NULL) {
        return;
    }
    window->bgConfig = bgConfig;
    window->bgLayer = bgLayer;
    window->tilemapLeft = tilemapLeft;
    window->tilemapTop = tilemapTop;
    window->width = width;
    window->height = height;
    window->palette = palette;
    window->baseTile = baseTile;
    window->pixels = pixels;
    window->colorMode = bg->colorMode;
}

/* Text for a sprite rather than a layer: pixels, 4 bits each, with nowhere of
 * their own on the screen. */
void Window_AddToTopLeftCorner(BgConfig *bgConfig, Window *window, u8 width, u8 height, u16 baseTile, u8 fillVal)
{
    u32 size = width * height * 32;
    void *pixels = Heap_Alloc(bgConfig->heapID, size);

    if (pixels == NULL) {
        return;
    }
    MI_CpuFill8(pixels, PIXEL_FILL(fillVal), size);
    window->bgConfig = bgConfig;
    window->width = width;
    window->height = height;
    window->baseTile = baseTile;
    window->pixels = pixels;
    window->colorMode = BG_COLOR_MODE_4BPP;
}

void Window_AddFromTemplate(BgConfig *bgConfig, Window *window, const WindowTemplate *template)
{
    Window_Add(bgConfig, window, template->bgLayer, template->tilemapLeft, template->tilemapTop, template->width,
        template->height, template->palette, template->baseTile);
}

void Window_Remove(Window *window)
{
    Heap_Free(window->pixels);
    *window = (Window) { .bgLayer = NO_LAYER, .colorMode = window->colorMode };
}

void Windows_Delete(Window *window, u8 numWindows)
{
    for (int i = 0; i < numWindows; i++) {
        if (Window_IsInUse(&window[i])) {
            Heap_Free(window[i].pixels);
        }
    }
    Heap_Free(window);
}

void Window_LoadTiles(Window *window)
{
    BgConfig *bgConfig = window->bgConfig;

    Bg_LoadTiles(bgConfig, window->bgLayer, window->pixels,
        window->width * window->height * bgConfig->bgs[window->bgLayer].tileSize, window->baseTile);
}

/* Points the map at the window's tiles. */
void Window_PutRectToTilemap(Window *window, u32 width, u32 height)
{
    const Background *bg = &window->bgConfig->bgs[window->bgLayer];
    int cols = Columns(bg->screenSize), rows = Rows(bg->screenSize);

    if (bg->tilemapBuffer == NULL) {
        return;
    }
    for (int y = 0; y < height && window->tilemapTop + y < rows; y++) {
        for (int x = 0; x < width && window->tilemapLeft + x < cols; x++) {
            u32 at = CellIndex(bg, window->tilemapLeft + x, window->tilemapTop + y);
            u32 tile = window->baseTile + y * width + x;

            if (HasByteCells(bg)) {
                ((u8 *)bg->tilemapBuffer)[at] = tile;
            } else {
                ((u16 *)bg->tilemapBuffer)[at] = tile | window->palette << 12;
            }
        }
    }
}

void Window_PutToTilemap(Window *window)
{
    Window_PutRectToTilemap(window, window->width, window->height);
}

void Window_ClearTilemap(Window *window)
{
    Bg_FillTilemapRect(window->bgConfig, window->bgLayer, 0, window->tilemapLeft, window->tilemapTop, window->width,
        window->height, WITH_PALETTE);
}

void Window_CopyToVRAM(Window *window)
{
    Window_PutToTilemap(window);
    Window_LoadTiles(window);
    Bg_CopyTilemapBufferToVRAM(window->bgConfig, window->bgLayer);
}

void Window_ScheduleCopyToVRAM(Window *window)
{
    Window_PutToTilemap(window);
    Bg_ScheduleTilemapTransfer(window->bgConfig, window->bgLayer);
    Window_LoadTiles(window);
}

void Window_ClearAndCopyToVRAM(Window *window)
{
    Window_ClearTilemap(window);
    Bg_CopyTilemapBufferToVRAM(window->bgConfig, window->bgLayer);
}

void Window_ClearAndScheduleCopyToVRAM(Window *window)
{
    Window_ClearTilemap(window);
    Bg_ScheduleTilemapTransfer(window->bgConfig, window->bgLayer);
}

BgConfig *Window_GetBgConfig(Window *window)
{
    return window->bgConfig;
}

u8 Window_GetBgLayer(Window *window)
{
    return window->bgLayer;
}

u8 Window_GetWidth(Window *window)
{
    return window->width;
}

u8 Window_GetHeight(Window *window)
{
    return window->height;
}

u8 Window_GetXPos(Window *window)
{
    return window->tilemapLeft;
}

u8 Window_GetYPos(Window *window)
{
    return window->tilemapTop;
}

u16 Window_GetBaseTile(Window *window)
{
    return window->baseTile;
}

void Window_SetXPos(Window *window, u8 x)
{
    window->tilemapLeft = x;
}

void Window_SetYPos(Window *window, u8 y)
{
    window->tilemapTop = y;
}

void Window_SetPalette(Window *window, u8 palette)
{
    window->palette = palette;
}
