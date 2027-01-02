/*
 * cell_transfer.c -- copies in the tiles of sprites' frames as they come up.
 *
 * Replaces the decompilation's src/cell_transfer.c, and the DS library's part
 * under it (engine/own/replaced.txt). Written from include/cell_transfer.h and
 * its callers, and checked against the original's results.
 */
#include "cell_transfer.h"

#include <nitro.h>
#include <nnsys.h>
#include <string.h>

#include "frame_tiles.h"
#include "heap.h"
#include "vram_transfer.h"

enum { MAIN, SUB, SCREENS };

static const NNS_G2D_VRAM_TYPE SCREEN_TYPES[SCREENS] = { NNS_G2D_VRAM_TYPE_2DMAIN, NNS_G2D_VRAM_TYPE_2DSUB };

struct frame_tiles {
    BOOL used;
    const u8 *tiles;
    u32 room[SCREENS];
    u32 offset, size;
    BOOL asked[SCREENS], drawn[SCREENS];
};

/* A screen can open over another that has its own, and closes before it. */
struct manager {
    struct manager *under;
    int count;
    struct frame_tiles list[];
};

static struct manager *sTop;

/* The game keeps what this returns only to hand it back. */
NNSG2dCellTransferState *CellTransfer_New(int capacity, enum HeapID heapID)
{
    const u32 size = sizeof(struct manager) + capacity * sizeof(struct frame_tiles);
    struct manager *m = Heap_Alloc(heapID, size);

    memset(m, 0, size);
    m->count = capacity;
    m->under = sTop;
    sTop = m;
    return (NNSG2dCellTransferState *)m;
}

void CellTransfer_Free(NNSG2dCellTransferState *transferStates)
{
    struct manager *m = (struct manager *)transferStates;

    for (struct manager **at = &sTop; *at != NULL; at = &(*at)->under) {
        if (*at == m) {
            *at = m->under;
            break;
        }
    }
    Heap_Free(m);
}

void CellTransfer_Update(void)
{
    static const NNS_GFD_DST_TYPE TO[SCREENS] = { NNS_GFD_DST_2D_OBJ_CHAR_MAIN, NNS_GFD_DST_2D_OBJ_CHAR_SUB };

    for (int i = 0; sTop != NULL && i < sTop->count; i++) {
        struct frame_tiles *f = &sTop->list[i];

        for (int s = 0; s < SCREENS; s++) {
            if (f->used && f->asked[s] && f->drawn[s]
                && VramTransfer_Request(TO[s], f->room[s], (void *)(f->tiles + f->offset), f->size)) {
                f->asked[s] = FALSE;
            }
            f->drawn[s] = FALSE;
        }
    }
}

struct frame_tiles *FrameTiles_New(const NNSG2dImageProxy *room, const void *tiles)
{
    for (int i = 0; sTop != NULL && i < sTop->count; i++) {
        struct frame_tiles *f = &sTop->list[i];

        if (!f->used) {
            memset(f, 0, sizeof(*f));
            f->used = TRUE;
            f->tiles = tiles;
            for (int s = 0; s < SCREENS; s++) {
                f->room[s] = NNS_G2dGetImageLocation(room, SCREEN_TYPES[s]);
            }
            return f;
        }
    }
    GF_ASSERT(FALSE);
    return NULL;
}

void FrameTiles_Free(struct frame_tiles *f)
{
    if (f != NULL) {
        f->used = FALSE;
    }
}

void FrameTiles_Ask(struct frame_tiles *f, u32 offset, u32 size)
{
    if (f != NULL) {
        f->offset = offset;
        f->size = size;
        for (int s = 0; s < SCREENS; s++) {
            f->asked[s] = f->room[s] != NNS_G2D_VRAM_ADDR_NONE;
        }
    }
}

void FrameTiles_Drawn(struct frame_tiles *f, NNS_G2D_VRAM_TYPE screen)
{
    if (f != NULL) {
        f->drawn[screen == NNS_G2D_VRAM_TYPE_2DMAIN ? MAIN : SUB] = TRUE;
    }
}
