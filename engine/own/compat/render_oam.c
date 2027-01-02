/*
 * render_oam.c -- the DS's two lists of 128 sprites, and whose each entry is.
 *
 * Replaces the decompilation's src/render_oam.c (engine/own/replaced.txt).
 * Written from include/render_oam.h and its callers, and checked against the
 * original's results. The lists themselves are the DS library's, which the
 * Poketch writes to as well (RenderOam_GetScreenOam), until task 2.5.
 */
#include "render_oam.h"

#include <nitro.h>
#include <nnsys.h>

#include "heap.h"
#include "render_view.h"
#include "sprite.h"

/* The main screen's first four sprites and first turn are the wireless
 * icon's (network_icon.c). */
#define ICON_SPRITES 4
#define ICON_TURNS 1
#define SPRITES 128
#define TURNS 32

static struct lists {
    NNSG2dOamManagerInstance main, sub;
    enum HeapID heapID;
} *sLists;

/* Moves a range up past the icon's, and shortens it if it then ends too late. */
static void MakeWay(int *start, int *count, int icon, int most)
{
    if (*start < icon) {
        if (*count > most) {
            *count -= icon - *start;
        }
        *start = icon;
    }
}

void RenderOam_Init(int mainOamStart, int mainOamCount, int mainAffineOamStart, int mainAffineOamCount,
    int subOamStart, int subOamCount, int subAffineOamStart, int subAffineOamCount, enum HeapID heapID)
{
    BOOL made;

    GF_ASSERT(sLists == NULL);
    MakeWay(&mainOamStart, &mainOamCount, ICON_SPRITES, SPRITES - ICON_SPRITES);
    MakeWay(&mainAffineOamStart, &mainAffineOamCount, ICON_TURNS, TURNS - ICON_TURNS - 1);

    sLists = Heap_Alloc(heapID, sizeof(*sLists));
    sLists->heapID = heapID;
    made = NNS_G2dGetNewOamManagerInstance(&sLists->main, mainOamStart, mainOamCount, mainAffineOamStart,
        mainAffineOamCount, NNS_G2D_OAMTYPE_MAIN);
    GF_ASSERT(made);
    made = NNS_G2dGetNewOamManagerInstance(&sLists->sub, subOamStart, subOamCount, subAffineOamStart,
        subAffineOamCount, NNS_G2D_OAMTYPE_SUB);
    GF_ASSERT(made);
}

void RenderOam_Free(void)
{
    const enum HeapID heapID = sLists->heapID;

    GF_ASSERT(sLists != NULL);
    RenderOam_ClearMain(heapID);
    RenderOam_ClearSub(heapID);
    Heap_Free(sLists);
    sLists = NULL;
}

/* Between two pictures: what has been drawn is shown, and the lists begin again. */
void RenderOam_Transfer(void)
{
    if (sLists != NULL) {
        NNS_G2dApplyAndResetOamManagerBuffer(&sLists->main);
        NNS_G2dApplyAndResetOamManagerBuffer(&sLists->sub);
    }
}

NNSG2dOamManagerInstance *RenderOam_GetScreenOam(enum DSScreen screen)
{
    GF_ASSERT(sLists != NULL);
    return screen == DS_SCREEN_MAIN ? &sLists->main : &sLists->sub;
}

void RenderOam_ClearMain(enum HeapID heapID)
{
    Utility_Clear2DMainOAM(heapID);
}

void RenderOam_ClearSub(enum HeapID heapID)
{
    Utility_Clear2DSubOAM(heapID);
}

/* ---- a renderer's way in ------------------------------------------------- */

static BOOL AddToMain(const GXOamAttr *sprite, u16 turn, BOOL roomy)
{
    BOOL added = NNS_G2dEntryOamManagerOamWithAffineIdx(&sLists->main, sprite, turn);

    GF_ASSERT(added);
    return added;
}

static BOOL AddToSub(const GXOamAttr *sprite, u16 turn, BOOL roomy)
{
    BOOL added = NNS_G2dEntryOamManagerOamWithAffineIdx(&sLists->sub, sprite, turn);

    GF_ASSERT(added);
    return added;
}

static u16 AddTurnToMain(const MtxFx22 *turn)
{
    return NNS_G2dEntryOamManagerAffine(&sLists->main, turn);
}

static u16 AddTurnToSub(const MtxFx22 *turn)
{
    return NNS_G2dEntryOamManagerAffine(&sLists->sub, turn);
}

void RenderOam_InitSurface(NNSG2dRenderSurface *surface, NNSG2dViewRect *viewRect, NNSG2dSurfaceType surfaceType,
    NNSG2dRendererInstance *renderer)
{
    const BOOL isMain = surfaceType == NNS_G2D_SURFACETYPE_MAIN2D;

    InitRenderSurface(surface, viewRect, isMain ? AddToMain : AddToSub, isMain ? AddTurnToMain : AddTurnToSub,
        IsObjectInView, surfaceType, renderer);
}
