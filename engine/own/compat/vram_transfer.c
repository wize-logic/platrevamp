/*
 * vram_transfer.c -- what is to be loaded while the display is not looking.
 *
 * Replaces the decompilation's src/vram_transfer.c, and the DS library's queue
 * under it (engine/own/replaced.txt). Written from include/vram_transfer.h and
 * its callers, and checked against the original's results.
 */
#include "vram_transfer.h"

#include <nitro.h>
#include <nnsys.h>
#include <string.h>

#include "heap.h"
#include "vram_load.h"

struct waiting {
    NNS_GFD_DST_TYPE type;
    u32 to, size;
    const void *from;
};

static struct {
    struct waiting *list;
    u32 room, count;
} sQueue;

void VramTransfer_New(u32 capacity, enum HeapID heapID)
{
    GF_ASSERT(sQueue.list == NULL);
    sQueue.list = Heap_Alloc(heapID, capacity * sizeof(*sQueue.list));
    sQueue.room = capacity;
    sQueue.count = 0;
}

void VramTransfer_Free(void)
{
    GF_ASSERT(sQueue.list != NULL);
    Heap_Free(sQueue.list);
    memset(&sQueue, 0, sizeof(sQueue));
}

/* ---- loading ------------------------------------------------------------- */

typedef void (*Load)(const void *src, u32 offset, u32 size);

#define FROM_BANK(name, begin, load, end) \
    static void name(const void *src, u32 offset, u32 size) \
    { \
        begin(); \
        load(src, offset, size); \
        end(); \
    }

FROM_BANK(Textures, GX_BeginLoadTex, GX_LoadTex, GX_EndLoadTex)
FROM_BANK(TextureColors, GX_BeginLoadTexPltt, GX_LoadTexPltt, GX_EndLoadTexPltt)
FROM_BANK(MainSpriteColors, GX_BeginLoadOBJExtPltt, GX_LoadOBJExtPltt, GX_EndLoadOBJExtPltt)
FROM_BANK(MainLayerColors, GX_BeginLoadBGExtPltt, GX_LoadBGExtPltt, GX_EndLoadBGExtPltt)
FROM_BANK(SubSpriteColors, GXS_BeginLoadOBJExtPltt, GXS_LoadOBJExtPltt, GXS_EndLoadOBJExtPltt)
FROM_BANK(SubLayerColors, GXS_BeginLoadBGExtPltt, GXS_LoadBGExtPltt, GXS_EndLoadBGExtPltt)

/* The picture behind the 3D view is not here: nothing queues it. */
static const Load LOADS[NNS_GFD_DST_MAX] = {
    [NNS_GFD_DST_3D_TEX_VRAM] = Textures,
    [NNS_GFD_DST_3D_TEX_PLTT] = TextureColors,

    [NNS_GFD_DST_2D_BG0_CHAR_MAIN] = GX_LoadBG0Char,
    [NNS_GFD_DST_2D_BG1_CHAR_MAIN] = GX_LoadBG1Char,
    [NNS_GFD_DST_2D_BG2_CHAR_MAIN] = GX_LoadBG2Char,
    [NNS_GFD_DST_2D_BG3_CHAR_MAIN] = GX_LoadBG3Char,
    [NNS_GFD_DST_2D_BG0_SCR_MAIN] = GX_LoadBG0Scr,
    [NNS_GFD_DST_2D_BG1_SCR_MAIN] = GX_LoadBG1Scr,
    [NNS_GFD_DST_2D_BG2_SCR_MAIN] = GX_LoadBG2Scr,
    [NNS_GFD_DST_2D_BG3_SCR_MAIN] = GX_LoadBG3Scr,
    [NNS_GFD_DST_2D_BG2_BMP_MAIN] = GX_LoadBG2Scr,
    [NNS_GFD_DST_2D_BG3_BMP_MAIN] = GX_LoadBG3Scr,
    [NNS_GFD_DST_2D_OBJ_PLTT_MAIN] = GX_LoadOBJPltt,
    [NNS_GFD_DST_2D_BG_PLTT_MAIN] = GX_LoadBGPltt,
    [NNS_GFD_DST_2D_OBJ_EXTPLTT_MAIN] = MainSpriteColors,
    [NNS_GFD_DST_2D_BG_EXTPLTT_MAIN] = MainLayerColors,
    [NNS_GFD_DST_2D_OBJ_OAM_MAIN] = GX_LoadOAM,
    [NNS_GFD_DST_2D_OBJ_CHAR_MAIN] = GX_LoadOBJ,

    [NNS_GFD_DST_2D_BG0_CHAR_SUB] = GXS_LoadBG0Char,
    [NNS_GFD_DST_2D_BG1_CHAR_SUB] = GXS_LoadBG1Char,
    [NNS_GFD_DST_2D_BG2_CHAR_SUB] = GXS_LoadBG2Char,
    [NNS_GFD_DST_2D_BG3_CHAR_SUB] = GXS_LoadBG3Char,
    [NNS_GFD_DST_2D_BG0_SCR_SUB] = GXS_LoadBG0Scr,
    [NNS_GFD_DST_2D_BG1_SCR_SUB] = GXS_LoadBG1Scr,
    [NNS_GFD_DST_2D_BG2_SCR_SUB] = GXS_LoadBG2Scr,
    [NNS_GFD_DST_2D_BG3_SCR_SUB] = GXS_LoadBG3Scr,
    [NNS_GFD_DST_2D_BG2_BMP_SUB] = GXS_LoadBG2Scr,
    [NNS_GFD_DST_2D_BG3_BMP_SUB] = GXS_LoadBG3Scr,
    [NNS_GFD_DST_2D_OBJ_PLTT_SUB] = GXS_LoadOBJPltt,
    [NNS_GFD_DST_2D_BG_PLTT_SUB] = GXS_LoadBGPltt,
    [NNS_GFD_DST_2D_OBJ_EXTPLTT_SUB] = SubSpriteColors,
    [NNS_GFD_DST_2D_BG_EXTPLTT_SUB] = SubLayerColors,
    [NNS_GFD_DST_2D_OBJ_OAM_SUB] = GXS_LoadOAM,
    [NNS_GFD_DST_2D_OBJ_CHAR_SUB] = GXS_LoadOBJ,
};

BOOL VramTransfer_Request(NNS_GFD_DST_TYPE type, u32 destAddr, void *buf, u32 size)
{
    if (sQueue.list == NULL || sQueue.count >= sQueue.room || LOADS[type] == NULL) {
        GF_ASSERT(FALSE);
        return FALSE;
    }
    sQueue.list[sQueue.count++] = (struct waiting) { type, destAddr, size, buf };
    return TRUE;
}

void Vram_Load(NNS_GFD_DST_TYPE type, u32 to, const void *from, u32 size)
{
    LOADS[type](from, to, size);
}

void VramTransfer_Process(void)
{
    for (u32 i = 0; i < sQueue.count; i++) {
        const struct waiting *w = &sQueue.list[i];

        Vram_Load(w->type, w->to, w->from, w->size);
    }
    sQueue.count = 0;
}

/* Some screens ask the DS library, by its own name for it, which comes here
 * (display_calls.h). */
void NNS_GfdDoVramTransfer(void)
{
    VramTransfer_Process();
}
