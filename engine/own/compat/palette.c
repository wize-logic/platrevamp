/*
 * palette.c -- palettes the game keeps two of: as loaded, and as faded.
 *
 * Replaces the decompilation's src/palette.c (engine/own/replaced.txt).
 * Written from include/palette.h and its callers, and checked against the
 * original's results. What is committed goes to the DS's palette memory and,
 * for backgrounds, to the scene (game_scene.h).
 */
#include "palette.h"

#include <nitro.h>
#include <string.h>

#include "game_scene.h"
#include "graphics.h"
#include "hardware_palette.h"
#include "heap.h"
#include "sys_task.h"

#define PALETTE_COLORS 16
#define FADE_PRIORITY 0xFFFFFFFE
#define LEAST_STEP 2

/* ---- mixing colours -------------------------------------------------- */

static u16 Mix(u16 from, u16 to, int sixteenths)
{
    int r = BlendColor(ColorR(from), ColorR(to), sixteenths);
    int g = BlendColor(ColorG(from), ColorG(to), sixteenths);
    int b = BlendColor(ColorB(from), ColorB(to), sixteenths);

    return RGB(r, g, b);
}

void BlendPalette(const u16 *src, u16 *dest, u16 size, u8 fraction, u16 target)
{
    for (int i = 0; i < size; i++) {
        dest[i] = Mix(src[i], target, fraction);
    }
}

/* One bit of `toBlend` for each palette of 16. */
void BlendPalettes(const u16 *sources, u16 *dests, u16 toBlend, u8 fraction, u16 target)
{
    for (int i = 0; i < 16; i++) {
        if (toBlend >> i & 1) {
            BlendPalette(&sources[i * PALETTE_COLORS], &dests[i * PALETTE_COLORS], PALETTE_COLORS, fraction, target);
        }
    }
}

static int Tint(int grey, int tint)
{
    int channel = grey * tint >> 8;

    return channel > 31 ? 31 : channel;
}

/* To grey by how bright each colour looks, then to the tint, in 256ths. */
void TintPalette(u16 *palette, int numColorsToTint, int tintR, int tintG, int tintB)
{
    for (int i = 0; i < numColorsToTint; i++) {
        int grey = (ColorR(palette[i]) * 76 + ColorG(palette[i]) * 151 + ColorB(palette[i]) * 29) >> 8;

        palette[i] = RGB(Tint(grey, tintR), Tint(grey, tintG), Tint(grey, tintB));
    }
}

/* ---- buffers --------------------------------------------------------- */

PaletteData *PaletteData_New(enum HeapID heapID)
{
    PaletteData *paletteData = Heap_Alloc(heapID, sizeof(PaletteData));

    memset(paletteData, 0, sizeof(*paletteData));
    return paletteData;
}

void PaletteData_Free(PaletteData *paletteData)
{
    Heap_Free(paletteData);
}

void PaletteData_InitBuffer(PaletteData *paletteData, enum PaletteBufferID bufferID, void *unfaded, void *faded, u32 size)
{
    PaletteBuffer *buffer = &paletteData->buffers[bufferID];

    buffer->unfaded = unfaded;
    buffer->faded = faded;
    buffer->size = size;
}

void PaletteData_AllocBuffer(PaletteData *paletteData, enum PaletteBufferID bufferID, u32 size, enum HeapID heapID)
{
    void *unfaded = Heap_Alloc(heapID, size);
    void *faded = Heap_Alloc(heapID, size);

    PaletteData_InitBuffer(paletteData, bufferID, unfaded, faded, size);
}

void PaletteData_FreeBuffer(PaletteData *paletteData, enum PaletteBufferID bufferID)
{
    Heap_Free(paletteData->buffers[bufferID].unfaded);
    Heap_Free(paletteData->buffers[bufferID].faded);
}

u16 *PaletteData_GetUnfadedBuffer(PaletteData *palette, enum PaletteBufferID bufferID)
{
    return palette->buffers[bufferID].unfaded;
}

u16 *PaletteData_GetFadedBuffer(PaletteData *palette, enum PaletteBufferID bufferID)
{
    return palette->buffers[bufferID].faded;
}

/* Positions are in colours and sizes in bytes, here and below. */
void PaletteData_LoadBuffer(PaletteData *paletteData, const void *src, enum PaletteBufferID bufferID, u16 destStart, u16 srcSize)
{
    PaletteBuffer *buffer = &paletteData->buffers[bufferID];

    MI_CpuCopy16(src, buffer->unfaded + destStart, srcSize);
    MI_CpuCopy16(src, buffer->faded + destStart, srcSize);
}

void PaletteData_CopyBuffer(PaletteData *palette, enum PaletteBufferID srcBufferID, u16 srcStart,
    enum PaletteBufferID destBufferID, u16 destStart, u16 size)
{
    PaletteData_LoadBuffer(palette, palette->buffers[srcBufferID].unfaded + srcStart, destBufferID, destStart, size);
}

void PaletteData_LoadBufferFromHardware(PaletteData *paletteData, enum PaletteBufferID bufferID, u16 start, u32 size)
{
    const u16 *palette;

    switch (bufferID) {
    case PLTTBUF_MAIN_BG:
        palette = GetHardwareMainBgPaletteAddress();
        break;
    case PLTTBUF_SUB_BG:
        palette = GetHardwareSubBgPaletteAddress();
        break;
    case PLTTBUF_MAIN_OBJ:
        palette = GetHardwareMainObjPaletteAddress();
        break;
    case PLTTBUF_SUB_OBJ:
        palette = GetHardwareSubObjPaletteAddress();
        break;
    default:
        GF_ASSERT(FALSE);
        return;
    }
    PaletteData_LoadBuffer(paletteData, palette + start, bufferID, start, size);
}

/* ---- palettes from a file -------------------------------------------- */

void LoadPaletteFromFile(enum NarcID narcID, u32 narcMemberIdx, enum HeapID heapID, u32 size, u16 start, void *dest)
{
    NNSG2dPaletteData *colors;
    void *file = Graphics_GetPlttData(narcID, narcMemberIdx, &colors, heapID);

    MI_CpuCopy16((const u16 *)colors->pRawData + start, dest, size != 0 ? size : colors->szByte);
    Heap_Free(file);
}

/* A size of 0 is the whole file's. A tint of none is NULL. */
static void LoadFile(PaletteData *paletteData, enum NarcID narcID, u32 narcMemberIdx, enum HeapID heapID,
    enum PaletteBufferID bufferID, u32 srcSize, u16 destStart, u16 srcStart, const int *tint)
{
    NNSG2dPaletteData *colors;
    void *file = Graphics_GetPlttData(narcID, narcMemberIdx, &colors, heapID);
    u16 *src;

    GF_ASSERT(file != NULL);
    if (srcSize == 0) {
        srcSize = colors->szByte;
    }
    GF_ASSERT(tint != NULL || destStart * sizeof(u16) + srcSize <= paletteData->buffers[bufferID].size);

    src = (u16 *)colors->pRawData + srcStart;
    if (tint != NULL) {
        TintPalette(src, PALETTE_COLORS, tint[0], tint[1], tint[2]);
    }
    PaletteData_LoadBuffer(paletteData, src, bufferID, destStart, srcSize);
    Heap_Free(file);
}

void PaletteData_LoadBufferFromFile(PaletteData *paletteData, enum NarcID narcID, u32 narcMemberIdx, enum HeapID heapID,
    enum PaletteBufferID bufferID, u32 srcSize, u16 destStart, u16 srcStart)
{
    LoadFile(paletteData, narcID, narcMemberIdx, heapID, bufferID, srcSize, destStart, srcStart, NULL);
}

void PaletteData_LoadBufferFromFileStart(PaletteData *paletteData, enum NarcID narcID, u32 narcMemberIdx,
    enum HeapID heapID, enum PaletteBufferID bufferID, u32 srcSize, u16 destStart)
{
    LoadFile(paletteData, narcID, narcMemberIdx, heapID, bufferID, srcSize, destStart, 0, NULL);
}

void PaletteData_LoadBufferFromFileStartWithTint(PaletteData *paletteData, enum NarcID narcID, u32 narcMemberIdx,
    enum HeapID heapID, enum PaletteBufferID bufferID, u32 size, u16 start, int r, int g, int b)
{
    const int tint[] = { r, g, b };

    LoadFile(paletteData, narcID, narcMemberIdx, heapID, bufferID, size, start, 0, tint);
}

/* ---- fades ------------------------------------------------------------ */

/* An extended palette is 256 colours, and one bit still picks one. */
static int ColorsPerBit(int bufferID)
{
    return bufferID < PLTTBUF_EX_BEGIN ? PALETTE_COLORS : 256;
}

/* A bit for each palette the buffer has room for: a battle's sprites have 14. */
static u16 PalettesIn(const PaletteBuffer *buffer, int bufferID)
{
    u32 count = buffer->size / (ColorsPerBit(bufferID) * sizeof(u16));

    return count >= 16 ? 0xFFFF : (1 << count) - 1;
}

static void ShowFade(PaletteBuffer *buffer, int bufferID)
{
    const PaletteFadeControl *fade = &buffer->selected;
    int colors = ColorsPerBit(bufferID);

    for (int i = 0; i < 16; i++) {
        if (fade->unfadedMask >> i & 1) {
            BlendPalette(&buffer->unfaded[i * colors], &buffer->faded[i * colors], colors, fade->cur, fade->target);
        }
    }
}

/* Shows where the fade is, then moves it on for next time. */
static void StepFade(PaletteData *paletteData, int bufferID)
{
    PaletteBuffer *buffer = &paletteData->buffers[bufferID];
    PaletteFadeControl *fade = &buffer->selected;

    if (fade->waitStep < fade->wait) {
        fade->waitStep++;
        return;
    }
    fade->waitStep = 0;
    ShowFade(buffer, bufferID);
    if (fade->cur == fade->end) {
        paletteData->selectedBuffers &= ~(1 << bufferID);
    } else if (fade->sign) {
        fade->cur = fade->cur - fade->step < fade->end ? fade->end : fade->cur - fade->step;
    } else {
        fade->cur = fade->cur + fade->step > fade->end ? fade->end : fade->cur + fade->step;
    }
}

static void FadeTask(SysTask *task, void *data)
{
    PaletteData *paletteData = data;

    if (paletteData->forceExit == 1) {
        paletteData->forceExit = 0;
        paletteData->selectedBuffers = 0;
        paletteData->fadedBuffers = 0;
        paletteData->fadeInProgress = FALSE;
        SysTask_Done(task);
        return;
    }
    if (paletteData->selectedFlag != 1) {
        return;
    }
    paletteData->fadedBuffers = paletteData->selectedBuffers;
    for (int i = 0; i < PLTTBUF_MAX; i++) {
        if (paletteData->selectedBuffers >> i & 1) {
            StepFade(paletteData, i);
        }
    }
    if (paletteData->selectedBuffers == 0) {
        paletteData->fadeInProgress = FALSE;
        SysTask_Done(task);
    }
}

/*
 * Moves palettes from `cur` sixteenths of the way to `target` to `end`, two at
 * a time, `wait` frames apart; a wait below zero is that much more at a time.
 * FALSE when every buffer asked for is already fading.
 */
u8 PaletteData_StartFade(PaletteData *paletteData, u16 buffersToFade, u16 palettesToFade, s8 wait, u8 cur, u8 end, u16 target)
{
    u16 started = 0;

    for (int i = 0; i < PLTTBUF_MAX; i++) {
        PaletteFadeControl *fade = &paletteData->buffers[i].selected;

        if (!(buffersToFade >> i & 1) || (paletteData->selectedBuffers >> i & 1)) {
            continue;
        }
        fade->unfadedMask = palettesToFade & PalettesIn(&paletteData->buffers[i], i);
        fade->step = wait < 0 ? LEAST_STEP - wait : LEAST_STEP;
        fade->wait = wait < 0 ? 0 : wait;
        fade->waitStep = fade->wait;
        fade->cur = cur;
        fade->end = end;
        fade->target = target;
        fade->sign = cur >= end;
        started |= 1 << i;
    }
    if (started == 0) {
        return FALSE;
    }

    for (int i = 0; i < PLTTBUF_MAX; i++) {
        if (started >> i & 1) {
            StepFade(paletteData, i);
            paletteData->buffers[i].selected.waitStep = paletteData->buffers[i].selected.wait;
        }
    }
    /* Not until now: a fade that starts at its end has still to say so. */
    paletteData->selectedBuffers |= started;
    paletteData->fadedBuffers |= started;
    paletteData->selectedFlag = 1;
    if (!paletteData->fadeInProgress) {
        paletteData->fadeInProgress = TRUE;
        paletteData->forceExit = 0;
        SysTask_Start(FadeTask, paletteData, FADE_PRIORITY);
    }
    return TRUE;
}

static void CommitExtended(int bufferID, const PaletteBuffer *buffer)
{
    u32 size = buffer->size;

    switch (bufferID) {
    case PLTTBUF_MAIN_EX_BG_0:
    case PLTTBUF_MAIN_EX_BG_1:
    case PLTTBUF_MAIN_EX_BG_2:
    case PLTTBUF_MAIN_EX_BG_3:
        GX_BeginLoadBGExtPltt();
        GX_LoadBGExtPltt(buffer->faded, (bufferID - PLTTBUF_MAIN_EX_BG_0) * 0x2000, size);
        GX_EndLoadBGExtPltt();
        break;
    case PLTTBUF_SUB_EX_BG_0:
    case PLTTBUF_SUB_EX_BG_1:
    case PLTTBUF_SUB_EX_BG_2:
    case PLTTBUF_SUB_EX_BG_3:
        GXS_BeginLoadBGExtPltt();
        GXS_LoadBGExtPltt(buffer->faded, (bufferID - PLTTBUF_SUB_EX_BG_0) * 0x2000, size);
        GXS_EndLoadBGExtPltt();
        break;
    case PLTTBUF_MAIN_EX_OBJ:
        GX_BeginLoadOBJExtPltt();
        GX_LoadOBJExtPltt(buffer->faded, 0, size);
        GX_EndLoadOBJExtPltt();
        break;
    case PLTTBUF_SUB_EX_OBJ:
        GXS_BeginLoadOBJExtPltt();
        GXS_LoadOBJExtPltt(buffer->faded, 0, size);
        GXS_EndLoadOBJExtPltt();
        break;
    }
}

/* Puts the faded colours on the screen, for the frame's end. */
void PaletteData_CommitFadedBuffers(PaletteData *paletteData)
{
    /* Whatever its name says, this is what "auto transparent" does. */
    BOOL all = paletteData->autoTransparent;

    if (!all && paletteData->selectedFlag == 0) {
        return;
    }
    for (int i = 0; i < PLTTBUF_MAX; i++) {
        const PaletteBuffer *buffer = &paletteData->buffers[i];

        if (!all && !(paletteData->fadedBuffers >> i & 1)) {
            continue;
        }
        if (buffer->faded == NULL) {
            continue;
        }
        switch (i) {
        case PLTTBUF_MAIN_BG:
            GX_LoadBGPltt(buffer->faded, 0, buffer->size);
            break;
        case PLTTBUF_SUB_BG:
            GXS_LoadBGPltt(buffer->faded, 0, buffer->size);
            break;
        case PLTTBUF_MAIN_OBJ:
            GX_LoadOBJPltt(buffer->faded, 0, buffer->size);
            break;
        case PLTTBUF_SUB_OBJ:
            GXS_LoadOBJPltt(buffer->faded, 0, buffer->size);
            break;
        default:
            CommitExtended(i, buffer);
        }
    }
    paletteData->fadedBuffers = paletteData->selectedBuffers;
    if (paletteData->selectedBuffers == 0) {
        paletteData->selectedFlag = 0;
    }
}

u16 PaletteData_GetSelectedBuffersMask(PaletteData *paletteData)
{
    return paletteData->selectedBuffers;
}

void PaletteData_SetAutoTransparent(PaletteData *paletteData, BOOL val)
{
    paletteData->autoTransparent = val;
}

void PaletteData_SelectAll(PaletteData *paletteData, u8 val)
{
    paletteData->selectedFlag = val;
    paletteData->selectedBuffers = (1 << PLTTBUF_MAX) - 1;
}

/* ---- colours by hand --------------------------------------------------- */

/* `end` is past the last. */
void PaletteData_FillBufferRange(PaletteData *paletteData, enum PaletteBufferID bufferID, enum PaletteSelector selector,
    u16 fillVal, u16 start, u16 end)
{
    PaletteBuffer *buffer = &paletteData->buffers[bufferID];

    if (selector == PLTTSEL_UNFADED || selector == PLTTSEL_BOTH) {
        MI_CpuFill16(buffer->unfaded + start, fillVal, (end - start) * sizeof(u16));
    }
    if (selector == PLTTSEL_FADED || selector == PLTTSEL_BOTH) {
        MI_CpuFill16(buffer->faded + start, fillVal, (end - start) * sizeof(u16));
    }
}

u16 PaletteData_GetBufferIndexColor(PaletteData *paletteData, enum PaletteBufferID bufferID, enum PaletteSelector selector,
    u16 index)
{
    const PaletteBuffer *buffer = &paletteData->buffers[bufferID];

    switch (selector) {
    case PLTTSEL_UNFADED:
        return buffer->unfaded[index];
    case PLTTSEL_FADED:
        return buffer->faded[index];
    default:
        GF_ASSERT(FALSE);
        return 0;
    }
}

void PaletteData_Blend(PaletteData *paletteData, enum PaletteBufferID bufferID, u16 index, u16 size, u8 fraction, u16 target)
{
    PaletteBuffer *buffer = &paletteData->buffers[bufferID];

    GF_ASSERT(buffer->unfaded != NULL && buffer->faded != NULL);
    BlendPalette(&buffer->unfaded[index], &buffer->faded[index], size, fraction, target);
}

void PaletteData_BlendMulti(PaletteData *paletteData, enum PaletteBufferID bufferID, u16 toBlend, u8 fraction, u16 target)
{
    PaletteBuffer *buffer = &paletteData->buffers[bufferID];

    GF_ASSERT(buffer->unfaded != NULL && buffer->faded != NULL);
    BlendPalettes(buffer->unfaded, buffer->faded, toBlend, fraction, target);
}
