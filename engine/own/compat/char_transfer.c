/*
 * char_transfer.c -- where sprites' tiles go in the display's memory.
 *
 * Replaces the decompilation's src/char_transfer.c (engine/own/replaced.txt).
 * Written from include/char_transfer.h and its callers, and checked against the
 * original's results.
 *
 * Each display's memory has two parts. The front is handed out for good, and
 * giving a piece of it back changes nothing until everything is cleared. The
 * tail, whose size the screen asks for, is for what comes and goes.
 */
#include "char_transfer.h"

#include <nitro.h>
#include <nnsys.h>
#include <string.h>

#include "heap.h"
#include "own_room.h"
#include "vram_load.h"
#include "vram_transfer.h"

#define NO_RESOURCE -1
#define SMALLEST_BLOCK 0x20

enum { MAIN, SUB, SCREENS };

static const NNS_G2D_VRAM_TYPE SCREEN_TYPES[SCREENS] = { NNS_G2D_VRAM_TYPE_2DMAIN, NNS_G2D_VRAM_TYPE_2DSUB };
static const NNS_GFD_DST_TYPE TILES_OF[SCREENS] = { NNS_GFD_DST_2D_OBJ_CHAR_MAIN, NNS_GFD_DST_2D_OBJ_CHAR_SUB };

struct place {
    BOOL has;
    u32 offset, size;
};

struct task {
    BOOL used;
    int id; /* a copy has its first's, and is not found by it */
    BOOL copy;
    BOOL resized; /* shows one frame's tiles at a time, not all of them */
    BOOL ownLayout; /* takes the display's layout, not the file's */
    BOOL atEnd;
    NNS_G2D_VRAM_TYPE vramType;
    NNSG2dCharacterData *data;
    struct place whole[SCREENS]; /* all its tiles, as they were loaded */
    struct place frame[SCREENS]; /* and one frame's, once it is resized */
    NNSG2dImageProxy proxy;
};

struct room {
    GXOBJVRamModeChar layout;
    u32 block;     /* tiles can only start this many bytes apart */
    u32 front;     /* where the next piece for good goes */
    u32 tail, tailSize;
    u8 *map;       /* one for each block of the tail */
    int blocks;
};

struct manager {
    struct task *tasks;
    int count;
    struct room rooms[SCREENS];
};

static struct manager *sManager;

/* ---- the display's memory ------------------------------------------------ */

int CharTransfer_GetBlockSize(GXOBJVRamModeChar layout)
{
    switch (layout) {
    case GX_OBJVRAMMODE_CHAR_1D_64K:
        return 2;
    case GX_OBJVRAMMODE_CHAR_1D_128K:
        return 4;
    case GX_OBJVRAMMODE_CHAR_1D_256K:
        return 8;
    default:
        return 1;
    }
}

static u32 MemoryOf(int screen)
{
    if (screen == SUB) {
        switch (GX_GetBankForSubOBJ()) {
        case GX_VRAM_SUB_OBJ_128_D:
            return 128 * 1024;
        case GX_VRAM_SUB_OBJ_16_I:
            return 16 * 1024;
        default:
            break;
        }
    } else {
        switch (GX_GetBankForOBJ()) {
        case GX_VRAM_OBJ_16_F:
        case GX_VRAM_OBJ_16_G:
            return 16 * 1024;
        case GX_VRAM_OBJ_32_FG:
            return 32 * 1024;
        case GX_VRAM_OBJ_64_E:
            return 64 * 1024;
        case GX_VRAM_OBJ_80_EF:
        case GX_VRAM_OBJ_80_EG:
            return 80 * 1024;
        case GX_VRAM_OBJ_96_EFG:
            return 96 * 1024;
        case GX_VRAM_OBJ_128_A:
        case GX_VRAM_OBJ_128_B:
            return 128 * 1024;
        case GX_VRAM_OBJ_256_AB:
            return 256 * 1024;
        default:
            break;
        }
    }
    GF_ASSERT(FALSE);
    return 0;
}

static u32 RoundUp(u32 size, u32 block)
{
    return (size + block - 1) / block * block;
}

static BOOL IsFor(NNS_G2D_VRAM_TYPE vramType, int screen)
{
    return (vramType & SCREEN_TYPES[screen]) != 0;
}

/* Finds a place on one screen without taking it. */
static BOOL FindPlace(int screen, u32 size, BOOL atEnd, struct place *place)
{
    const struct room *r = &sManager->rooms[screen];
    int first;

    if (!atEnd) {
        *place = (struct place) { TRUE, r->front, size };
        return r->front + size <= r->tail;
    }
    size = RoundUp(size, r->block);
    /* The last block has never been given to anyone, and screens are laid out
     * as it is. */
    first = own_room_find(r->map, r->blocks - 1, size / r->block);
    *place = (struct place) { TRUE, r->tail + first * r->block, size };
    return first != OWN_NO_ROOM;
}

static void TakePlace(int screen, const struct place *place, BOOL atEnd)
{
    struct room *r = &sManager->rooms[screen];

    if (atEnd) {
        own_room_mark(r->map, r->blocks, (place->offset - r->tail) / r->block, place->size / r->block, TRUE);
    } else {
        r->front = RoundUp(place->offset + place->size, r->block);
    }
}

static void LeavePlace(int screen, const struct place *place)
{
    struct room *r = &sManager->rooms[screen];

    if (place->has && place->offset >= r->tail) {
        own_room_mark(r->map, r->blocks, (place->offset - r->tail) / r->block, RoundUp(place->size, r->block) / r->block,
            FALSE);
    }
}

/* On every screen the task is for, or on none. */
static BOOL TakePlaces(const struct task *t, u32 size, BOOL atEnd, struct place places[SCREENS])
{
    struct place found[SCREENS] = { 0 };

    for (int i = 0; i < SCREENS; i++) {
        if (IsFor(t->vramType, i) && !FindPlace(i, size, atEnd, &found[i])) {
            return FALSE;
        }
    }
    for (int i = 0; i < SCREENS; i++) {
        if (found[i].has) {
            TakePlace(i, &found[i], atEnd);
        }
        places[i] = found[i];
    }
    return TRUE;
}

static void LeavePlaces(struct place places[SCREENS])
{
    for (int i = 0; i < SCREENS; i++) {
        LeavePlace(i, &places[i]);
        places[i].has = FALSE;
    }
}

/* ---- the manager --------------------------------------------------------- */

static void ForgetTask(struct task *t)
{
    memset(t, 0, sizeof(*t));
    t->id = NO_RESOURCE;
    NNS_G2dInitImageProxy(&t->proxy);
}

static void EndTask(struct task *t)
{
    LeavePlaces(t->whole);
    LeavePlaces(t->frame);
    ForgetTask(t);
}

static void SetLayout(int screen, GXOBJVRamModeChar layout)
{
    if (screen == MAIN) {
        GX_SetOBJVRamModeChar(layout);
    } else {
        GXS_SetOBJVRamModeChar(layout);
    }
}

void CharTransfer_InitWithVramModes(const CharTransferTemplate *template, GXOBJVRamModeChar modeMain,
    GXOBJVRamModeChar modeSub)
{
    const GXOBJVRamModeChar layouts[SCREENS] = { modeMain, modeSub };
    const u32 sizes[SCREENS] = { template->sizeMain, template->sizeSub };

    GF_ASSERT(sManager == NULL);
    sManager = Heap_Alloc(template->heapID, sizeof(*sManager));
    memset(sManager, 0, sizeof(*sManager));
    sManager->count = template->maxTasks;
    sManager->tasks = Heap_Alloc(template->heapID, template->maxTasks * sizeof(*sManager->tasks));
    for (int i = 0; i < sManager->count; i++) {
        ForgetTask(&sManager->tasks[i]);
    }
    for (int i = 0; i < SCREENS; i++) {
        struct room *r = &sManager->rooms[i];

        SetLayout(i, layouts[i]);
        r->layout = layouts[i];
        r->block = SMALLEST_BLOCK * CharTransfer_GetBlockSize(layouts[i]);
        r->tailSize = sizes[i];
        r->blocks = sizes[i] / r->block;
        if (r->blocks > 0) {
            r->map = Heap_Alloc(template->heapID, r->blocks);
            memset(r->map, 0, r->blocks);
        }
    }
}

void CharTransfer_Init(const CharTransferTemplate *template)
{
    CharTransfer_InitWithVramModes(template, GX_GetOBJVRamModeChar(), GXS_GetOBJVRamModeChar());
}

void CharTransfer_Free(void)
{
    CharTransfer_ResetAllTasks();
    for (int i = 0; i < SCREENS; i++) {
        if (sManager->rooms[i].map != NULL) {
            Heap_Free(sManager->rooms[i].map);
        }
    }
    Heap_Free(sManager->tasks);
    Heap_Free(sManager);
    sManager = NULL;
}

void CharTransfer_ClearBuffers(void)
{
    for (int i = 0; i < SCREENS; i++) {
        struct room *r = &sManager->rooms[i];

        r->front = 0;
        r->tail = MemoryOf(i) - r->tailSize;
        if (r->map != NULL) {
            memset(r->map, 0, r->blocks);
        }
    }
}

/* Keeps sprites out of a stretch that something else is going to use. */
void CharTransfer_ReserveVramRange(u32 offset, u32 size, NNS_G2D_VRAM_TYPE vramType)
{
    for (int i = 0; i < SCREENS; i++) {
        struct room *r = &sManager->rooms[i];

        if (IsFor(vramType, i) && r->map != NULL && offset + size > r->tail) {
            const u32 from = offset > r->tail ? offset - r->tail : 0;
            const int first = from / r->block, end = RoundUp(offset + size - r->tail, r->block) / r->block;

            own_room_mark(r->map, r->blocks, first, end - first, TRUE);
        }
    }
}

/* A screen that wants another set of tasks for a while puts this one aside. */
void *CharTransfer_PopTaskManager(void)
{
    struct manager *kept = sManager;

    sManager = NULL;
    return kept;
}

void CharTransfer_PushTaskManager(void *manager)
{
    GF_ASSERT(sManager == NULL);
    sManager = manager;
}

/* ---- room for what is not a task ----------------------------------------- */

BOOL CharTransfer_AllocRange(int size, BOOL atEnd, NNS_G2D_VRAM_TYPE vramType, CharTransferAllocation *allocation)
{
    const int screen = vramType == NNS_G2D_VRAM_TYPE_2DMAIN ? MAIN : SUB;
    struct place place;

    if (!FindPlace(screen, size, atEnd, &place)) {
        GF_ASSERT(FALSE);
        return FALSE;
    }
    TakePlace(screen, &place, atEnd);
    allocation->size = place.size;
    allocation->offset = place.offset;
    allocation->vramType = vramType;
    allocation->atEnd = atEnd;
    return TRUE;
}

void CharTransfer_ClearRange(CharTransferAllocation *allocation)
{
    if (allocation->atEnd) {
        const struct place place = { TRUE, allocation->offset, allocation->size };

        LeavePlace(allocation->vramType == NNS_G2D_VRAM_TYPE_2DMAIN ? MAIN : SUB, &place);
    }
}

/* ---- tasks --------------------------------------------------------------- */

static struct task *FindTask(int id)
{
    for (int i = 0; i < sManager->count; i++) {
        if (sManager->tasks[i].used && !sManager->tasks[i].copy && sManager->tasks[i].id == id) {
            return &sManager->tasks[i];
        }
    }
    return NULL;
}

static struct task *TaskOf(const NNSG2dImageProxy *proxy)
{
    for (int i = 0; i < sManager->count; i++) {
        if (&sManager->tasks[i].proxy == proxy) {
            return &sManager->tasks[i];
        }
    }
    GF_ASSERT(FALSE);
    return NULL;
}

static struct task *NewTask(void)
{
    for (int i = 0; i < sManager->count; i++) {
        if (!sManager->tasks[i].used) {
            sManager->tasks[i].used = TRUE;
            return &sManager->tasks[i];
        }
    }
    GF_ASSERT(FALSE);
    return NULL;
}

/* Tiles laid out as a picture say how large it is as a texture does: 0 is 8
 * pixels, 1 is 16 and so on. */
static int TextureSize(int tiles)
{
    for (int size = 0; size < 8; size++) {
        if (tiles == 1 << size) {
            return size;
        }
    }
    return 0;
}

/* Puts the task's tiles, or the empty room for them, where its places are. */
static void Show(struct task *t, const struct place places[SCREENS], BOOL load)
{
    NNSG2dCharacterData *data = t->data;

    NNS_G2dInitImageProxy(&t->proxy);
    for (int i = 0; i < SCREENS; i++) {
        if (!places[i].has) {
            continue;
        }
        if (t->ownLayout) {
            data->mappingType = i == MAIN ? GX_GetOBJVRamModeChar() : GXS_GetOBJVRamModeChar();
        }
        SetLayout(i, data->mappingType);
        if (load) {
            Vram_Load(TILES_OF[i], places[i].offset, data->pRawData, data->szByte);
        }
        t->proxy.vramLocation.baseAddrOfVram[SCREEN_TYPES[i]] = places[i].offset;
    }
    t->proxy.attr = (NNSG2dImageAttr) {
        .sizeS = data->W, .sizeT = data->H, .fmt = data->pixelFmt, .bExtendedPlt = FALSE,
        .plttUse = GX_TEXPLTTCOLOR0_TRNS, .mappingType = data->mappingType
    };
    if (load && data->mappingType == GX_OBJVRAMMODE_CHAR_2D) {
        t->proxy.attr.sizeS = TextureSize(data->W);
        t->proxy.attr.sizeT = TextureSize(data->H);
    }
}

static BOOL Request(const CharTransferTaskTemplate *template, BOOL ownLayout)
{
    struct task *t;

    GF_ASSERT(FindTask(template->resourceID) == NULL);
    t = NewTask();
    if (t == NULL) {
        return FALSE;
    }
    t->id = template->resourceID;
    t->vramType = template->vramType;
    t->atEnd = template->atEnd;
    t->ownLayout = ownLayout;
    t->data = template->data;
    if (t->data->characterFmt & 1 << NNS_G2D_VRAMTRANSFERDATA_FLAG_SHIFT) {
        /* Marked in its file as too large to be shown but a frame at a time.
         * CharTransfer_ResizeTaskRange gives it its only room. */
        return TRUE;
    }
    if (!TakePlaces(t, t->data->szByte, t->atEnd, t->whole)) {
        ForgetTask(t);
        GF_ASSERT(FALSE);
        return FALSE;
    }
    Show(t, t->whole, TRUE);
    return TRUE;
}

BOOL CharTransfer_Request(const CharTransferTaskTemplate *template)
{
    return Request(template, FALSE);
}

BOOL CharTransfer_RequestWithHardwareMappingType(const CharTransferTaskTemplate *template)
{
    return Request(template, TRUE);
}

BOOL CharTransfer_HasTask(int resourceID)
{
    return FindTask(resourceID) != NULL;
}

/* Other tiles in the same place, at the next chance to load them. */
void CharTransfer_ReplaceCharData(int resourceID, NNSG2dCharacterData *data)
{
    struct task *t = FindTask(resourceID);

    GF_ASSERT(t != NULL);
    t->data = data;
    for (int i = 0; i < SCREENS; i++) {
        if (IsFor(t->vramType, i)) {
            VramTransfer_Request(TILES_OF[i], t->proxy.vramLocation.baseAddrOfVram[SCREEN_TYPES[i]], data->pRawData,
                data->szByte);
        }
    }
}

void CharTransfer_ResetTask(int resourceID)
{
    struct task *t = FindTask(resourceID);

    GF_ASSERT(t != NULL);
    if (t != NULL) {
        EndTask(t);
    }
}

void CharTransfer_ResetAllTasks(void)
{
    for (int i = 0; i < sManager->count; i++) {
        if (sManager->tasks[i].used) {
            EndTask(&sManager->tasks[i]);
        }
    }
}

NNSG2dImageProxy *CharTransfer_GetImageProxy(int resourceID)
{
    struct task *t = FindTask(resourceID);

    GF_ASSERT(t != NULL);
    return &t->proxy;
}

/* ---- one frame's tiles at a time ----------------------------------------- */

/* Gives a sprite room for its largest frame, beside the tiles its frames come
 * from. NULL if another has that room: this one needs a copy. */
NNSG2dImageProxy *CharTransfer_ResizeTaskRange(int resourceID, u32 size)
{
    struct task *t = FindTask(resourceID);

    GF_ASSERT(t != NULL);
    if (t->resized) {
        return NULL;
    }
    if (!TakePlaces(t, size, TRUE, t->frame)) {
        GF_ASSERT(FALSE);
        return NULL;
    }
    t->resized = TRUE;
    Show(t, t->frame, FALSE);
    return &t->proxy;
}

NNSG2dImageProxy *CharTransfer_CopyTask(const NNSG2dImageProxy *imageProxy)
{
    struct task *first = TaskOf(imageProxy), *t;

    if (first->copy || !first->resized) {
        return NULL;
    }
    t = NewTask();
    if (t == NULL) {
        return NULL;
    }
    t->copy = TRUE;
    t->resized = TRUE;
    t->id = first->id;
    t->vramType = first->vramType;
    t->ownLayout = first->ownLayout;
    t->data = first->data;
    if (!TakePlaces(t, first->frame[IsFor(first->vramType, MAIN) ? MAIN : SUB].size, TRUE, t->frame)) {
        ForgetTask(t);
        GF_ASSERT(FALSE);
        return NULL;
    }
    Show(t, t->frame, FALSE);
    return &t->proxy;
}

/* A sprite is done with its room. The first keeps its task, for the next. */
void CharTransfer_DeleteTask(const NNSG2dImageProxy *imageProxy)
{
    struct task *t = imageProxy != NULL ? TaskOf(imageProxy) : NULL;

    if (t == NULL) {
        return;
    }
    if (t->copy) {
        EndTask(t);
    } else if (t->resized) {
        LeavePlaces(t->frame);
        t->resized = FALSE;
    }
}
