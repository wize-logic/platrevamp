/*
 * sprite_transfer.c -- puts a sprite's tiles and colours where the display can
 * show them.
 *
 * Replaces the decompilation's src/sprite_transfer.c (engine/own/replaced.txt).
 * Written from include/sprite_transfer.h and its callers, and checked against
 * the original's results. The placing itself is char_transfer.c's and
 * pltt_transfer.c's, which phase 2 comes to next.
 */
#include "sprite_transfer.h"

#include <nitro.h>
#include <nnsys.h>

#include "char_transfer.h"
#include "pltt_transfer.h"
#include "sprite_resource.h"

#define PALETTE_BYTES 0x20

/* ---- tiles --------------------------------------------------------------- */

static CharTransferTaskTemplate Tiles(const SpriteResource *resource, BOOL atEnd)
{
    return (CharTransferTaskTemplate) {
        .data = SpriteResource_GetTileData(resource), .vramType = SpriteResource_GetVRAMType(resource),
        .resourceID = SpriteResource_GetID(resource), .atEnd = atEnd
    };
}

BOOL SpriteTransfer_RequestChar(const SpriteResource *resource)
{
    const CharTransferTaskTemplate tiles = Tiles(resource, FALSE);

    return CharTransfer_Request(&tiles);
}

BOOL SpriteTransfer_RequestCharAtEnd(const SpriteResource *resource)
{
    const CharTransferTaskTemplate tiles = Tiles(resource, TRUE);

    return CharTransfer_Request(&tiles);
}

BOOL SpriteTransfer_RequestCharWithHardwareMappingType(const SpriteResource *resource)
{
    const CharTransferTaskTemplate tiles = Tiles(resource, FALSE);

    return CharTransfer_RequestWithHardwareMappingType(&tiles);
}

BOOL SpriteTransfer_RequestCharAtEndWithHardwareMappingType(const SpriteResource *resource)
{
    const CharTransferTaskTemplate tiles = Tiles(resource, TRUE);

    return CharTransfer_RequestWithHardwareMappingType(&tiles);
}

void SpriteTransfer_ReplaceCharData(const SpriteResource *dst, const SpriteResource *src)
{
    CharTransfer_ReplaceCharData(SpriteResource_GetID(dst), SpriteResource_GetTileData(src));
}

void SpriteTransfer_RetransferCharData(const SpriteResource *resource)
{
    SpriteTransfer_ReplaceCharData(resource, resource);
}

void SpriteTransfer_ResetCharTransfer(SpriteResource *resource)
{
    CharTransfer_ResetTask(SpriteResource_GetID(resource));
}

NNSG2dImageProxy *SpriteTransfer_GetImageProxy(const SpriteResource *resource)
{
    return CharTransfer_GetImageProxy(SpriteResource_GetID(resource));
}

/* Room for the largest of the sprite's frames, whose tiles come one at a time. */
NNSG2dImageProxy *SpriteTransfer_GetCellTransferProxy(const SpriteResource *tiles, const SpriteResource *cells)
{
    NNSG2dImageProxy *first = CharTransfer_ResizeTaskRange(SpriteResource_GetID(tiles),
        SpriteResource_GetSpriteData(cells)->pVramTransferData->szByteMax);

    /* The room is one sprite's. The next to ask gets its own. */
    return first != NULL ? first : CharTransfer_CopyTask(SpriteTransfer_GetImageProxy(tiles));
}

void SpriteTransfer_DeleteCharTransfer(const NNSG2dImageProxy *imageProxy)
{
    CharTransfer_DeleteTask(imageProxy);
}

/* ---- colours ------------------------------------------------------------- */

static PlttTransferTaskTemplate Colors(const SpriteResource *resource)
{
    return (PlttTransferTaskTemplate) {
        .data = SpriteResource_GetPaletteFade(resource), .vramType = SpriteResource_GetVRAMType(resource),
        .plttIndex = SpriteResource_GetPaletteIndex(resource), .resourceID = SpriteResource_GetID(resource)
    };
}

BOOL SpriteTransfer_RequestPlttWholeRange(const SpriteResource *resource)
{
    const PlttTransferTaskTemplate colors = Colors(resource);

    return PlttTransfer_RequestWholeRange(&colors);
}

BOOL SpriteTransfer_RequestPlttFreeSpace(const SpriteResource *resource)
{
    const PlttTransferTaskTemplate colors = Colors(resource);

    return PlttTransfer_RequestFreeSpace(&colors);
}

void SpriteTransfer_ReplacePlttData(const SpriteResource *resource)
{
    PlttTransfer_ReplacePlttData(SpriteResource_GetID(resource), SpriteResource_GetPaletteFade(resource));
}

void SpriteTransfer_ResetPlttTransfer(SpriteResource *resource)
{
    PlttTransfer_ResetTask(SpriteResource_GetID(resource));
}

const NNSG2dImagePaletteProxy *SpriteTransfer_GetPaletteProxy(const SpriteResource *resource, NNSG2dImageProxy *imageProxy)
{
    const int id = SpriteResource_GetID(resource);

    /* Tiles of 256 colours have to be told which kind of palette they get. */
    return imageProxy == NULL ? PlttTransfer_GetPaletteProxy(id) : PlttTransfer_ToggleExtPalette(id, imageProxy);
}

/* Which palette of the display its first one is. */
u32 SpriteTransfer_GetPlttOffset(const SpriteResource *resource, NNS_G2D_VRAM_TYPE vramType)
{
    return NNS_G2dGetImagePaletteLocation(SpriteTransfer_GetPaletteProxy(resource, NULL), vramType) / PALETTE_BYTES;
}

/* ---- a list at a time ---------------------------------------------------- */

#define FOR_EACH(list, call) \
    for (int i = 0; i < (list)->capacity; i++) { \
        if ((list)->resources[i] != NULL) { \
            call((list)->resources[i]); \
        } \
    }

void SpriteTransfer_RequestCharList(const SpriteResourceList *list)
{
    FOR_EACH(list, SpriteTransfer_RequestChar)
}

void SpriteTransfer_RequestCharListAtEnd(const SpriteResourceList *list)
{
    FOR_EACH(list, SpriteTransfer_RequestCharAtEnd)
}

void SpriteTransfer_ResetCharTransferList(SpriteResourceList *list)
{
    FOR_EACH(list, SpriteTransfer_ResetCharTransfer)
}

void SpriteTransfer_RequestPlttWholeRangeList(const SpriteResourceList *list)
{
    FOR_EACH(list, SpriteTransfer_RequestPlttWholeRange)
}

void SpriteTransfer_RequestPlttFreeSpaceList(const SpriteResourceList *list)
{
    FOR_EACH(list, SpriteTransfer_RequestPlttFreeSpace)
}

void SpriteTransfer_ResetPlttTransferList(SpriteResourceList *list)
{
    FOR_EACH(list, SpriteTransfer_ResetPlttTransfer)
}
