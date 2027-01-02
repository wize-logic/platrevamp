/*
 * pltt_transfer.c -- which of the display's palettes sprites' colours go in.
 *
 * Replaces the decompilation's src/pltt_transfer.c (engine/own/replaced.txt).
 * Written from include/pltt_transfer.h and its callers, and checked against the
 * original's results.
 *
 * A display has 16. Some are asked for in turn from the first on, and those
 * turns are never given back; the others take the first gap there is.
 */
#include "pltt_transfer.h"

#include <nitro.h>
#include <nnsys.h>
#include <string.h>

#include "constants/graphics.h"

#include "heap.h"
#include "own_room.h"
#include "vram_load.h"
#include "vram_transfer.h"

#define NO_RESOURCE -1
#define PALETTES 16
#define DEEP_PALETTE_BYTES PALETTE_SIZE_EXT_BYTES

enum { MAIN, SUB, SCREENS };

static const NNS_G2D_VRAM_TYPE SCREEN_TYPES[SCREENS] = { NNS_G2D_VRAM_TYPE_2DMAIN, NNS_G2D_VRAM_TYPE_2DSUB };

struct task {
    BOOL used;
    int id;
    NNS_G2D_VRAM_TYPE vramType;
    int count; /* palettes, for each screen it is for */
    int first[SCREENS];
    NNSG2dImagePaletteProxy proxy;
};

static struct {
    struct task *tasks;
    int count;
    u8 taken[SCREENS][PALETTES];
    int next[SCREENS][2]; /* the next in turn, of the plain ones and the deep */
} sManager;

static BOOL IsFor(NNS_G2D_VRAM_TYPE vramType, int screen)
{
    return (vramType & SCREEN_TYPES[screen]) != 0;
}

static void ForgetTask(struct task *t)
{
    memset(t, 0, sizeof(*t));
    t->id = NO_RESOURCE;
    NNS_G2dInitImagePaletteProxy(&t->proxy);
}

void PlttTransfer_Init(int capacity, enum HeapID heapID)
{
    GF_ASSERT(sManager.tasks == NULL);
    memset(&sManager, 0, sizeof(sManager));
    sManager.count = capacity;
    sManager.tasks = Heap_Alloc(heapID, capacity * sizeof(*sManager.tasks));
    for (int i = 0; i < capacity; i++) {
        ForgetTask(&sManager.tasks[i]);
    }
}

void PlttTransfer_Clear(void)
{
    memset(sManager.taken, 0, sizeof(sManager.taken));
    memset(sManager.next, 0, sizeof(sManager.next));
}

void PlttTransfer_Free(void)
{
    PlttTransfer_ResetAllTasks();
    Heap_Free(sManager.tasks);
    memset(&sManager, 0, sizeof(sManager));
}

/* A bit for each palette that sprites are to leave alone. */
void PlttTransfer_MarkReservedSlots(u16 reservedMask, NNS_G2D_VRAM_TYPE vramType)
{
    for (int i = 0; i < PALETTES; i++) {
        for (int s = 0; s < SCREENS; s++) {
            if (IsFor(vramType, s) && (reservedMask >> i & 1)) {
                sManager.taken[s][i] = TRUE;
            }
        }
    }
}

/* ---- tasks --------------------------------------------------------------- */

static struct task *FindTask(int id)
{
    for (int i = 0; i < sManager.count; i++) {
        if (sManager.tasks[i].used && sManager.tasks[i].id == id) {
            return &sManager.tasks[i];
        }
    }
    return NULL;
}

static struct task *NewTask(void)
{
    for (int i = 0; i < sManager.count; i++) {
        if (!sManager.tasks[i].used) {
            return &sManager.tasks[i];
        }
    }
    GF_ASSERT(FALSE);
    return NULL;
}

static void Load(struct task *t, NNSG2dPaletteData *data)
{
    static const NNS_GFD_DST_TYPE TO[SCREENS][2] = {
        { NNS_GFD_DST_2D_OBJ_PLTT_MAIN, NNS_GFD_DST_2D_OBJ_EXTPLTT_MAIN },
        { NNS_GFD_DST_2D_OBJ_PLTT_SUB, NNS_GFD_DST_2D_OBJ_EXTPLTT_SUB },
    };
    const u32 size = t->count * PALETTE_SIZE_BYTES;

    NNS_G2dInitImagePaletteProxy(&t->proxy);
    t->proxy.fmt = data->fmt;
    t->proxy.bExtendedPlt = data->bExtendedPlt;
    data->szByte = size; /* a file has room for more than was asked for */
    for (int s = 0; s < SCREENS; s++) {
        const u32 to = t->first[s] * PALETTE_SIZE_BYTES;

        if (!IsFor(t->vramType, s)) {
            continue;
        }
        GF_ASSERT(!data->bExtendedPlt || (s == MAIN ? GX_GetBankForOBJExtPltt() != GX_VRAM_OBJEXTPLTT_NONE
                                                    : GX_GetBankForSubOBJExtPltt() != GX_VRAM_SUB_OBJEXTPLTT_NONE));
        Vram_Load(TO[s][data->bExtendedPlt != FALSE], to, data->pRawData, size);
        t->proxy.vramLocation.baseAddrOfVram[SCREEN_TYPES[s]] = to;
    }
}

static BOOL Request(const PlttTransferTaskTemplate *template, BOOL inTurn)
{
    const int deep = template->data->bExtendedPlt != FALSE;
    struct task *t;

    GF_ASSERT(FindTask(template->resourceID) == NULL);
    t = NewTask();
    if (t == NULL) {
        return FALSE;
    }
    t->vramType = template->vramType;
    t->count = template->plttIndex;
    for (int s = 0; s < SCREENS; s++) {
        if (!IsFor(t->vramType, s)) {
            continue;
        }
        t->first[s] = inTurn ? sManager.next[s][deep] : own_room_find(sManager.taken[s], PALETTES, t->count);
        if (t->first[s] == OWN_NO_ROOM || t->first[s] + t->count > (deep ? PALETTES * PALETTES : PALETTES)) {
            ForgetTask(t);
            GF_ASSERT(!inTurn);
            return FALSE;
        }
    }
    for (int s = 0; s < SCREENS; s++) {
        if (IsFor(t->vramType, s)) {
            own_room_mark(sManager.taken[s], PALETTES, t->first[s], t->count, TRUE);
            if (inTurn) {
                sManager.next[s][deep] += t->count;
            }
        }
    }
    t->used = TRUE;
    t->id = template->resourceID;
    Load(t, template->data);
    return TRUE;
}

/* The next in turn. For a screen that counts on where its palettes are. */
BOOL PlttTransfer_RequestWholeRange(const PlttTransferTaskTemplate *template)
{
    return Request(template, TRUE);
}

BOOL PlttTransfer_RequestFreeSpace(const PlttTransferTaskTemplate *template)
{
    return Request(template, FALSE);
}

BOOL PlttTransfer_HasTask(int resourceID)
{
    return FindTask(resourceID) != NULL;
}

/* Other colours in the same place, at the next chance to load them. */
void PlttTransfer_ReplacePlttData(int resourceID, NNSG2dPaletteData *data)
{
    static const NNS_GFD_DST_TYPE TO[SCREENS] = { NNS_GFD_DST_2D_OBJ_PLTT_MAIN, NNS_GFD_DST_2D_OBJ_PLTT_SUB };
    const struct task *t = FindTask(resourceID);

    GF_ASSERT(t != NULL);
    for (int s = 0; s < SCREENS; s++) {
        if (IsFor(t->vramType, s)) {
            VramTransfer_Request(TO[s], t->first[s] * PALETTE_SIZE_BYTES, data->pRawData, t->count * PALETTE_SIZE_BYTES);
        }
    }
}

static void EndTask(struct task *t)
{
    for (int s = 0; s < SCREENS; s++) {
        if (IsFor(t->vramType, s)) {
            own_room_mark(sManager.taken[s], PALETTES, t->first[s], t->count, FALSE);
        }
    }
    ForgetTask(t);
}

void PlttTransfer_ResetTask(int resourceID)
{
    struct task *t = FindTask(resourceID);

    GF_ASSERT(t != NULL);
    if (t != NULL) {
        EndTask(t);
    }
}

void PlttTransfer_ResetAllTasks(void)
{
    for (int i = 0; i < sManager.count; i++) {
        if (sManager.tasks[i].used) {
            EndTask(&sManager.tasks[i]);
        }
    }
}

/* ---- what a sprite is told ----------------------------------------------- */

NNSG2dImagePaletteProxy *PlttTransfer_GetPaletteProxy(int resourceID)
{
    struct task *t = FindTask(resourceID);

    GF_ASSERT(t != NULL);
    return &t->proxy;
}

/* The tiles have to be told when theirs are deep palettes. */
NNSG2dImagePaletteProxy *PlttTransfer_ToggleExtPalette(int resourceID, NNSG2dImageProxy *imageProxy)
{
    NNSG2dImagePaletteProxy *colors = PlttTransfer_GetPaletteProxy(resourceID);

    if (colors->bExtendedPlt) {
        imageProxy->attr.bExtendedPlt = TRUE;
    }
    return colors;
}

/* Which palette a sprite's first is, of the plain ones or the deep. */
u32 PlttTransfer_GetPlttOffset(const NNSG2dImagePaletteProxy *paletteProxy, NNS_G2D_VRAM_TYPE vramType)
{
    const u32 at = NNS_G2dGetImagePaletteLocation(paletteProxy, vramType);

    if (paletteProxy->bExtendedPlt) {
        return at / DEEP_PALETTE_BYTES;
    }
    /* Without those, 256 colours are all there are, and so the first. */
    return paletteProxy->fmt == GX_TEXFMT_PLTT256 ? 0 : at / PALETTE_SIZE_BYTES;
}
