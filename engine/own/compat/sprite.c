/*
 * sprite.c -- lists of sprites, each showing an animation somewhere.
 *
 * Replaces the decompilation's src/sprite.c (engine/own/replaced.txt). Written
 * from include/sprite.h and its callers, and checked against the original's
 * results. The animations play and the frames are placed in engine/own/src
 * (own_player.c, own_art.c); what comes out goes on the DS's list of sprites
 * through the renderer's surfaces, which is render_oam.c's until phase 2 is
 * done with it.
 *
 * Frames and animations are read where the game has them, each time they are
 * shown: it frees them, and edits some. Sprites made of sprites (multi-cells)
 * are not here, because no file on the cartridge holds one.
 */
#include "sprite.h"

#include <nitro.h>
#include <nnsys.h>
#include <string.h>

#include "constants/graphics.h"

#include "heap.h"
#include "own_art.h"
#include "own_ds_art.h"
#include "system.h"

#define DEFAULT_ANIMS "data/clact_default.NANR"
#define NO_AFFINE 0xFFFE
#define PALETTE_BYTES 0x20
#define DEEP_PALETTE_BYTES 0x200

enum {
    OWN_PRIORITY = NNS_G2D_RND_OVERWRITE_PRIORITY,
    OWN_PALETTE = NNS_G2D_RND_OVERWRITE_PLTTNO,
    OWN_MOSAIC = NNS_G2D_RND_OVERWRITE_MOSAIC,
    OWN_MODE = NNS_G2D_RND_OVERWRITE_OBJMODE,
    OWN_PALETTE_OFFSET = NNS_G2D_RND_OVERWRITE_PLTTNO_OFFS,
};

/* What a Sprite's animData holds. */
struct showing {
    const NNSG2dCellDataBank *cells;
    const NNSG2dCellAnimBankData *anims;
    const NNSG2dAnimSequence *anim;
    struct own_player player;
    u32 transfer; /* for one whose tiles are copied in as its frames come up */
};

typedef char ShowingFits[sizeof(struct showing) <= sizeof(((Sprite *)0)->animData) ? 1 : -1];

static struct showing *Showing(const Sprite *sprite)
{
    return (struct showing *)sprite->animData;
}

/* ---- the game's animations as ours --------------------------------------- */

static int Ticks(const void *of, int step)
{
    return ((const NNSG2dAnimSequence *)of)->pAnmFrameArray[step].frames;
}

static struct own_timeline Timeline(const NNSG2dAnimSequence *anim)
{
    return (struct own_timeline) {
        .mode = (enum own_play_mode)(anim->playMode - NNS_G2D_ANIMATIONPLAYMODE_FORWARD), .steps = anim->numFrames,
        .again = anim->loopStartFrameIdx, .ticks = Ticks, .of = anim
    };
}

/* Which cell the step shows, and how. */
static int Step(const struct showing *s, struct own_pose *pose)
{
    const void *content = s->anim->pAnmFrameArray[s->player.shown].pContent;

    *pose = (struct own_pose) { .scale_x = FX32_ONE, .scale_y = FX32_ONE };
    switch (NNS_G2dGetAnimSequenceElementType(s->anim)) {
    case NNS_G2D_ANIMELEMENT_INDEX_SRT: {
        const NNSG2dAnimDataSRT *all = content;

        *pose = (struct own_pose) { all->px, all->py, TRUE, all->rotZ, all->sx, all->sy };
        break;
    }
    case NNS_G2D_ANIMELEMENT_INDEX_T: {
        const NNSG2dAnimDataT *moved = content;

        pose->x = moved->px;
        pose->y = moved->py;
        break;
    }
    default:
        break;
    }
    return *(const u16 *)content;
}

static const NNSG2dCellData *Cell(const NNSG2dCellDataBank *cells, int index)
{
    u32 size = NNSi_G2dCellBankHasBR(cells) ? sizeof(NNSG2dCellDataWithBR) : sizeof(NNSG2dCellData);

    return index < cells->numCells ? (const NNSG2dCellData *)((const u8 *)cells->pCellDataArrayHead + index * size)
                                   : NULL;
}

/* Asks for the tiles of the frame that has come up. */
static void FetchTiles(const Sprite *sprite)
{
    struct showing *s = Showing(sprite);
    struct own_pose pose;

    if (sprite->type == CELL_ANIM_TYPE_VRAM_CELL) {
        const NNSG2dCellVramTransferData *from = NNSi_G2dGetCellVramTransferData(s->cells, Step(s, &pose));

        NNS_G2dSetCellTransferStateRequested(s->transfer, from->srcDataOffset, from->szByte);
    }
}

static const NNSG2dAnimSequence *FindAnim(const NNSG2dCellAnimBankData *anims, u32 index)
{
    return index < anims->numSequences ? &anims->pSequenceArrayHead[index] : NULL;
}

static void StartAnim(Sprite *sprite, u32 index)
{
    struct showing *s = Showing(sprite);
    struct own_timeline line;

    s->anim = FindAnim(s->anims, index);
    GF_ASSERT(s->anim != NULL);
    line = Timeline(s->anim);
    own_player_start(&s->player, &line);
    FetchTiles(sprite);
}

/* ---- lists --------------------------------------------------------------- */

SpriteList *SpriteList_New(const SpriteListParams *params)
{
    SpriteList *list = Heap_Alloc(params->heapID, sizeof(SpriteList));

    list->capacity = params->maxElements;
    list->renderer = params->renderer;
    list->sprites = Heap_Alloc(params->heapID, params->maxElements * sizeof(Sprite));
    list->freeSprites = Heap_Alloc(params->heapID, params->maxElements * sizeof(Sprite *));
    list->freeSpriteHead = 0;
    for (int i = 0; i < params->maxElements; i++) {
        memset(&list->sprites[i], 0, sizeof(Sprite));
        Sprite_Reset(&list->sprites[i]);
        list->freeSprites[i] = &list->sprites[i];
    }
    memset(&list->sentinelData, 0, sizeof(Sprite));
    Sprite_Reset(&list->sentinelData);
    list->sentinelData.prev = list->sentinelData.next = &list->sentinelData;

    /* For sprites that come without animations: one still picture. */
    list->rawAnimData = ReadFileToHeap(params->heapID, DEFAULT_ANIMS);
    NNS_G2dGetUnpackedAnimBank(list->rawAnimData, &list->defaultAnimBank);
    list->active = TRUE;
    return list;
}

BOOL SpriteList_DeleteAll(SpriteList *list)
{
    if (list == NULL) {
        return FALSE;
    }
    while (list->sentinelData.next != &list->sentinelData) {
        Sprite_Delete(list->sentinelData.next);
    }
    return TRUE;
}

BOOL SpriteList_Delete(SpriteList *list)
{
    if (list == NULL) {
        return FALSE;
    }
    SpriteList_DeleteAll(list);
    Heap_Free(list->rawAnimData);
    Heap_Free(list->freeSprites);
    Heap_Free(list->sprites);
    Heap_Free(list);
    return TRUE;
}

BOOL SpriteList_SetActive(SpriteList *list, u8 active)
{
    if (list == NULL) {
        return FALSE;
    }
    list->active = active;
    return TRUE;
}

void Sprite_Reset(Sprite *sprite)
{
    *sprite = (Sprite) { .type = CELL_ANIM_TYPE_NONE };
    NNS_G2dInitImageProxy(&sprite->imageProxy);
    NNS_G2dInitImagePaletteProxy(&sprite->paletteProxy);
}

/* Nearer ones first, and after the others of the same priority. */
static void Insert(SpriteList *list, Sprite *sprite)
{
    Sprite *next = list->sentinelData.next;

    while (next != &list->sentinelData && next->priority <= sprite->priority) {
        next = next->next;
    }
    sprite->next = next;
    sprite->prev = next->prev;
    next->prev->next = sprite;
    next->prev = sprite;
}

static void Remove(Sprite *sprite)
{
    sprite->prev->next = sprite->next;
    sprite->next->prev = sprite->prev;
}

/* Which of the display's palettes the sprite's first one was loaded to. */
static u32 LoadedPalette(const Sprite *sprite)
{
    u32 at = NNS_G2dGetImagePaletteLocation(&sprite->paletteProxy, sprite->vramType);

    if (sprite->paletteProxy.bExtendedPlt) {
        return at / DEEP_PALETTE_BYTES;
    }
    /* Without those, 256 colours are all there are, and so the first palette. */
    return sprite->paletteProxy.fmt == GX_TEXFMT_PLTT256 ? 0 : at / PALETTE_BYTES;
}

Sprite *SpriteList_AddAffine(const AffineSpriteListTemplate *template)
{
    const SpriteResourcesHeader *from = template->resourceData;
    SpriteList *list = template->list;
    struct showing *s;
    Sprite *sprite;

    if (list->freeSpriteHead >= list->capacity) {
        return NULL;
    }
    GF_ASSERT(from->multiCellBank == NULL);
    sprite = list->freeSprites[list->freeSpriteHead++];
    s = Showing(sprite);

    sprite->list = list;
    sprite->imageProxy = *from->imageProxy;
    sprite->paletteProxy = *from->paletteProxy;
    sprite->position = template->position;
    sprite->affineTranslation = (VecFx32) { 0, 0, 0 };
    sprite->affineScale = template->affineScale;
    sprite->affineZRotation = template->affineZRotation;
    sprite->affineOverwriteMode = AFFINE_OVERWRITE_MODE_NONE;
    sprite->flip = 0;
    sprite->overwriteFlags = OWN_PRIORITY;
    sprite->explicitMosaic = FALSE;
    sprite->explicitOamMode = GX_OAM_MODE_NORMAL;
    sprite->explicitPriority = from->priority;
    sprite->priority = template->priority;
    sprite->vramType = template->vramType;
    sprite->draw = TRUE;
    sprite->animate = FALSE;
    sprite->animSpeed = FX32_CONST(2);
    sprite->activeAnimID = 0;
    sprite->type = from->isVRamTransfer ? CELL_ANIM_TYPE_VRAM_CELL : CELL_ANIM_TYPE_CELL;

    s->cells = from->cellBank;
    s->anims = from->cellAnimBank != NULL ? from->cellAnimBank : list->defaultAnimBank;
    s->player = (struct own_player) { .speed = OWN_TICK };
    if (sprite->type == CELL_ANIM_TYPE_VRAM_CELL) {
        s->transfer = NNS_G2dGetNewCellTransferStateHandle();
        NNSi_G2dInitCellTransferState(s->transfer, NNS_G2D_VRAM_ADDR_NONE,
            NNS_G2dGetImageLocation(&sprite->imageProxy, NNS_G2D_VRAM_TYPE_2DMAIN),
            NNS_G2dGetImageLocation(&sprite->imageProxy, NNS_G2D_VRAM_TYPE_2DSUB),
            NNS_G2dGetSizeRequiredVramTransferCellDataBank(s->cells), from->charData->pRawData, NULL,
            from->charData->szByte);
    }
    StartAnim(sprite, 0);
    sprite->explicitPalette = LoadedPalette(sprite);
    Sprite_SetExplicitPaletteOffset(sprite, sprite->explicitPalette);
    Insert(list, sprite);
    return sprite;
}

Sprite *SpriteList_Add(const SpriteListTemplate *template)
{
    const AffineSpriteListTemplate all = {
        .list = template->list, .resourceData = template->resourceData, .position = template->position,
        .affineScale = { FX32_ONE, FX32_ONE, FX32_ONE }, .affineZRotation = 0, .priority = template->priority,
        .vramType = template->vramType, .heapID = template->heapID
    };

    return SpriteList_AddAffine(&all);
}

void Sprite_Delete(Sprite *sprite)
{
    SpriteList *list = sprite->list;

    if (sprite->type == CELL_ANIM_TYPE_NONE) {
        return;
    }
    if (sprite->type == CELL_ANIM_TYPE_VRAM_CELL) {
        NNS_G2dFreeCellTransferStateHandle(Showing(sprite)->transfer);
    }
    Remove(sprite);
    list->freeSprites[--list->freeSpriteHead] = sprite;
    Sprite_Reset(sprite);
}

/* ---- drawing ------------------------------------------------------------- */

/* The part with what the sprite says in place of the artist. */
static struct own_part Part(const Sprite *sprite, const NNSG2dCellOAMAttrData *from)
{
    const u16 settings[3] = { from->attr0, from->attr1, from->attr2 };
    struct own_part part = own_ds_part(settings, 32);

    if (sprite->overwriteFlags & OWN_PRIORITY) {
        part.priority = sprite->explicitPriority;
    }
    if (sprite->overwriteFlags & OWN_PALETTE) {
        part.palette = sprite->explicitPalette;
    }
    if (sprite->overwriteFlags & OWN_PALETTE_OFFSET) {
        part.palette += sprite->explicitPaletteOffset;
    }
    if (sprite->overwriteFlags & OWN_MOSAIC) {
        part.blocky = sprite->explicitMosaic;
    }
    return part;
}

/* One surface's part of a sprite, on the DS's list. */
static void DrawOn(const Sprite *sprite, const NNSG2dRenderSurface *surface, const NNSG2dCellData *cell,
    const struct own_spot *spot, int firstTile)
{
    struct own_spot here = *spot;
    u16 turns[4];
    int known = 0;

    here.x -= surface->viewRect.posTopLeft.x;
    here.y -= surface->viewRect.posTopLeft.y;
    for (int i = 0; i < cell->numOAMAttrs; i++) {
        const NNSG2dCellOAMAttrData *from = &cell->pOamAttrArray[i];
        const struct own_part part = Part(sprite, from);
        const struct own_sprite placed = own_place_part(&part, &here, sprite->affineOverwriteMode,
            sprite->flip & NNS_G2D_RENDERERFLIP_H, sprite->flip & NNS_G2D_RENDERERFLIP_V);
        GXOamAttr oam = { 0 };
        u16 turn = NO_AFFINE;

        oam.attr0 = (from->attr0 & 0xEC00) | (placed.y & 255) | part.blocky << 12;
        oam.attr1 = (from->attr1 & 0xC000) | (placed.x & 511);
        oam.attr2 = ((from->attr2 + firstTile) & 1023) | (part.priority & 3) << 10 | (part.palette & 15) << 12;
        if (sprite->overwriteFlags & OWN_MODE) {
            oam.attr0 = (oam.attr0 & ~0x0C00) | sprite->explicitOamMode << 10;
        }
        if (placed.turned) {
            /* The same turn for all that are mirrored alike. */
            const int alike = part.flip_x | part.flip_y << 1;

            if (!(known >> alike & 1)) {
                const MtxFx22 mtx = { placed.xx << 4, placed.xy << 4, placed.yx << 4, placed.yy << 4 };

                turns[alike] = surface->pFuncOamAffineRegister(&mtx);
                known |= 1 << alike;
            }
            turn = turns[alike];
            oam.attr0 |= placed.box_width > placed.cols * OWN_TILE_SIZE ? 0x300 : 0x100;
        } else {
            oam.attr1 |= placed.flip_x << 12 | placed.flip_y << 13;
            if (part.turns) {
                /* Made to be turned, and nothing turns it: it goes as it is,
                 * with whichever turn the artist's tool named. */
                oam.attr0 |= from->attr0 & 0x300;
                oam.attr1 |= from->attr1 & 0x0E00;
            }
        }
        surface->pFuncOamRegister(&oam, turn, placed.turned && (oam.attr0 & 0x200));
    }
}

static void DrawSprite(const SpriteList *list, const Sprite *sprite)
{
    const struct showing *s = Showing(sprite);
    const u32 flip = sprite->affineOverwriteMode == AFFINE_OVERWRITE_MODE_NONE ? sprite->flip : 0;
    struct own_spot spot = own_spot_at(sprite->position.x, sprite->position.y);
    struct own_pose pose;
    const NNSG2dCellData *cell = Cell(s->cells, Step(s, &pose));
    struct own_spot seen;
    MtxFx32 mtx;

    if (cell == NULL) {
        return;
    }
    if (sprite->affineOverwriteMode != AFFINE_OVERWRITE_MODE_NONE) {
        own_spot_move(&spot, sprite->affineTranslation.x, sprite->affineTranslation.y);
        own_spot_scale(&spot, sprite->affineScale.x, sprite->affineScale.y);
        own_spot_turn(&spot, sprite->affineZRotation);
        own_spot_move(&spot, -sprite->affineTranslation.x, -sprite->affineTranslation.y);
    }
    own_spot_pose(&spot, &pose, flip & NNS_G2D_RENDERERFLIP_H, flip & NNS_G2D_RENDERERFLIP_V);
    /* Whether it can be seen is asked as if a mirrored one were turned too. */
    seen = spot;
    if (flip != 0 && pose.turns) {
        own_spot_turn(&seen, pose.turn);
        own_spot_scale(&seen, pose.scale_x, pose.scale_y);
    }
    mtx = (MtxFx32) { ._00 = seen.xx, ._01 = seen.yx, ._10 = seen.xy, ._11 = seen.yy, ._20 = seen.x, ._21 = seen.y };

    for (const NNSG2dRenderSurface *on = list->renderer->pTargetSurfaceList; on != NULL; on = on->pNextSurface) {
        const NNS_G2D_VRAM_TYPE screen = on->type == NNS_G2D_SURFACETYPE_MAIN2D ? NNS_G2D_VRAM_TYPE_2DMAIN
                                                                                : NNS_G2D_VRAM_TYPE_2DSUB;
        u32 at;

        if (!on->bActive || (on->pFuncVisibilityCulling != NULL && !on->pFuncVisibilityCulling(cell, &mtx, &on->viewRect))) {
            continue;
        }
        at = NNS_G2dGetImageLocation(&sprite->imageProxy, screen);
        DrawOn(sprite, on, cell, &spot, at >> (5 + (sprite->imageProxy.attr.mappingType >> 20 & 3)));
        if (sprite->type == CELL_ANIM_TYPE_VRAM_CELL) {
            NNSi_G2dSetVramTransferCellDrawnFlag(s->transfer, screen, TRUE);
        }
    }
}

void SpriteList_Update(const SpriteList *list)
{
    if (list == NULL || !list->active) {
        return;
    }
    for (Sprite *sprite = list->sentinelData.next; sprite != &list->sentinelData; sprite = sprite->next) {
        if (sprite->draw) {
            DrawSprite(list, sprite);
        }
        if (sprite->animate) {
            Sprite_UpdateAnim(sprite, sprite->animSpeed);
        }
    }
}

/* The port draws a list so on a frame its owner sits out (pc/src/pc_tick.c):
 * its animations wait for the owner. */
void pc_sprite_list_draw(const SpriteList *list)
{
    if (list == NULL || !list->active) {
        return;
    }
    for (Sprite *sprite = list->sentinelData.next; sprite != &list->sentinelData; sprite = sprite->next) {
        if (sprite->draw) {
            DrawSprite(list, sprite);
        }
    }
}

/* ---- where it is --------------------------------------------------------- */

void Sprite_SetPosition(Sprite *sprite, const VecFx32 *position)
{
    sprite->position = *position;
}

const VecFx32 *Sprite_GetPosition(const Sprite *sprite)
{
    return &sprite->position;
}

void Sprite_SetAffineTranslation(Sprite *sprite, const VecFx32 *translation)
{
    sprite->affineTranslation = *translation;
}

/* The DS does not mirror what it turns, so asking for either gives up the other. */
void Sprite_SetAffineOverwriteMode(Sprite *sprite, enum AffineOverwriteMode mode)
{
    sprite->affineOverwriteMode = mode;
}

void Sprite_SetFlipMode(Sprite *sprite, u32 mode)
{
    sprite->flip = mode;
    sprite->affineOverwriteMode = AFFINE_OVERWRITE_MODE_NONE;
}

void Sprite_SetAffineScale(Sprite *sprite, const VecFx32 *scale)
{
    sprite->affineScale = *scale;
}

void Sprite_SetAffineScaleEx(Sprite *sprite, const VecFx32 *scale, enum AffineOverwriteMode mode)
{
    Sprite_SetAffineScale(sprite, scale);
    Sprite_SetAffineOverwriteMode(sprite, mode);
}

const VecFx32 *Sprite_GetAffineScale(const Sprite *sprite)
{
    return &sprite->affineScale;
}

void Sprite_SetAffineZRotation(Sprite *sprite, u16 angle)
{
    sprite->affineZRotation = angle;
}

void Sprite_SetAffineZRotationEx(Sprite *sprite, u16 angle, enum AffineOverwriteMode mode)
{
    Sprite_SetAffineZRotation(sprite, angle);
    Sprite_SetAffineOverwriteMode(sprite, mode);
}

u16 Sprite_GetAffineZRotation(const Sprite *sprite)
{
    return sprite->affineZRotation;
}

void Sprite_SetPriority(Sprite *sprite, u32 priority)
{
    sprite->priority = priority;
    Remove(sprite);
    Insert(sprite->list, sprite);
}

u32 Sprite_GetPriority(const Sprite *sprite)
{
    return sprite->priority;
}

void Sprite_SetExplicitPriority(Sprite *sprite, u8 priority)
{
    sprite->explicitPriority = priority;
}

u8 Sprite_GetExplicitPriority(const Sprite *sprite)
{
    return sprite->explicitPriority;
}

/* ---- how it looks -------------------------------------------------------- */

void Sprite_SetDrawFlag(Sprite *sprite, BOOL draw)
{
    GF_ASSERT(draw == TRUE || draw == FALSE);
    sprite->draw = draw;
}

BOOL Sprite_GetDrawFlag(const Sprite *sprite)
{
    return sprite->draw;
}

static void Overwrite(Sprite *sprite, u8 on, u8 off)
{
    sprite->overwriteFlags = (sprite->overwriteFlags & ~off) | on;
}

/* A palette of its own, or so many on from the artist's: not both. */
void Sprite_SetExplicitPalette(Sprite *sprite, u32 palette)
{
    sprite->explicitPalette = palette;
    Overwrite(sprite, OWN_PALETTE, OWN_PALETTE_OFFSET);
}

void Sprite_SetExplicitPaletteOffset(Sprite *sprite, u32 offset)
{
    sprite->explicitPaletteOffset = offset;
    Overwrite(sprite, OWN_PALETTE_OFFSET, OWN_PALETTE);
}

/* The same, counted from the first palette it was loaded with. */
void Sprite_SetExplicitPaletteWithOffset(Sprite *sprite, u32 palette)
{
    Sprite_SetExplicitPalette(sprite, palette + LoadedPalette(sprite));
}

void Sprite_SetExplicitPaletteOffsetAutoAdjust(Sprite *sprite, u32 offset)
{
    Sprite_SetExplicitPaletteOffset(sprite, offset + LoadedPalette(sprite));
}

u32 Sprite_GetExplicitPalette(const Sprite *sprite)
{
    return sprite->explicitPalette;
}

u32 Sprite_GetExplicitPaletteOffset(const Sprite *sprite)
{
    return sprite->explicitPaletteOffset;
}

/* Setting one of these two to nothing gives the choice back to the artist, but
 * only if the sprite had taken it: otherwise the sprite takes it, as nothing. */
static void OverwriteOrGiveBack(Sprite *sprite, u8 flag, BOOL something)
{
    BOOL on = something || !(sprite->overwriteFlags & flag);

    Overwrite(sprite, on ? flag : 0, flag);
}

void Sprite_SetMosaicFlag(Sprite *sprite, BOOL mosaic)
{
    sprite->explicitMosaic = mosaic;
    OverwriteOrGiveBack(sprite, OWN_MOSAIC, mosaic);
}

void Sprite_SetExplicitOAMMode(Sprite *sprite, GXOamMode mode)
{
    sprite->explicitOamMode = mode;
    OverwriteOrGiveBack(sprite, OWN_MODE, mode != GX_OAM_MODE_NORMAL);
}

void Sprite_SetImageProxy(Sprite *sprite, const NNSG2dImageProxy *imageProxy)
{
    sprite->imageProxy = *imageProxy;
}

NNSG2dImageProxy *Sprite_GetImageProxy(Sprite *sprite)
{
    return &sprite->imageProxy;
}

NNSG2dImagePaletteProxy *Sprite_GetPaletteProxy(Sprite *sprite)
{
    return &sprite->paletteProxy;
}

enum NNS_G2D_VRAM_TYPE Sprite_GetVRamType(const Sprite *sprite)
{
    return sprite->vramType;
}

/* ---- its animation ------------------------------------------------------- */

void Sprite_SetAnimateFlag(Sprite *sprite, BOOL animate)
{
    sprite->animate = animate;
}

BOOL Sprite_GetAnimateFlag(const Sprite *sprite)
{
    return sprite->animate;
}

void Sprite_SetAnimSpeed(Sprite *sprite, fx32 speed)
{
    sprite->animSpeed = speed;
}

u32 Sprite_GetAnimCount(const Sprite *sprite)
{
    return Showing(sprite)->anims->numSequences;
}

void Sprite_SetAnim(Sprite *sprite, u32 animID)
{
    sprite->activeAnimID = animID;
    StartAnim(sprite, animID);
}

void Sprite_SetAnimNoRestart(Sprite *sprite, u32 animID)
{
    if (sprite->activeAnimID != animID) {
        Sprite_SetAnim(sprite, animID);
    }
}

void Sprite_RestartAnim(Sprite *sprite)
{
    struct showing *s = Showing(sprite);
    const struct own_timeline line = Timeline(s->anim);

    own_player_rewind(&s->player, &line);
    s->player.playing = true;
    own_player_go_to(&s->player, &line, 0);
    own_player_advance(&s->player, &line, 0);
    FetchTiles(sprite);
}

u32 Sprite_GetActiveAnim(const Sprite *sprite)
{
    return sprite->activeAnimID;
}

void Sprite_UpdateAnim(Sprite *sprite, fx32 frames)
{
    struct showing *s = Showing(sprite);
    const struct own_timeline line = Timeline(s->anim);

    if (own_player_advance(&s->player, &line, frames)) {
        FetchTiles(sprite);
    }
}

void Sprite_SetAnimFrame(Sprite *sprite, u16 frame)
{
    struct showing *s = Showing(sprite);

    if (frame < s->anim->numFrames) {
        const struct own_timeline line = Timeline(s->anim);

        own_player_go_to(&s->player, &line, frame);
        FetchTiles(sprite);
    }
}

u16 Sprite_GetAnimFrame(const Sprite *sprite)
{
    return Showing(sprite)->player.step;
}

BOOL Sprite_IsAnimated(Sprite *sprite)
{
    return Showing(sprite)->player.playing;
}

/* A number the artist left with a step, or 0. */
u32 Sprite_GetUserAttrForAnimFrame(const Sprite *sprite, u32 animID, u32 frame)
{
    const NNSG2dUserExAnimAttrBank *marks = NNS_G2dGetUserExAnimAttrBank(Showing(sprite)->anims);
    const NNSG2dUserExAnimSequenceAttr *anim;
    const NNSG2dUserExAnimFrameAttr *step;

    if (marks == NULL || (anim = NNS_G2dGetUserExAnimSequenceAttr(marks, animID)) == NULL
        || (step = NNS_G2dGetUserExAnimFrameAttr(anim, frame)) == NULL) {
        return 0;
    }
    return NNS_G2dGetUserExAnimFrmAttrValue(step);
}

u32 Sprite_GetUserAttrForCurrentAnimFrame(const Sprite *sprite)
{
    return Sprite_GetUserAttrForAnimFrame(sprite, Sprite_GetActiveAnim(sprite), Sprite_GetAnimFrame(sprite));
}

/* ---- the whole display --------------------------------------------------- */

static void ClearDisplay(enum HeapID heapID, void (*load)(const void *src, u32 offset, u32 size))
{
    /* This in every setting is a sprite that is off, and below the screen. */
    const u16 off = GX_OAM_EFFECT_NODISPLAY | HW_LCD_HEIGHT;
    u16 *none = Heap_Alloc(heapID, HW_OAM_SIZE);

    for (u32 i = 0; i < HW_OAM_SIZE / sizeof(u16); i++) {
        none[i] = off;
    }
    DC_FlushRange(none, HW_OAM_SIZE);
    load(none, 0, HW_OAM_SIZE);
    Heap_Free(none);
}

void Utility_Clear2DMainOAM(enum HeapID heapID)
{
    ClearDisplay(heapID, GX_LoadOAM);
}

void Utility_Clear2DSubOAM(enum HeapID heapID)
{
    ClearDisplay(heapID, GXS_LoadOAM);
}
