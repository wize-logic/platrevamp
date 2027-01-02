/*
 * render_view.c -- the screens a renderer draws on, and what can be seen there.
 *
 * Replaces the decompilation's src/render_view.c (engine/own/replaced.txt).
 * Written from include/render_view.h and its callers, and checked against the
 * original's results. The renderer is the DS library's own until task 2.5: the
 * screens that draw with it directly need it whole.
 */
#include "render_view.h"

#include <nitro.h>
#include <nnsys.h>
#include <stdlib.h>
#include <string.h>

void InitRenderer(NNSG2dRendererInstance *renderer, fx32 spriteZOffset)
{
    NNS_G2dInitRenderer(renderer);
    NNS_G2dSetRendererSpriteZoffset(renderer, spriteZOffset);
}

void InitRenderSurface(NNSG2dRenderSurface *surface, NNSG2dViewRect *viewRect,
    NNSG2dOamRegisterFunction oamRegisterFunc, NNSG2dAffineRegisterFunction oamAffineRegisterFunc,
    NNSG2dRndCellCullingFunction visibilityCullingFunc, NNSG2dSurfaceType surfaceType, NNSG2dRendererInstance *renderer)
{
    extern void pc_state_scan_mark_host_words(const void *, unsigned);

    NNS_G2dInitRenderSurface(surface);
    surface->viewRect = *viewRect;
    surface->pFuncOamRegister = oamRegisterFunc;
    surface->pFuncOamAffineRegister = oamAffineRegisterFunc;
    surface->pFuncVisibilityCulling = visibilityCullingFunc;
    surface->type = surfaceType;
    if (renderer != NULL) {
        NNS_G2dAddRendererTargetSurface(renderer, surface);
    }
    /* It is full of pointers to functions, which a saved state must not keep. */
    pc_state_scan_mark_host_words(surface, sizeof(*surface));
}

void SetRenderSurfaceViewRect(NNSG2dRenderSurface *surface, NNSG2dViewRect *viewRect)
{
    surface->viewRect = *viewRect;
}

/* ---- what can be seen ---------------------------------------------------- */

struct span {
    fx32 from, to;
};

/* How far a box reaches one way, turned and resized: `x` and `y` are what a
 * step across and a step down add to it. */
static struct span Reach(fx32 x, fx32 y, const NNSG2dCellBoundingRectS16 *box)
{
    const fx32 left = x * box->minX, right = x * box->maxX, top = y * box->minY, bottom = y * box->maxY;

    return (struct span) { MATH_MIN(left, right) + MATH_MIN(top, bottom), MATH_MAX(left, right) + MATH_MAX(top, bottom) };
}

static BOOL IsWithin(struct span reach, fx32 at, fx32 from, fx32 size)
{
    return at + reach.to > from && at + reach.from < from + size;
}

/* By the frame's edges where its file has them, and otherwise by how far it
 * reaches from its own point. */
BOOL IsObjectInView(const NNSG2dCellData *cellData, const MtxFx32 *at, const NNSG2dViewRect *view)
{
    const s16 radius = NNS_G2dGetCellBoundingSphereR(cellData);
    NNSG2dCellBoundingRectS16 box = { radius, radius, -radius, -radius };

    if (cellData->cellAttr & 1 << NNS_G2D_CELL_HAS_BR_SHIFT) {
        box = ((const NNSG2dCellDataWithBR *)cellData)->boundingRect;
    }
    return IsWithin(Reach(at->_00, at->_10, &box), at->_20, view->posTopLeft.x, view->sizeView.x)
        && IsWithin(Reach(at->_01, at->_11, &box), at->_21, view->posTopLeft.y, view->sizeView.y);
}
