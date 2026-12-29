/*
 * sprite_resource.c -- the files sprites are made from, found by number.
 *
 * Replaces the decompilation's src/sprite_resource.c (engine/own/replaced.txt).
 * Written from include/sprite_resource.h and its callers, and checked against
 * the original's results. The files stay in the DS's own form, because the game
 * works on them as such; engine/own/src/own_ds_art.c is the same in ours.
 *
 * Nothing here opens a multi-cell file: no cartridge has one.
 */
#include "sprite_resource.h"

#include <nitro.h>
#include <nnsys.h>
#include <string.h>

#include "graphics.h"
#include "heap.h"
#include "narc.h"
#include "resource_collection.h"

/* What a SpriteResource's data is. */
struct loaded {
    void *part; /* the one useful part of the file, in place */
    NNS_G2D_VRAM_TYPE vramType;
    int paletteIndex;
};

/* ---- one resource -------------------------------------------------------- */

static void *FindPart(void *file, enum SpriteResourceType type)
{
    void *part = NULL;

    switch (type) {
    case SPRITE_RESOURCE_CHAR:
        NNS_G2dGetUnpackedCharacterData(file, (NNSG2dCharacterData **)&part);
        break;
    case SPRITE_RESOURCE_PLTT:
        NNS_G2dGetUnpackedPaletteData(file, (NNSG2dPaletteData **)&part);
        break;
    case SPRITE_RESOURCE_CELL:
        NNS_G2dGetUnpackedCellBank(file, (NNSG2dCellDataBank **)&part);
        break;
    case SPRITE_RESOURCE_ANIM:
        NNS_G2dGetUnpackedAnimBank(file, (NNSG2dCellAnimBankData **)&part);
        break;
    default:
        GF_ASSERT(FALSE);
        break;
    }
    return part;
}

static struct loaded *Loaded(const SpriteResource *resource, enum SpriteResourceType type)
{
    GF_ASSERT(resource->type == type);
    return resource->data;
}

static void *Part(const SpriteResource *resource, enum SpriteResourceType type)
{
    return Loaded(resource, type)->part;
}

NNSG2dCharacterData *SpriteResource_GetTileData(const SpriteResource *resource)
{
    return Part(resource, SPRITE_RESOURCE_CHAR);
}

NNSG2dPaletteData *SpriteResource_GetPaletteFade(const SpriteResource *resource)
{
    return Part(resource, SPRITE_RESOURCE_PLTT);
}

NNSG2dCellDataBank *SpriteResource_GetSpriteData(const SpriteResource *resource)
{
    return Part(resource, SPRITE_RESOURCE_CELL);
}

NNSG2dCellAnimBankData *SpriteResource_GetSpriteAnimData(const SpriteResource *resource)
{
    return Part(resource, SPRITE_RESOURCE_ANIM);
}

NNSG2dMultiCellDataBank *SpriteResource_GetMultiSpriteData(const SpriteResource *resource)
{
    return Part(resource, SPRITE_RESOURCE_MULTI_CELL);
}

NNSG2dMultiCellAnimBankData *SpriteResource_GetMultiSpriteAnimData(const SpriteResource *resource)
{
    return Part(resource, SPRITE_RESOURCE_MULTI_ANIM);
}

int SpriteResource_GetID(const SpriteResource *resource)
{
    return Resource_GetID(resource->rawResource);
}

enum SpriteResourceType SpriteResource_GetType(const SpriteResource *resource)
{
    return resource->type;
}

/* Tiles and colours are for one screen or both; the rest are for neither. */
static BOOL IsShown(const SpriteResource *resource)
{
    return resource->type == SPRITE_RESOURCE_CHAR || resource->type == SPRITE_RESOURCE_PLTT;
}

NNS_G2D_VRAM_TYPE SpriteResource_GetVRAMType(const SpriteResource *resource)
{
    return IsShown(resource) ? ((struct loaded *)resource->data)->vramType : NNS_G2D_VRAM_TYPE_3DMAIN;
}

void SpriteResource_SetVRAMType(SpriteResource *resource, NNS_G2D_VRAM_TYPE vramType)
{
    if (IsShown(resource)) {
        ((struct loaded *)resource->data)->vramType = vramType;
    }
}

int SpriteResource_GetPaletteIndex(const SpriteResource *resource)
{
    return resource->type == SPRITE_RESOURCE_PLTT ? ((struct loaded *)resource->data)->paletteIndex : 0;
}

/* The resource keeps its number and gives up the file. */
void SpriteResource_ReleaseData(SpriteResource *resource)
{
    if (resource->data != NULL) {
        Heap_Free(resource->data);
        resource->data = NULL;
    }
    Resource_SetData(resource->rawResource, NULL); /* which frees what was there */
}

/* ---- collections --------------------------------------------------------- */

SpriteResourceCollection *SpriteResourceCollection_New(int capacity, enum SpriteResourceType type, enum HeapID heapID)
{
    SpriteResourceCollection *all = Heap_Alloc(heapID, sizeof(*all));

    all->collection = ResourceCollection_New(capacity, heapID);
    all->resources = Heap_Alloc(heapID, capacity * sizeof(*all->resources));
    memset(all->resources, 0, capacity * sizeof(*all->resources));
    all->capacity = capacity;
    all->count = 0;
    all->type = type;
    return all;
}

void SpriteResourceCollection_Clear(SpriteResourceCollection *all)
{
    for (int i = 0; i < all->capacity; i++) {
        if (all->resources[i].rawResource != NULL) {
            SpriteResourceCollection_Remove(all, &all->resources[i]);
        }
    }
}

void SpriteResourceCollection_Delete(SpriteResourceCollection *all)
{
    SpriteResourceCollection_Clear(all);
    ResourceCollection_Delete(all->collection);
    Heap_Free(all->resources);
    Heap_Free(all);
}

/* A file the caller has loaded, under a number of its own. */
static SpriteResource *Add(SpriteResourceCollection *all, void *file, int id, NNS_G2D_VRAM_TYPE vramType,
    int paletteIndex, enum HeapID heapID)
{
    SpriteResource *resource = NULL;
    struct loaded *data;

    for (int i = 0; i < all->capacity && resource == NULL; i++) {
        if (all->resources[i].rawResource == NULL) {
            resource = &all->resources[i];
        }
    }
    GF_ASSERT(resource != NULL);
    data = Heap_Alloc(heapID, sizeof(*data));
    *data = (struct loaded) { FindPart(file, all->type), vramType, paletteIndex };
    resource->rawResource = ResourceCollection_Add(all->collection, file, id);
    resource->type = all->type;
    resource->data = data;
    all->count++;
    return resource;
}

/* Another file in place of a resource's own. It is loaded after the old one is
 * gone, so that a heap with room for one is enough. */
static void Replace(SpriteResource *resource, void *file, struct loaded kept, enum HeapID heapID)
{
    kept.part = FindPart(file, resource->type);
    resource->data = Heap_Alloc(heapID, sizeof(kept));
    *(struct loaded *)resource->data = kept;
    Resource_SetData(resource->rawResource, file);
}

SpriteResource *SpriteResourceCollection_Add(SpriteResourceCollection *all, enum NarcID narcID, int member,
    BOOL compressed, int id, enum SpriteResourceType type, enum HeapID heapID)
{
    GF_ASSERT(all->type == type);
    return Add(all, LoadMemberFromNARC(narcID, member, compressed, heapID, FALSE), id, NNS_G2D_VRAM_TYPE_3DMAIN, 0, heapID);
}

SpriteResource *SpriteResourceCollection_AddTiles(SpriteResourceCollection *all, enum NarcID narcID, int member,
    BOOL compressed, int id, NNS_G2D_VRAM_TYPE vramType, enum HeapID heapID)
{
    GF_ASSERT(all->type == SPRITE_RESOURCE_CHAR);
    return Add(all, LoadMemberFromNARC(narcID, member, compressed, heapID, FALSE), id, vramType, 0, heapID);
}

SpriteResource *SpriteResourceCollection_AddPalette(SpriteResourceCollection *all, enum NarcID narcID, int member,
    BOOL compressed, int id, NNS_G2D_VRAM_TYPE vramType, int paletteIndex, enum HeapID heapID)
{
    GF_ASSERT(all->type == SPRITE_RESOURCE_PLTT);
    return Add(all, LoadMemberFromNARC(narcID, member, compressed, heapID, FALSE), id, vramType, paletteIndex, heapID);
}

/* The same out of an archive that is already open. */
SpriteResource *SpriteResourceCollection_AddFrom(SpriteResourceCollection *all, NARC *narc, int member, BOOL compressed,
    int id, enum SpriteResourceType type, enum HeapID heapID)
{
    GF_ASSERT(all->type == type);
    return Add(all, LoadMemberFromOpenNARC(narc, member, compressed, heapID, FALSE), id, NNS_G2D_VRAM_TYPE_3DMAIN, 0,
        heapID);
}

SpriteResource *SpriteResourceCollection_AddTilesFromEx(SpriteResourceCollection *all, NARC *narc, int member,
    BOOL compressed, int id, NNS_G2D_VRAM_TYPE vramType, enum HeapID heapID, BOOL allocAtEnd)
{
    GF_ASSERT(all->type == SPRITE_RESOURCE_CHAR);
    return Add(all, LoadMemberFromOpenNARC(narc, member, compressed, heapID, allocAtEnd), id, vramType, 0, heapID);
}

SpriteResource *SpriteResourceCollection_AddTilesFrom(SpriteResourceCollection *all, NARC *narc, int member,
    BOOL compressed, int id, NNS_G2D_VRAM_TYPE vramType, enum HeapID heapID)
{
    return SpriteResourceCollection_AddTilesFromEx(all, narc, member, compressed, id, vramType, heapID, FALSE);
}

SpriteResource *SpriteResourceCollection_AddPaletteFromEx(SpriteResourceCollection *all, NARC *narc, int member,
    BOOL compressed, int id, NNS_G2D_VRAM_TYPE vramType, int paletteIndex, enum HeapID heapID, BOOL allocAtEnd)
{
    GF_ASSERT(all->type == SPRITE_RESOURCE_PLTT);
    return Add(all, LoadMemberFromOpenNARC(narc, member, compressed, heapID, allocAtEnd), id, vramType, paletteIndex,
        heapID);
}

SpriteResource *SpriteResourceCollection_AddPaletteFrom(SpriteResourceCollection *all, NARC *narc, int member,
    BOOL compressed, int id, NNS_G2D_VRAM_TYPE vramType, int paletteIndex, enum HeapID heapID)
{
    return SpriteResourceCollection_AddPaletteFromEx(all, narc, member, compressed, id, vramType, paletteIndex, heapID,
        FALSE);
}

void SpriteResourceCollection_ModifyTiles(SpriteResourceCollection *all, SpriteResource *resource, enum NarcID narcID,
    int member, BOOL compressed, enum HeapID heapID)
{
    const struct loaded kept = *Loaded(resource, SPRITE_RESOURCE_CHAR);

    SpriteResource_ReleaseData(resource);
    Replace(resource, LoadMemberFromNARC(narcID, member, compressed, heapID, FALSE), kept, heapID);
}

void SpriteResourceCollection_ModifyPalette(SpriteResourceCollection *all, SpriteResource *resource, enum NarcID narcID,
    int member, BOOL compressed, enum HeapID heapID)
{
    const struct loaded kept = *Loaded(resource, SPRITE_RESOURCE_PLTT);

    SpriteResource_ReleaseData(resource);
    Replace(resource, LoadMemberFromNARC(narcID, member, compressed, heapID, FALSE), kept, heapID);
}

void SpriteResourceCollection_ModifyTilesFrom(SpriteResourceCollection *all, SpriteResource *resource, NARC *narc,
    int member, BOOL compressed, enum HeapID heapID)
{
    const struct loaded kept = *Loaded(resource, SPRITE_RESOURCE_CHAR);

    SpriteResource_ReleaseData(resource);
    Replace(resource, LoadMemberFromOpenNARC(narc, member, compressed, heapID, FALSE), kept, heapID);
}

void SpriteResourceCollection_Remove(SpriteResourceCollection *all, SpriteResource *resource)
{
    SpriteResource_ReleaseData(resource);
    ResourceCollection_Remove(all->collection, resource->rawResource);
    resource->rawResource = NULL;
    all->count--;
}

BOOL SpriteResourceCollection_IsIDUnused(const SpriteResourceCollection *all, int id)
{
    return ResourceCollection_IsIDUnused(all->collection, id);
}

SpriteResource *SpriteResourceCollection_Find(const SpriteResourceCollection *all, int id)
{
    for (int i = 0; i < all->capacity; i++) {
        if (all->resources[i].rawResource != NULL && SpriteResource_GetID(&all->resources[i]) == id) {
            return &all->resources[i];
        }
    }
    return NULL;
}

/* ---- lists of them ------------------------------------------------------- */

SpriteResourceList *SpriteResourceList_New(int capacity, enum HeapID heapID)
{
    SpriteResourceList *list = Heap_Alloc(heapID, sizeof(*list));

    list->resources = Heap_Alloc(heapID, capacity * sizeof(*list->resources));
    memset(list->resources, 0, capacity * sizeof(*list->resources));
    list->capacity = capacity;
    list->count = 0;
    return list;
}

void SpriteResourceList_Delete(SpriteResourceList *list)
{
    Heap_Free(list->resources);
    Heap_Free(list);
}

/* ---- tables of what to load ---------------------------------------------- */

/* Every table there is names files in archives; loadFromNARC is always set. */
static const SpriteResourceTableEntryNARC *Entry(const SpriteResourceTable *table, int index)
{
    GF_ASSERT(table->loadFromNARC && index < table->count);
    return &((const SpriteResourceTableEntryNARC *)table->entries)[index];
}

#define TABLE_END -2

/* A file of numbers: which type it is, then entries up to the end mark. */
void SpriteResourceTable_LoadFromBinary(const void *data, SpriteResourceTable *table, enum HeapID heapID)
{
    const SpriteResourceTableEntryNARC *entries = (const SpriteResourceTableEntryNARC *)((const u32 *)data + 1);

    table->type = *(const u32 *)data;
    table->loadFromNARC = TRUE;
    table->entries = NULL;
    for (table->count = 0; (int)entries[table->count].narcID != TABLE_END; table->count++) { }
    if (table->count > 0) {
        table->entries = Heap_Alloc(heapID, table->count * sizeof(*entries));
        memcpy(table->entries, entries, table->count * sizeof(*entries));
    }
}

void SpriteResourceTable_Clear(SpriteResourceTable *table)
{
    if (table->entries != NULL) {
        Heap_Free(table->entries);
    }
    table->entries = NULL;
    table->count = 0;
}

int SpriteResourceTable_Size(void)
{
    return sizeof(SpriteResourceTable);
}

SpriteResourceTable *SpriteResourceTable_GetArrayElement(SpriteResourceTable *table, int index)
{
    return &table[index];
}

int SpriteResourceTable_GetCount(const SpriteResourceTable *table)
{
    return table->count;
}

int SpriteResourceTable_GetEntryID(const SpriteResourceTable *table, int index)
{
    return Entry(table, index)->id;
}

int SpriteResourceTable_GetNARCEntryMemberIndex(const SpriteResourceTable *table, int index)
{
    return Entry(table, index)->memberIndex;
}

BOOL SpriteResourceTable_IsNARCEntryCompressed(const SpriteResourceTable *table, int index)
{
    return Entry(table, index)->compressed;
}

NNS_G2D_VRAM_TYPE SpriteResourceTable_GetEntryVRAMType(const SpriteResourceTable *table, int index)
{
    return Entry(table, index)->vramType;
}

int SpriteResourceTable_GetPaletteIndex(const SpriteResourceTable *table, int index)
{
    return Entry(table, index)->paletteIndex;
}

SpriteResource *SpriteResourceCollection_AddFromTable(SpriteResourceCollection *all, const SpriteResourceTable *table,
    int index, enum HeapID heapID)
{
    const SpriteResourceTableEntryNARC *entry = Entry(table, index);

    GF_ASSERT(all->type == table->type);
    return Add(all, LoadMemberFromNARC(entry->narcID, entry->memberIndex, entry->compressed, heapID, FALSE), entry->id,
        entry->vramType, entry->paletteIndex, heapID);
}

/* Everything in the table, or `count` from `first` on. */
void SpriteResourceCollection_ExtendEx(SpriteResourceCollection *all, const SpriteResourceTable *table, int first,
    int count, SpriteResourceList *added, enum HeapID heapID)
{
    for (int i = first; i < first + count; i++) {
        SpriteResource *resource = SpriteResourceCollection_AddFromTable(all, table, i, heapID);

        if (added != NULL) {
            GF_ASSERT(added->count < added->capacity);
            added->resources[added->count++] = resource;
        }
    }
}

int SpriteResourceCollection_Extend(SpriteResourceCollection *all, const SpriteResourceTable *table,
    SpriteResourceList *added, enum HeapID heapID)
{
    SpriteResourceCollection_ExtendEx(all, table, 0, table->count, added, heapID);
    return table->count;
}
