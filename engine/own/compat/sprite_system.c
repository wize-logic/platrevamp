/*
 * sprite_system.c -- sprites for a whole screen: their files, their room on the
 * display and the sprites themselves, under one roof.
 *
 * Replaces the decompilation's src/sprite_system.c (engine/own/replaced.txt).
 * Written from include/sprite_system.h and its callers, and checked against the
 * original's results.
 */
#include "sprite_system.h"

#include <nitro.h>
#include <nnsys.h>
#include <string.h>

#include "cell_transfer.h"
#include "char_transfer.h"
#include "heap.h"
#include "palette.h"
#include "pltt_transfer.h"
#include "render_oam.h"
#include "sprite.h"
#include "sprite_resource.h"
#include "sprite_transfer.h"
#include "sprite_util.h"
#include "system.h"

#define CELL_TRANSFERS 32
#define SUBSCREEN_Y FX32_CONST(HW_LCD_HEIGHT)
#define PALETTE_COLORS 16
#define PALETTE_BYTES 0x20

/* ---- the system ---------------------------------------------------------- */

SpriteSystem *SpriteSystem_Alloc(enum HeapID heapID)
{
    SpriteSystem *system = Heap_Alloc(heapID, sizeof(*system));

    memset(system, 0, sizeof(*system));
    system->heapID = heapID;
    system->inUse = TRUE;
    return system;
}

BOOL SpriteSystem_Init(SpriteSystem *system, const RenderOamTemplate *oam, const CharTransferTemplateWithModes *tiles,
    int plttCapacity)
{
    const CharTransferTemplate room = { tiles->maxTasks, tiles->sizeMain, tiles->sizeSub, system->heapID };

    CharTransfer_InitWithVramModes(&room, tiles->modeMain, tiles->modeSub);
    PlttTransfer_Init(plttCapacity, system->heapID);
    NNS_G2dInitOamManagerModule();
    RenderOam_Init(oam->mainOamStart, oam->mainOamCount, oam->mainAffineOamStart, oam->mainAffineOamCount,
        oam->subOamStart, oam->subOamCount, oam->subAffineOamStart, oam->subAffineOamCount, system->heapID);
    system->cellTransferStates = CellTransfer_New(CELL_TRANSFERS, system->heapID);
    CharTransfer_ClearBuffers();
    PlttTransfer_Clear();
    return TRUE;
}

G2dRenderer *SpriteSystem_GetRenderer(SpriteSystem *system)
{
    return &system->renderer;
}

void SpriteSystem_TransferOam(void)
{
    RenderOam_Transfer();
}

void SpriteSystem_UpdateTransfer(void)
{
    CellTransfer_Update();
}

void SpriteSystem_FreeVramTransfers(SpriteSystem *system)
{
    CellTransfer_Free(system->cellTransferStates);
    CharTransfer_Free();
    PlttTransfer_Free();
    RenderOam_Free();
}

void SpriteSystem_Free(SpriteSystem *system)
{
    GF_ASSERT(system->spriteManagerCount == 0);
    SpriteSystem_FreeVramTransfers(system);
    Heap_Free(system);
}

/* ---- a manager of sprites ------------------------------------------------ */

SpriteManager *SpriteManager_New(SpriteSystem *system)
{
    SpriteManager *manager = Heap_Alloc(system->heapID, sizeof(*manager));

    memset(manager, 0, sizeof(*manager));
    system->spriteManagerCount++;
    return manager;
}

BOOL SpriteSystem_InitSprites(SpriteSystem *system, SpriteManager *manager, int maxSprites)
{
    manager->sprites = SpriteList_InitRendering(maxSprites, &system->renderer, system->heapID);
    return TRUE;
}

SpriteList *SpriteManager_GetSpriteList(SpriteManager *manager)
{
    return manager->sprites;
}

void SpriteSystem_DrawSprites(SpriteManager *manager)
{
    SpriteList_Update(manager->sprites);
}

static void AddType(SpriteSystem *system, SpriteManager *manager, int type, int capacity)
{
    manager->ownedResources[type] = SpriteResourceCollection_New(capacity, type, system->heapID);
    manager->unownedResources[type] = SpriteResourceList_New(capacity, system->heapID);
    manager->loadedResourceCount[type] = 0;
}

BOOL SpriteSystem_InitManagerWithCapacities(SpriteSystem *system, SpriteManager *manager,
    const SpriteResourceCapacities *capacities)
{
    const BOOL multi = capacities->asStruct.mcellCapacity != 0 && capacities->asStruct.manimCapacity != 0;

    manager->numResourceTypes = multi ? SPRITE_RESOURCE_MAX : MAX_SPRITE_RESOURCE_GEN4;
    for (int i = 0; i < manager->numResourceTypes; i++) {
        AddType(system, manager, i, capacities->asArray[i]);
    }
    return TRUE;
}

/* The screens that keep their lists of files in files: one for each type, and
 * one of which sprite is made of what. */
BOOL SpriteSystem_LoadResourceDataFromFilepaths(SpriteSystem *system, SpriteManager *manager,
    const SpriteResourceDataPaths *paths)
{
    const BOOL multi = paths->asStruct.mcellResources != NULL && paths->asStruct.manimResources != NULL;
    void *file;

    manager->numResourceTypes = multi ? SPRITE_RESOURCE_MAX : MAX_SPRITE_RESOURCE_GEN4;
    manager->resourcePaths = Heap_Alloc(system->heapID, manager->numResourceTypes * SpriteResourceTable_Size());
    for (int i = 0; i < manager->numResourceTypes; i++) {
        SpriteResourceTable *table = SpriteResourceTable_GetArrayElement(manager->resourcePaths, i);

        file = ReadFileToHeap(system->heapID, paths->asArray[i]);
        SpriteResourceTable_LoadFromBinary(file, table, system->heapID);
        Heap_Free(file);
    }
    for (int i = 0; i < manager->numResourceTypes; i++) {
        const SpriteResourceTable *table = SpriteResourceTable_GetArrayElement(manager->resourcePaths, i);

        AddType(system, manager, i, SpriteResourceTable_GetCount(table));
        manager->loadedResourceCount[i] = SpriteResourceCollection_Extend(manager->ownedResources[i], table,
            manager->unownedResources[i], system->heapID);
    }
    SpriteTransfer_RequestCharList(manager->unownedResources[SPRITE_RESOURCE_CHAR]);
    SpriteTransfer_RequestPlttWholeRangeList(manager->unownedResources[SPRITE_RESOURCE_PLTT]);

    file = ReadFileToHeap(system->heapID, paths->asStruct.spriteTable);
    manager->resourceHeaders = SpriteResourcesHeaderList_NewFromResdat(file, system->heapID,
        manager->ownedResources[SPRITE_RESOURCE_CHAR], manager->ownedResources[SPRITE_RESOURCE_PLTT],
        manager->ownedResources[SPRITE_RESOURCE_CELL], manager->ownedResources[SPRITE_RESOURCE_ANIM],
        manager->ownedResources[SPRITE_RESOURCE_MULTI_CELL], manager->ownedResources[SPRITE_RESOURCE_MULTI_ANIM]);
    Heap_Free(file);
    return TRUE;
}

void SpriteManager_DeleteAllSprites(SpriteManager *manager)
{
    SpriteList_Delete(manager->sprites);
}

void SpriteManager_FreeResourceHeaders(SpriteManager *manager)
{
    if (manager->resourceHeaders != NULL) {
        SpriteResourcesHeaderList_Free(manager->resourceHeaders);
        manager->resourceHeaders = NULL;
    }
}

void SpriteManager_FreeResources(SpriteManager *manager)
{
    if (manager->resourcePaths != NULL) {
        for (int i = 0; i < manager->numResourceTypes; i++) {
            SpriteResourceTable_Clear(SpriteResourceTable_GetArrayElement(manager->resourcePaths, i));
        }
        Heap_Free(manager->resourcePaths);
        manager->resourcePaths = NULL;
    }
    if (manager->numResourceTypes == 0) {
        return;
    }
    SpriteTransfer_ResetCharTransferList(manager->unownedResources[SPRITE_RESOURCE_CHAR]);
    SpriteTransfer_ResetPlttTransferList(manager->unownedResources[SPRITE_RESOURCE_PLTT]);
    for (int i = 0; i < manager->numResourceTypes; i++) {
        SpriteResourceList_Delete(manager->unownedResources[i]);
        SpriteResourceCollection_Delete(manager->ownedResources[i]);
    }
    manager->numResourceTypes = 0;
}

void SpriteSystem_FreeSpriteManager(SpriteSystem *system, SpriteManager *manager)
{
    system->spriteManagerCount--;
    Heap_Free(manager);
}

void SpriteSystem_DestroySpriteManager(SpriteSystem *system, SpriteManager *manager)
{
    SpriteManager_DeleteAllSprites(manager);
    SpriteManager_FreeResourceHeaders(manager);
    SpriteManager_FreeResources(manager);
    SpriteSystem_FreeSpriteManager(system, manager);
}

void SpriteSystem_FreeResourcesAndManager(SpriteSystem *system, SpriteManager *manager)
{
    SpriteSystem_DestroySpriteManager(system, manager);
}

/* ---- loading a file ------------------------------------------------------ */

static BOOL IsUnused(const SpriteManager *manager, enum SpriteResourceType type, int id)
{
    return SpriteResourceCollection_IsIDUnused(manager->ownedResources[type], id);
}

/* Remembers what has been loaded, for the unloading of all of it. */
static BOOL Keep(SpriteManager *manager, enum SpriteResourceType type, SpriteResource *resource)
{
    SpriteResourceList *list = manager->unownedResources[type];

    for (int i = 0; i < list->capacity; i++) {
        if (list->resources[i] == NULL) {
            list->resources[i] = resource;
            list->count++;
            return TRUE;
        }
    }
    GF_ASSERT(FALSE);
    return FALSE;
}

typedef BOOL (*Request)(const SpriteResource *resource);

static BOOL KeepTiles(SpriteManager *manager, SpriteResource *tiles, Request request)
{
    if (tiles == NULL) {
        GF_ASSERT(FALSE);
        return FALSE;
    }
    request(tiles);
    return Keep(manager, SPRITE_RESOURCE_CHAR, tiles);
}

static BOOL LoadTiles(SpriteSystem *system, SpriteManager *manager, enum NarcID narcID, int member, BOOL compressed,
    enum NNS_G2D_VRAM_TYPE vramType, int id, Request request)
{
    return IsUnused(manager, SPRITE_RESOURCE_CHAR, id)
        && KeepTiles(manager, SpriteResourceCollection_AddTiles(manager->ownedResources[SPRITE_RESOURCE_CHAR], narcID,
            member, compressed, id, vramType, system->heapID), request);
}

static BOOL LoadTilesFrom(SpriteSystem *system, SpriteManager *manager, NARC *narc, int member, BOOL compressed,
    enum NNS_G2D_VRAM_TYPE vramType, int id, Request request)
{
    return IsUnused(manager, SPRITE_RESOURCE_CHAR, id)
        && KeepTiles(manager, SpriteResourceCollection_AddTilesFrom(manager->ownedResources[SPRITE_RESOURCE_CHAR], narc,
            member, compressed, id, vramType, system->heapID), request);
}

BOOL SpriteSystem_LoadCharResObj(SpriteSystem *system, SpriteManager *manager, enum NarcID narcID, int member,
    BOOL compressed, enum NNS_G2D_VRAM_TYPE vramType, int id)
{
    return LoadTiles(system, manager, narcID, member, compressed, vramType, id, SpriteTransfer_RequestCharAtEnd);
}

BOOL SpriteSystem_LoadCharResObjFromOpenNarc(SpriteSystem *system, SpriteManager *manager, NARC *narc, int member,
    BOOL compressed, enum NNS_G2D_VRAM_TYPE vramType, int id)
{
    return LoadTilesFrom(system, manager, narc, member, compressed, vramType, id, SpriteTransfer_RequestCharAtEnd);
}

BOOL SpriteSystem_LoadCharResObjWithHardwareMappingType(SpriteSystem *system, SpriteManager *manager,
    enum NarcID narcID, int member, BOOL compressed, enum NNS_G2D_VRAM_TYPE vramType, int id)
{
    return LoadTiles(system, manager, narcID, member, compressed, vramType, id,
        SpriteTransfer_RequestCharWithHardwareMappingType);
}

BOOL SpriteSystem_LoadCharResObjAtEndWithHardwareMappingType(SpriteSystem *system, SpriteManager *manager,
    enum NarcID narcID, int member, BOOL compressed, enum NNS_G2D_VRAM_TYPE vramType, int id)
{
    return LoadTiles(system, manager, narcID, member, compressed, vramType, id,
        SpriteTransfer_RequestCharAtEndWithHardwareMappingType);
}

BOOL SpriteSystem_LoadCharResObjFromOpenNarcWithHardwareMappingType(SpriteSystem *system, SpriteManager *manager,
    NARC *narc, int member, BOOL compressed, enum NNS_G2D_VRAM_TYPE vramType, int id)
{
    return LoadTilesFrom(system, manager, narc, member, compressed, vramType, id,
        SpriteTransfer_RequestCharAtEndWithHardwareMappingType);
}

/* The number of the display's palette they went to, or -1. */
static s8 KeepColors(SpriteManager *manager, SpriteResource *colors, enum NNS_G2D_VRAM_TYPE vramType)
{
    if (colors == NULL) {
        GF_ASSERT(FALSE);
        return -1;
    }
    GF_ASSERT(SpriteTransfer_RequestPlttFreeSpace(colors));
    Keep(manager, SPRITE_RESOURCE_PLTT, colors);
    return SpriteTransfer_GetPlttOffset(colors, vramType);
}

s8 SpriteSystem_LoadPlttResObj(SpriteSystem *system, SpriteManager *manager, enum NarcID narcID, int member,
    BOOL compressed, int paletteIdx, enum NNS_G2D_VRAM_TYPE vramType, int id)
{
    if (!IsUnused(manager, SPRITE_RESOURCE_PLTT, id)) {
        return -1;
    }
    return KeepColors(manager, SpriteResourceCollection_AddPalette(manager->ownedResources[SPRITE_RESOURCE_PLTT],
        narcID, member, compressed, id, vramType, paletteIdx, system->heapID), vramType);
}

s8 SpriteSystem_LoadPlttResObjFromOpenNarc(SpriteSystem *system, SpriteManager *manager, NARC *narc, int member,
    BOOL compressed, int paletteIdx, enum NNS_G2D_VRAM_TYPE vramType, int id)
{
    if (!IsUnused(manager, SPRITE_RESOURCE_PLTT, id)) {
        return -1;
    }
    return KeepColors(manager, SpriteResourceCollection_AddPaletteFrom(manager->ownedResources[SPRITE_RESOURCE_PLTT],
        narc, member, compressed, id, vramType, paletteIdx, system->heapID), vramType);
}

/* The same, and copies them to where a fade starts from. */
static u8 BufferColors(PaletteData *paletteData, enum PaletteBufferID bufferID, s8 slot, int palettes)
{
    if (slot != -1) {
        PaletteData_LoadBufferFromHardware(paletteData, bufferID, slot * PALETTE_COLORS, palettes * PALETTE_BYTES);
    }
    return slot;
}

u8 SpriteSystem_LoadPaletteBuffer(PaletteData *paletteData, enum PaletteBufferID bufferID, SpriteSystem *system,
    SpriteManager *manager, enum NarcID narcID, int member, BOOL compressed, int paletteIdx,
    enum NNS_G2D_VRAM_TYPE vramType, int id)
{
    return BufferColors(paletteData, bufferID,
        SpriteSystem_LoadPlttResObj(system, manager, narcID, member, compressed, paletteIdx, vramType, id), paletteIdx);
}

u8 SpriteSystem_LoadPaletteBufferFromOpenNarc(PaletteData *paletteData, enum PaletteBufferID bufferID,
    SpriteSystem *system, SpriteManager *manager, NARC *narc, int member, BOOL compressed, int paletteIdx,
    enum NNS_G2D_VRAM_TYPE vramType, int id)
{
    return BufferColors(paletteData, bufferID,
        SpriteSystem_LoadPlttResObjFromOpenNarc(system, manager, narc, member, compressed, paletteIdx, vramType, id),
        paletteIdx);
}

static BOOL LoadPlain(SpriteSystem *system, SpriteManager *manager, enum SpriteResourceType type, enum NarcID narcID,
    int member, BOOL compressed, int id)
{
    return IsUnused(manager, type, id)
        && Keep(manager, type, SpriteResourceCollection_Add(manager->ownedResources[type], narcID, member, compressed,
            id, type, system->heapID));
}

static BOOL LoadPlainFrom(SpriteSystem *system, SpriteManager *manager, enum SpriteResourceType type, NARC *narc,
    int member, BOOL compressed, int id)
{
    return IsUnused(manager, type, id)
        && Keep(manager, type, SpriteResourceCollection_AddFrom(manager->ownedResources[type], narc, member, compressed,
            id, type, system->heapID));
}

BOOL SpriteSystem_LoadCellResObj(SpriteSystem *system, SpriteManager *manager, enum NarcID narcID, int member,
    BOOL compressed, int id)
{
    return LoadPlain(system, manager, SPRITE_RESOURCE_CELL, narcID, member, compressed, id);
}

BOOL SpriteSystem_LoadCellResObjFromOpenNarc(SpriteSystem *system, SpriteManager *manager, NARC *narc, int member,
    BOOL compressed, int id)
{
    return LoadPlainFrom(system, manager, SPRITE_RESOURCE_CELL, narc, member, compressed, id);
}

BOOL SpriteSystem_LoadAnimResObj(SpriteSystem *system, SpriteManager *manager, enum NarcID narcID, int member,
    BOOL compressed, int id)
{
    return LoadPlain(system, manager, SPRITE_RESOURCE_ANIM, narcID, member, compressed, id);
}

BOOL SpriteSystem_LoadAnimResObjFromOpenNarc(SpriteSystem *system, SpriteManager *manager, NARC *narc, int member,
    BOOL compressed, int id)
{
    return LoadPlainFrom(system, manager, SPRITE_RESOURCE_ANIM, narc, member, compressed, id);
}

/* ---- replacing and unloading one ----------------------------------------- */

void SpriteSystem_ReplaceCharResObj(SpriteSystem *system, SpriteManager *manager, enum NarcID narcID, int member,
    BOOL compressed, int id)
{
    SpriteResourceCollection *all = manager->ownedResources[SPRITE_RESOURCE_CHAR];
    SpriteResource *tiles = SpriteResourceCollection_Find(all, id);

    SpriteResourceCollection_ModifyTiles(all, tiles, narcID, member, compressed, system->heapID);
    SpriteTransfer_RetransferCharData(tiles);
}

void SpriteSystem_ReplaceCharResObjFromOpenNarc(SpriteSystem *system, SpriteManager *manager, NARC *narc, int member,
    BOOL compressed, int id)
{
    SpriteResourceCollection *all = manager->ownedResources[SPRITE_RESOURCE_CHAR];
    SpriteResource *tiles = SpriteResourceCollection_Find(all, id);

    SpriteResourceCollection_ModifyTilesFrom(all, tiles, narc, member, compressed, system->heapID);
    SpriteTransfer_RetransferCharData(tiles);
}

void SpriteSystem_ReplacePlttResObj(SpriteSystem *system, SpriteManager *manager, enum NarcID narcID, int member,
    BOOL compressed, int id)
{
    SpriteResourceCollection *all = manager->ownedResources[SPRITE_RESOURCE_PLTT];
    SpriteResource *colors = SpriteResourceCollection_Find(all, id);

    SpriteResourceCollection_ModifyPalette(all, colors, narcID, member, compressed, system->heapID);
    SpriteTransfer_ReplacePlttData(colors);
}

static BOOL Unload(SpriteManager *manager, enum SpriteResourceType type, int id, void (*reset)(SpriteResource *resource))
{
    SpriteResourceList *list = manager->unownedResources[type];

    for (int i = 0; i < list->capacity; i++) {
        SpriteResource *resource = list->resources[i];

        if (resource != NULL && SpriteResource_GetID(resource) == id) {
            if (reset != NULL) {
                reset(resource);
            }
            SpriteResourceCollection_Remove(manager->ownedResources[type], resource);
            list->resources[i] = NULL;
            list->count--;
            return TRUE;
        }
    }
    return FALSE;
}

BOOL SpriteManager_UnloadCharObjById(SpriteManager *manager, int id)
{
    return Unload(manager, SPRITE_RESOURCE_CHAR, id, SpriteTransfer_ResetCharTransfer);
}

BOOL SpriteManager_UnloadPlttObjById(SpriteManager *manager, int id)
{
    return Unload(manager, SPRITE_RESOURCE_PLTT, id, SpriteTransfer_ResetPlttTransfer);
}

BOOL SpriteManager_UnloadCellObjById(SpriteManager *manager, int id)
{
    return Unload(manager, SPRITE_RESOURCE_CELL, id, NULL);
}

BOOL SpriteManager_UnloadAnimObjById(SpriteManager *manager, int id)
{
    return Unload(manager, SPRITE_RESOURCE_ANIM, id, NULL);
}

const NNSG2dImagePaletteProxy *SpriteManager_FindPlttResourceProxy(SpriteManager *manager, int id)
{
    return SpriteTransfer_GetPaletteProxy(
        SpriteResourceCollection_Find(manager->ownedResources[SPRITE_RESOURCE_PLTT], id), NULL);
}

u32 SpriteManager_FindPlttResourceOffset(SpriteManager *manager, int id, enum NNS_G2D_VRAM_TYPE vramType)
{
    return SpriteTransfer_GetPlttOffset(
        SpriteResourceCollection_Find(manager->ownedResources[SPRITE_RESOURCE_PLTT], id), vramType);
}

/* ---- making sprites ------------------------------------------------------ */

static AffineSpriteListTemplate Placed(SpriteSystem *system, SpriteManager *manager, const SpriteResourcesHeader *header,
    s16 x, s16 y, s16 z, int priority, enum NNS_G2D_VRAM_TYPE vramType)
{
    return (AffineSpriteListTemplate) {
        .list = manager->sprites, .resourceData = header,
        .position = { x * FX32_ONE, y * FX32_ONE + (vramType == NNS_G2D_VRAM_TYPE_2DSUB ? SUBSCREEN_Y : 0), z * FX32_ONE },
        .affineScale = { FX32_ONE, FX32_ONE, FX32_ONE }, .affineZRotation = 0, .priority = priority,
        .vramType = vramType, .heapID = system->heapID
    };
}

Sprite *SpriteSystem_NewSpriteFromResourceHeader(SpriteSystem *system, SpriteManager *manager,
    const SpriteTemplateFromResourceHeader *template)
{
    const AffineSpriteListTemplate placed = Placed(system, manager,
        &manager->resourceHeaders->headers[template->resourceHeaderID], template->x, template->y, template->z,
        template->priority, template->vramType);
    Sprite *sprite = SpriteList_AddAffine(&placed);

    if (sprite != NULL) {
        Sprite_SetAnim(sprite, template->animIdx);
        Sprite_SetExplicitPalette(sprite, template->plttIdx);
    }
    return sprite;
}

ManagedSprite *SpriteSystem_NewSprite(SpriteSystem *system, SpriteManager *manager, const SpriteTemplate *template)
{
    ManagedSprite *managed = Heap_Alloc(system->heapID, sizeof(*managed));
    int multiCell = SPRITE_RESOURCE_NONE, multiAnim = SPRITE_RESOURCE_NONE;
    AffineSpriteListTemplate placed;

    managed->resourceHeaderList = Heap_Alloc(system->heapID, sizeof(*managed->resourceHeaderList));
    managed->resourceHeaderList->length = 1;
    managed->resourceHeaderList->headers = Heap_Alloc(system->heapID, sizeof(*managed->resourceHeader));
    managed->resourceHeader = managed->resourceHeaderList->headers;
    managed->vramTransfer = template->vramTransfer;
    if (manager->ownedResources[SPRITE_RESOURCE_MULTI_CELL] != NULL) {
        multiCell = template->resources[SPRITE_RESOURCE_MULTI_CELL];
        multiAnim = template->resources[SPRITE_RESOURCE_MULTI_ANIM];
    }
    SpriteResourcesHeader_Init(managed->resourceHeader, template->resources[SPRITE_RESOURCE_CHAR],
        template->resources[SPRITE_RESOURCE_PLTT], template->resources[SPRITE_RESOURCE_CELL],
        template->resources[SPRITE_RESOURCE_ANIM], multiCell, multiAnim, template->vramTransfer, template->bgPriority,
        manager->ownedResources[SPRITE_RESOURCE_CHAR], manager->ownedResources[SPRITE_RESOURCE_PLTT],
        manager->ownedResources[SPRITE_RESOURCE_CELL], manager->ownedResources[SPRITE_RESOURCE_ANIM],
        manager->ownedResources[SPRITE_RESOURCE_MULTI_CELL], manager->ownedResources[SPRITE_RESOURCE_MULTI_ANIM]);

    placed = Placed(system, manager, managed->resourceHeader, template->x, template->y, template->z, template->priority,
        template->vramType);
    managed->sprite = SpriteList_AddAffine(&placed);
    GF_ASSERT(managed->sprite != NULL);
    if (managed->sprite != NULL) {
        /* The palette is one of those the sprite's file holds. */
        const u32 first = Sprite_GetExplicitPalette(managed->sprite);

        Sprite_SetAnim(managed->sprite, template->animIdx);
        Sprite_SetExplicitPalette(managed->sprite, first + template->plttIdx);
    }
    return managed;
}

void Sprite_Delete2(Sprite *sprite)
{
    Sprite_Delete(sprite);
}

void Sprite_DeleteAndFreeResources(ManagedSprite *managed)
{
    if (managed->vramTransfer) {
        SpriteTransfer_DeleteCharTransfer(managed->resourceHeader->imageProxy);
    }
    Sprite_Delete(managed->sprite);
    SpriteResourcesHeaderList_Free(managed->resourceHeaderList);
    Heap_Free(managed);
}

/* ---- one sprite: its animation ------------------------------------------- */

void Sprite_TickFrame(Sprite *sprite)
{
    Sprite_UpdateAnim(sprite, FX32_ONE);
}

void ManagedSprite_TickFrame(ManagedSprite *managed)
{
    Sprite_TickFrame(managed->sprite);
}

void ManagedSprite_TickTwoFrames(ManagedSprite *managed)
{
    Sprite_UpdateAnim(managed->sprite, FX32_CONST(2));
}

void ManagedSprite_TickNFrames(ManagedSprite *managed, fx32 frames)
{
    Sprite_UpdateAnim(managed->sprite, frames);
}

/* How many animations it has, for all its name says. */
u32 ManagedSprite_GetNumFrames(ManagedSprite *managed)
{
    return Sprite_GetAnimCount(managed->sprite);
}

void ManagedSprite_SetAnim(ManagedSprite *managed, u32 animID)
{
    Sprite_SetAnim(managed->sprite, animID);
}

void ManagedSprite_SetAnimNoRestart(ManagedSprite *managed, u32 animID)
{
    Sprite_SetAnimNoRestart(managed->sprite, animID);
}

u32 ManagedSprite_GetActiveAnim(ManagedSprite *managed)
{
    return Sprite_GetActiveAnim(managed->sprite);
}

void ManagedSprite_SetAnimateFlag(ManagedSprite *managed, BOOL animate)
{
    Sprite_SetAnimateFlag(managed->sprite, animate);
}

void ManagedSprite_SetAnimationSpeed(ManagedSprite *managed, fx32 speed)
{
    Sprite_SetAnimSpeed(managed->sprite, speed);
}

BOOL ManagedSprite_IsAnimated(ManagedSprite *managed)
{
    return Sprite_IsAnimated(managed->sprite);
}

void ManagedSprite_SetAnimationFrame(ManagedSprite *managed, u16 frame)
{
    Sprite_SetAnimFrame(managed->sprite, frame);
}

u16 ManagedSprite_GetAnimationFrame(ManagedSprite *managed)
{
    return Sprite_GetAnimFrame(managed->sprite);
}

u32 ManagedSprite_GetUserAttrForCurrentAnimFrame(ManagedSprite *managed)
{
    return Sprite_GetUserAttrForCurrentAnimFrame(managed->sprite);
}

/* ---- how it looks -------------------------------------------------------- */

void Sprite_SetDrawFlag2(Sprite *sprite, BOOL draw)
{
    Sprite_SetDrawFlag(sprite, draw);
}

void ManagedSprite_SetDrawFlag(ManagedSprite *managed, BOOL draw)
{
    Sprite_SetDrawFlag(managed->sprite, draw);
}

int Sprite_GetDrawFlag2(Sprite *sprite)
{
    return Sprite_GetDrawFlag(sprite);
}

int ManagedSprite_GetDrawFlag(ManagedSprite *managed)
{
    return Sprite_GetDrawFlag(managed->sprite);
}

void Sprite_SetExplicitPalette2(Sprite *sprite, int palette)
{
    Sprite_SetExplicitPalette(sprite, palette);
}

void ManagedSprite_SetExplicitPalette(ManagedSprite *managed, int palette)
{
    Sprite_SetExplicitPalette(managed->sprite, palette);
}

void ManagedSprite_SetExplicitPaletteOffset(ManagedSprite *managed, int offset)
{
    Sprite_SetExplicitPaletteOffset(managed->sprite, offset);
}

int ManagedSprite_GetExplicitPaletteOffset(ManagedSprite *managed)
{
    return Sprite_GetExplicitPaletteOffset(managed->sprite);
}

int ManagedSprite_GetExplicitPriority(ManagedSprite *managed)
{
    return Sprite_GetExplicitPriority(managed->sprite);
}

void ManagedSprite_SetExplicitPriority(ManagedSprite *managed, int priority)
{
    Sprite_SetExplicitPriority(managed->sprite, priority);
}

void ManagedSprite_SetPriority(ManagedSprite *managed, int priority)
{
    Sprite_SetPriority(managed->sprite, priority);
}

u32 ManagedSprite_GetPriority(ManagedSprite *managed)
{
    return Sprite_GetPriority(managed->sprite);
}

void ManagedSprite_SetMosaicFlag(ManagedSprite *managed, BOOL mosaic)
{
    Sprite_SetMosaicFlag(managed->sprite, mosaic);
}

void Sprite_SetExplicitOamMode2(Sprite *sprite, GXOamMode mode)
{
    Sprite_SetExplicitOAMMode(sprite, mode);
}

void ManagedSprite_SetExplicitOamMode(ManagedSprite *managed, GXOamMode mode)
{
    Sprite_SetExplicitOAMMode(managed->sprite, mode);
}

/* ---- where it is --------------------------------------------------------- */

/* The sub screen's sprites are kept `offset` below where the caller counts
 * them from: 192, unless the caller has put that screen elsewhere. */
static fx32 Below(const Sprite *sprite, fx32 offset)
{
    return Sprite_GetVRamType(sprite) == NNS_G2D_VRAM_TYPE_2DSUB ? offset : 0;
}

void Sprite_SetPositionXYWithSubscreenOffset(Sprite *sprite, s16 x, s16 y, fx32 offset)
{
    const VecFx32 position = { x * FX32_ONE, y * FX32_ONE + Below(sprite, offset), 0 };

    Sprite_SetPosition(sprite, &position);
}

void ManagedSprite_SetPositionXYWithSubscreenOffset(ManagedSprite *managed, s16 x, s16 y, fx32 offset)
{
    Sprite_SetPositionXYWithSubscreenOffset(managed->sprite, x, y, offset);
}

void Sprite_SetPositionXY(Sprite *sprite, s16 x, s16 y)
{
    Sprite_SetPositionXYWithSubscreenOffset(sprite, x, y, SUBSCREEN_Y);
}

void ManagedSprite_SetPositionXY(ManagedSprite *managed, s16 x, s16 y)
{
    Sprite_SetPositionXY(managed->sprite, x, y);
}

/* This one and the next have each other's kind of name: it takes a Sprite. */
void ManagedSprite_GetPositionXYWithSubscreenOffset(Sprite *sprite, s16 *x, s16 *y, fx32 offset)
{
    const VecFx32 *position = Sprite_GetPosition(sprite);

    *x = position->x / FX32_ONE;
    *y = (position->y - Below(sprite, offset)) / FX32_ONE;
}

void Sprite_GetPositionXYWithSubscreenOffset2(ManagedSprite *managed, s16 *x, s16 *y, fx32 offset)
{
    ManagedSprite_GetPositionXYWithSubscreenOffset(managed->sprite, x, y, offset);
}

void Sprite_GetPositionXY(Sprite *sprite, s16 *x, s16 *y)
{
    ManagedSprite_GetPositionXYWithSubscreenOffset(sprite, x, y, SUBSCREEN_Y);
}

void ManagedSprite_GetPositionXY(ManagedSprite *managed, s16 *x, s16 *y)
{
    Sprite_GetPositionXY(managed->sprite, x, y);
}

void ManagedSprite_OffsetPositionFxXY(ManagedSprite *managed, fx32 x, fx32 y)
{
    VecFx32 position = *Sprite_GetPosition(managed->sprite);

    position.x += x;
    position.y += y;
    Sprite_SetPosition(managed->sprite, &position);
}

void Sprite_OffsetPositionXY(Sprite *sprite, s16 x, s16 y)
{
    ManagedSprite of = { .sprite = sprite };

    ManagedSprite_OffsetPositionFxXY(&of, x * FX32_ONE, y * FX32_ONE);
}

void ManagedSprite_OffsetPositionXY(ManagedSprite *managed, s16 x, s16 y)
{
    Sprite_OffsetPositionXY(managed->sprite, x, y);
}

void ManagedSprite_SetPositionFxXY(ManagedSprite *managed, fx32 x, fx32 y)
{
    VecFx32 position = *Sprite_GetPosition(managed->sprite);

    position.x = x;
    position.y = y;
    Sprite_SetPosition(managed->sprite, &position);
}

void ManagedSprite_GetPositionFxXY(ManagedSprite *managed, fx32 *x, fx32 *y)
{
    const VecFx32 *position = Sprite_GetPosition(managed->sprite);

    *x = position->x;
    *y = position->y;
}

void ManagedSprite_SetPositionFxXYWithSubscreenOffset(ManagedSprite *managed, fx32 x, fx32 y, fx32 offset)
{
    ManagedSprite_SetPositionFxXY(managed, x, y + Below(managed->sprite, offset));
}

void ManagedSprite_GetPositionFxXYWithSubscreenOffset(ManagedSprite *managed, fx32 *x, fx32 *y, fx32 offset)
{
    ManagedSprite_GetPositionFxXY(managed, x, y);
    *y -= Below(managed->sprite, offset);
}

/* ---- turned and resized -------------------------------------------------- */

void ManagedSprite_SetAffineOverwriteMode(ManagedSprite *managed, enum AffineOverwriteMode mode)
{
    Sprite_SetAffineOverwriteMode(managed->sprite, mode);
}

void ManagedSprite_SetAffineScale(ManagedSprite *managed, f32 x, f32 y)
{
    VecFx32 scale = *Sprite_GetAffineScale(managed->sprite);

    scale.x = x * FX32_ONE;
    scale.y = y * FX32_ONE;
    Sprite_SetAffineScale(managed->sprite, &scale);
}

void ManagedSprite_GetAffineScale(ManagedSprite *managed, f32 *x, f32 *y)
{
    const VecFx32 *scale = Sprite_GetAffineScale(managed->sprite);

    *x = FX_FX32_TO_F32(scale->x);
    *y = FX_FX32_TO_F32(scale->y);
}

void ManagedSprite_OffsetAffineScale(ManagedSprite *managed, f32 x, f32 y)
{
    f32 nowX, nowY;

    ManagedSprite_GetAffineScale(managed, &nowX, &nowY);
    ManagedSprite_SetAffineScale(managed, nowX + x, nowY + y);
}

void ManagedSprite_SetAffineZRotation(ManagedSprite *managed, u16 angle)
{
    Sprite_SetAffineZRotation(managed->sprite, angle);
}

void ManagedSprite_OffsetAffineZRotation(ManagedSprite *managed, s32 offset)
{
    Sprite_SetAffineZRotation(managed->sprite, Sprite_GetAffineZRotation(managed->sprite) + offset);
}

void ManagedSprite_SetAffineTranslation(ManagedSprite *managed, s16 x, s16 y)
{
    const VecFx32 translation = { x * FX32_ONE, y * FX32_ONE, 0 };

    Sprite_SetAffineTranslation(managed->sprite, &translation);
}

void Sprite_SetFlipMode2(Sprite *sprite, BOOL mode)
{
    Sprite_SetFlipMode(sprite, mode);
}

void ManagedSprite_SetFlipMode(ManagedSprite *managed, BOOL mode)
{
    Sprite_SetFlipMode(managed->sprite, mode);
}
