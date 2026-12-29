/*
 * sprite_util.c -- gathers what a sprite is made of, and sets up the two
 * screens sprites are shown on.
 *
 * Replaces the decompilation's src/sprite_util.c (engine/own/replaced.txt).
 * Written from include/sprite_util.h and its callers, and checked against the
 * original's results.
 */
#include "sprite_util.h"

#include <nitro.h>
#include <nnsys.h>
#include <string.h>

#include "char_transfer.h"
#include "heap.h"
#include "pltt_transfer.h"
#include "render_oam.h"
#include "render_view.h"
#include "sprite.h"
#include "sprite_resource.h"
#include "sprite_transfer.h"

/* ---- what a sprite is made of -------------------------------------------- */

static SpriteResource *Find(SpriteResourceCollection *all, int id)
{
    SpriteResource *found = NULL;

    if (id != RESOURCE_NONE && all != NULL) {
        found = SpriteResourceCollection_Find(all, id);
        GF_ASSERT(found != NULL);
    }
    return found;
}

void SpriteResourcesHeader_Init(SpriteResourcesHeader *header, int charID, int plttID, int cellID, int animID,
    int mcellID, int manimID, BOOL vramTransfer, int priority, SpriteResourceCollection *charResources,
    SpriteResourceCollection *plttResources, SpriteResourceCollection *cellResources,
    SpriteResourceCollection *animResources, SpriteResourceCollection *mcellResources,
    SpriteResourceCollection *manimResources)
{
    SpriteResource *tiles, *cells, *anims;
    NNSG2dImageProxy *shown;

    GF_ASSERT(charResources != NULL && plttResources != NULL && cellResources != NULL && animResources != NULL);
    /* No file on the cartridge holds a sprite made of sprites. */
    GF_ASSERT(Find(mcellResources, mcellID) == NULL && Find(manimResources, manimID) == NULL);
    tiles = Find(charResources, charID);
    cells = Find(cellResources, cellID);
    anims = Find(animResources, animID);

    memset(header, 0, sizeof(*header));
    if (vramTransfer) {
        shown = SpriteTransfer_GetCellTransferProxy(tiles, cells);
        header->charData = SpriteResource_GetTileData(tiles);
    } else {
        shown = SpriteTransfer_GetImageProxy(tiles);
    }
    header->imageProxy = shown;
    header->paletteProxy = SpriteTransfer_GetPaletteProxy(Find(plttResources, plttID), shown);
    header->cellBank = SpriteResource_GetSpriteData(cells);
    header->cellAnimBank = anims != NULL ? SpriteResource_GetSpriteAnimData(anims) : NULL;
    header->isVRamTransfer = vramTransfer;
    header->priority = priority;
}

/* Gives back the room a header took for tiles of its own. */
void SpriteResourcesHeader_Clear(SpriteResourcesHeader *header)
{
    GF_ASSERT(header->isVRamTransfer);
    SpriteTransfer_DeleteCharTransfer(header->imageProxy);
    memset(header, 0, sizeof(*header));
}

#define ENTRIES_END -2

SpriteResourcesHeaderList *SpriteResourcesHeaderList_NewFromResdat(const ResdatTableEntry *entries, enum HeapID heapID,
    SpriteResourceCollection *charResources, SpriteResourceCollection *plttResources,
    SpriteResourceCollection *cellResources, SpriteResourceCollection *animResources,
    SpriteResourceCollection *mcellResources, SpriteResourceCollection *manimResources)
{
    SpriteResourcesHeaderList *list = Heap_Alloc(heapID, sizeof(*list));

    for (list->length = 0; (int)entries[list->length].charResourceID != ENTRIES_END; list->length++) { }
    list->headers = Heap_Alloc(heapID, list->length * sizeof(*list->headers));
    for (int i = 0; i < list->length; i++) {
        const ResdatTableEntry *e = &entries[i];

        SpriteResourcesHeader_Init(&list->headers[i], e->charResourceID, e->plttResourceID, e->cellResourceID,
            e->animResourceID, e->mcellResourceID, e->manimResourceID, e->vramTransfer, e->priority, charResources,
            plttResources, cellResources, animResources, mcellResources, manimResources);
    }
    return list;
}

void SpriteResourcesHeaderList_Free(SpriteResourcesHeaderList *list)
{
    if (list->headers != NULL) {
        Heap_Free(list->headers);
    }
    Heap_Free(list);
}

/* ---- the two screens ----------------------------------------------------- */

/* Sprites live in one tall space. The main screen looks at the top of it, and
 * the sub screen at what lies below, unless it is told to look elsewhere. */
static NNSG2dViewRect View(fx32 x, fx32 y)
{
    return (NNSG2dViewRect) { { x, y }, { FX32_CONST(HW_LCD_WIDTH - 1), FX32_CONST(HW_LCD_HEIGHT) } };
}

SpriteList *SpriteList_InitRendering(int maxElements, G2dRenderer *to, enum HeapID heapID)
{
    NNSG2dViewRect top = View(0, 0), below = View(0, FX32_CONST(HW_LCD_HEIGHT));
    const SpriteListParams params = { maxElements, &to->renderer, heapID };

    InitRenderer(&to->renderer, -FX32_ONE);
    RenderOam_InitSurface(&to->mainScreen, &top, NNS_G2D_SURFACETYPE_MAIN2D, &to->renderer);
    RenderOam_InitSurface(&to->subScreen, &below, NNS_G2D_SURFACETYPE_SUB2D, &to->renderer);
    return SpriteList_New(&params);
}

void SetMainScreenViewRect(G2dRenderer *renderer, fx32 x, fx32 y)
{
    NNSG2dViewRect view = View(x, y);

    SetRenderSurfaceViewRect(&renderer->mainScreen, &view);
}

void SetSubScreenViewRect(G2dRenderer *renderer, fx32 x, fx32 y)
{
    NNSG2dViewRect view = View(x, y);

    SetRenderSurfaceViewRect(&renderer->subScreen, &view);
}

/* ---- room for the wireless icon ------------------------------------------ */

#define ICON_TILES_SIZE 0x200
#define ICON_PALETTES (1 << 14 | 1 << 15)

/* It goes last in what the display has for sprites. */
void ReserveVramForWirelessIconChars(NNS_G2D_VRAM_TYPE vramType, GXOBJVRamModeChar vramMode)
{
    const GXVRamOBJ bank = GX_GetBankForOBJ();
    const BOOL isMain = vramType == NNS_G2D_VRAM_TYPE_2DMAIN;
    u32 end;

    switch (vramMode) {
    case GX_OBJVRAMMODE_CHAR_1D_32K:
        end = isMain && (bank == GX_VRAM_OBJ_16_F || bank == GX_VRAM_OBJ_16_G) ? 0x4000 : 0x8000;
        break;
    case GX_OBJVRAMMODE_CHAR_1D_64K:
        end = 0x10000;
        break;
    case GX_OBJVRAMMODE_CHAR_1D_128K:
        end = isMain && (bank == GX_VRAM_OBJ_80_EF || bank == GX_VRAM_OBJ_80_EG) ? 0x14000 : 0x20000;
        break;
    default:
        GF_ASSERT(FALSE);
        return;
    }
    CharTransfer_ReserveVramRange(end - ICON_TILES_SIZE, ICON_TILES_SIZE, vramType);
}

void ReserveSlotsForWirelessIconPalette(NNS_G2D_VRAM_TYPE vramType)
{
    PlttTransfer_MarkReservedSlots(ICON_PALETTES, vramType);
}
