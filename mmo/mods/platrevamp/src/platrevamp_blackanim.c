/*
 * platrevamp_blackanim.c -- Black's battle sprite loop, composed live.
 *
 * A Gen 5 battle sprite is not a picture. It is a character map, a bank of
 * cells over it, a cell animation for each moving part, and a multi-cell that
 * says which part sits where; the console composes those every frame and the
 * motion is mostly INSIDE the long multi-cell frames, where every part runs
 * its own sequence (mmo/docs/ASSETS.md, "Black's loops"). A fill bakes eight
 * samples of one period into a strip in pl_pokegra, which every reader of a
 * sheet can show; played as a loop, eight frames over seven seconds is a
 * slideshow. So the fill also copies the cartridge's own banks, decompressed,
 * into mmo_anim.narc (tools/portsprites.py, ANIM_NARC: twelve members a
 * species by engine id), and this file composes the picture at the current
 * tick straight into the page the sprite manager is about to upload, at every
 * tick the picture can change. Nothing here is a sample of anything: it is the
 * same arithmetic NitroSystem's g2d does on the console, with the two things
 * a console does with OAM hardware done here by hand -- a double-size affine
 * OBJ sits half a size in from its stored corner, and the lower OBJ index is
 * in front (both measured 2026-08-31, mmo/docs/ASSETS.md).
 *
 * The placement of a face in its frame is the bake's rule, applied here over
 * the whole loop rather than the eight samples the fill wrote: the resting
 * keyframe scaled down only when it does not fit, seated by the species' own
 * height byte so the engine's feet land where the fill put them, and cut at
 * the edges where a keyframe travels past them. It is the fill's own body,
 * shared (blackcompose.h), rather than a second copy that agrees for now. The
 * frame itself comes from the page layout the sprite manager draws through
 * (platrevamp_spriteframe.c): the cartridge's 80x80, or 128x88 in a single
 * battle, where a wing that the cartridge's frame cut off fits.
 *
 * Provenance: the bank formats are NitroSystem's (subprojects/NitroSystem in
 * the engine checkout, g2d_Cell_data.h, g2d_Animation_data.h,
 * g2d_MultiCell_data.h); the composition mirrors tools/portsprites.py, which
 * mirrors g2d_MultiCellAnimation.c and g2d_CellAnimation.c.
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef PLATREVAMP_BLACKANIM_HARNESS
#include "pokemon_sprite.h"
#include "system.h"

#include "pc_modfs.h"
#endif

/*
 * THE COMPOSING AND THE PLACING ARE SHARED. The Nitro readers, frame_at,
 * compose_cell and compose moved to mmo/src/blackcompose.c so the fill that
 * BAKES a strip and this file that draws one LIVE cannot drift into composing
 * differently, and the change map, the box, the fit and the frame layout
 * followed them when the fill stopped being Python. What stayed here is
 * everything engine-facing: modfs, the slot table, the upload. The canvas and
 * the box compose() sets are that file's.
 */
#include "blackcompose.h"

#define read_charmap    mmo_black_read_charmap
#define read_cells      mmo_black_read_cells
#define read_anims      mmo_black_read_anims
#define read_multicells mmo_black_read_multicells
#define compose         mmo_black_compose
#define s_canvas        mmo_black_canvas
#define s_cminx         mmo_black_minx
#define s_cminy         mmo_black_miny
#define s_cmaxx         mmo_black_maxx
#define s_cmaxy         mmo_black_maxy

#define ANIM_NARC        "poketool/pokegra/mmo_anim.narc"
#define POKEGRA_NARC     "poketool/pokegra/pl_pokegra.narc"
#define ANIM_STRIDE      12
#define POKEGRA_STRIDE   6
#define FRAME            80          /* the cartridge's frame, and the harness's */
#define FRAME_MAX_W      128         /* the widest frame a layout draws through */
#define FRAME_MAX_H      88
#define HEIGHT_NARC      "poketool/pokegra/height.narc"
#define ROW_BYTES        80          /* one 160-pixel row of a pair, 4bpp */
#define HALF_BYTES       40
#define PAIR_BYTES       6400

static struct face s_face[MAX_MON_SPRITES];

/* WHAT compose() JUST DREW, as the box of canvas pixels it actually set.
 *
 * place() used to find this by reading all 102,400 pixels of the canvas after
 * every one of its 128 sampled keyframes -- thirteen million tests for one
 * face, paid the first time a ported species is drawn and again whenever the
 * frame size changes, which a battle does at 80 -> 128x88. That is the frame
 * the RG556 lost when a Gen 5 package went on it: 8-26 ms a face on a desktop
 * (tests/blackanim_harness.c over the real fill), 30-100 ms on an A55, mid-run
 * and invisible to every span because it is our own arithmetic rather than a
 * read. The compositor already knows where it wrote. The canvas and the box
 * are blackcompose.c's; only the laid-out frame below is this file's. */
static u8 s_frame[FRAME_MAX_W * FRAME_MAX_H];

/* Still wanted here for the palette load() reads; the rest of the decoding
 * went with the composer. */
static u16 rd16(const u8 *p) { return (u16)(p[0] | p[1] << 8); }

static u8 *member(unsigned index, u32 *out_size)
{
    unsigned size = 0;
    u8 *buf;

    if (!pc_modfs_member_stat(ANIM_NARC, index, &size) || size == 0)
        return NULL;
    buf = malloc(size);
    if (buf == NULL)
        return NULL;
    if (!pc_modfs_member_read(ANIM_NARC, index, buf, 0, size)) {
        free(buf);
        return NULL;
    }
    *out_size = size;
    return buf;
}

/*
 * THE PLACEMENT IS THE COMPOSER'S NOW, and so is the change map.
 *
 * place(), frame_of(), nearest_colour() and mark_changes() were this file's
 * while the fill that bakes a strip was Python; they moved into
 * mmo/src/blackcompose.c when the fill became C, because the two are one rule
 * -- the loop boxed, fitted to a frame and seated on the height byte -- and a
 * rule kept in two languages is what let the strip in the package and the loop
 * drawn over it be measured differently. The fill boxes the eight keyframes it
 * is about to write and computes the byte; this file boxes the whole loop and
 * is handed that byte back out of height.narc, which is why mmo_black_box
 * takes the ticks the caller means.
 */
#define mark_changes  mmo_black_marks
#define place         mmo_black_place
#define frame_of(f)   mmo_black_frame((f), s_frame)

/* --------------------------------------------------------- the loop's clock
 *
 * BLACK'S TICK IS A SIXTIETH OF A SECOND AND A BATTLE HERE RUNS AT THIRTY.
 * The durations in these banks are NitroSystem's own units. Over all 649
 * species the modal cell animation frame holds for 6 ticks (173,399 of
 * 367,331 frames), which is a tenth of a second at sixty and a fifth at
 * thirty, and about one frame in fifty holds for 1 or 2, which can mean
 * nothing at all at thirty. This game's loop waits for two vblanks a tick
 * (src/main.c) everywhere the sprite manager draws: PC_FIELD_HZ=60 marks
 * the counter for the FIELD application alone, and a battle, a summary
 * screen, a box, an evolution and a hatch are each an application of their
 * own, so all of them keep the console's thirty. Advancing one tick per
 * drawn frame, as this did, played every Gen 5 sprite at half Black's rate
 * -- which is not merely slow, it is the rate the cartridge keeps for a
 * battler whose HP bar has gone red, so every sprite in the game wore the
 * hurt one's pace.
 *
 * So a step is the vblanks that actually passed since this slot last
 * advanced -- two in a battle, one if a battle ever ticks once a vblank,
 * more across a hitch, and never so many that a load teleports the loop --
 * and the halving goes back where Black has it, on the battlers the fight
 * names below. Measured 2026-09-13: a wild fight under PC_FIELD_HZ=60
 * handed the geometry engine a new list on 150 of every 300 frames from
 * its first frame to its last, while the overworld behind it ran at sixty.
 */
#define MAX_STEP 4 /* a hitch or a load must not teleport the loop */

static struct pace {
    u32 vblank; /* the count this slot last advanced on */
    u32 carry;  /* the odd vblank a halved step leaves behind */
} s_pace[MAX_MON_SPRITES];

static unsigned s_lowhp; /* the battlers in the red, by sprite slot */

#ifdef PLATREVAMP_BLACKANIM_HARNESS
static u32 vblank_count(void) { return 0; }
#else
static u32 vblank_count(void) { return gSystem.vblankCounter; }
#endif

/* WHICH BATTLERS ARE IN THE RED, said by the fight every frame out of the
 * same test its HP alarm uses -- HealthBar_Color(cur, max, 8 * 6) == RED,
 * in SysTask_UpdateRedHPSound (patches/src/battle/battle_main.c.patch), so
 * a mon starts moving like a hurt one on the frame the beeping starts. A
 * sprite slot IS the battler index in a fight: BattleDisplay_NewPokemonSprite
 * hands `battler` to PokemonSpriteManager_CreateSpriteAtIndex as the index
 * it creates at. Nothing else calls this, so the mask is 0 everywhere else
 * and the summary screen, the box, an evolution and a hatch all draw at
 * Black's own rate. */
void platrevamp_blackanim_low_hp(unsigned mask)
{
    s_lowhp = mask;
}

/* How many of Black's ticks this slot has coming, the pace moved on. Spent
 * once per drawn frame -- by the loop below when the compositor holds the
 * slot, by the baked strip when it does not (platrevamp_sprite.c) -- so the two
 * play at one rate. */
int platrevamp_blackanim_step(int slot)
{
    struct pace *p;
    u32 now = vblank_count();
    u32 step;

    if (slot < 0 || slot >= MAX_MON_SPRITES)
        return 1;
    p = &s_pace[slot];
    step = now - p->vblank;
    p->vblank = now;
    if (step < 1) {
        step = 1;
    }
    if (step > MAX_STEP) {
        step = MAX_STEP;
    }
    if (s_lowhp & (1u << slot)) {
        /* Half of Black's rate, the odd vblank kept for the next frame. */
        step += p->carry;
        p->carry = step & 1u;
        step >>= 1;
    } else {
        p->carry = 0;
    }
    return (int)step;
}

/* ------------------------------------------------------------ the slots */

static void unload(struct face *f)
{
    free(f->map);
    free(f->oams);
    free(f->cells);
    free(f->cframes);
    free(f->cseqs);
    free(f->nodes);
    free(f->mcs);
    free(f->mframes);
    free(f->mseqs);
    free(f->change);
    memset(f, 0, sizeof *f);
    f->character = -1;
}

static int load(struct face *f, int character)
{
    int species = character / POKEGRA_STRIDE, slot = character % POKEGRA_STRIDE;
    int front = slot >= 2, female = (slot & 1) == 0;
    unsigned base = (unsigned)species * ANIM_STRIDE + (front ? 0 : 6);
    u8 *blob;
    u32 len;
    u8 palette[40 + 32];

    unload(f);
    f->character = character;
    if (slot >= 4)
        return 0;                           /* a palette member, not a picture */
    blob = female ? member(base + 1, &len) : NULL;
    if (blob == NULL)
        blob = member(base, &len);
    if (blob == NULL)
        return 0;
    if (!read_charmap(f, blob, len)) {
        free(blob);
        return 0;
    }
    free(blob);
    if ((blob = member(base + 2, &len)) == NULL || !read_cells(f, blob, len)) {
        free(blob);
        return 0;
    }
    free(blob);
    if ((blob = member(base + 3, &len)) == NULL
        || !read_anims(blob, len, &f->cseqs, &f->ncseqs, &f->cframes, &f->ncframes)) {
        free(blob);
        return 0;
    }
    free(blob);
    if ((blob = member(base + 4, &len)) == NULL || !read_multicells(f, blob, len)) {
        free(blob);
        return 0;
    }
    free(blob);
    if ((blob = member(base + 5, &len)) == NULL
        || !read_anims(blob, len, &f->mseqs, &f->nmseqs, &f->mframes, &f->nmframes)) {
        free(blob);
        return 0;
    }
    free(blob);
    /* The palette, for a front scaled down onto it (16 BGR555 words at 40). */
    memset(palette, 0, sizeof palette);
    if (pc_modfs_member_read(POKEGRA_NARC, (unsigned)species * POKEGRA_STRIDE + 4, palette, 0, sizeof palette)) {
        int i;

        for (i = 0; i < 16; i++)
            f->pal[i] = (u16)(rd16(palette + 40 + i * 2) & 0x7FFF);
    }
    mark_changes(f);
    f->back = !front;
    {
        /* The height byte the fill wrote beside the sheet: blank rows under the
         * resting pose, the member the engine's own LoadPokemonSpriteYOffset reads
         * (species * 4 + face + male). It seats the pose in whatever frame this
         * composes into, so the engine's feet land where the fill put them. */
        u8 b = 0;

        f->hasByte = pc_modfs_member_read(HEIGHT_NARC, (unsigned)species * 4 + (front ? 2 : 0) + (female ? 0 : 1), &b, 0, 1);
        f->byte = b;
    }
    f->boxed = 0;
    place(f, FRAME, FRAME);
    f->t = 0;
    f->loaded = 1;
    return 1;
}

/* Lay the picture at the slot's current tick into the first pair of a
 * freshly read sheet, both halves. 1 when done; 0 when the fill has no cells
 * for this member, and the caller plays the baked strip instead. */
int platrevamp_blackanim_lay(int slot, int character, u8 *raw, u32 bytes, int fw, int fh)
{
    struct face *f;
    int x, y, cx0, cy0;

    if (slot < 0 || slot >= MAX_MON_SPRITES || raw == NULL || bytes < PAIR_BYTES)
        return 0;
    if (fw < FRAME || fw > FRAME_MAX_W) fw = FRAME;
    if (fh < FRAME || fh > FRAME_MAX_H) fh = FRAME;
    f = &s_face[slot];
    if (f->character != character || !f->loaded) {
        if (!load(f, character))
            return 0;
        s_pace[slot].vblank = vblank_count();
        s_pace[slot].carry = 0;
    }
    if (f->fw != fw || f->fh != fh)
        place(f, fw, fh);
    compose(f, f->t);
    frame_of(f);
#ifndef PLATREVAMP_BLACKANIM_HARNESS
    {
        /* The whole picture, for the page copy of a layout wider than the pair. */
        extern void platrevamp_spriteframe_composed_set(int slot, const unsigned char *pix, int w, int h);

        platrevamp_spriteframe_composed_set(slot, s_frame, fw, fh);
    }
#endif
    /* The pair keeps an 80x80 picture whatever the frame: the cartridge's own
     * layout copies it, and the battle's OBJ mirror re-tiles it for the copies
     * the move animations build. It is the bottom-centre of the frame, so the
     * pixels a copy shares with the sprite are the same pixels; it is the whole
     * frame when the frame is the cartridge's. */
    cx0 = (fw - FRAME) / 2;
    cy0 = fh - FRAME;
    for (y = 0; y < FRAME; y++) {
        u8 *row = raw + y * ROW_BYTES;

        memset(row, 0, ROW_BYTES);
        for (x = 0; x < FRAME; x++) {
            u8 v = s_frame[(cy0 + y) * fw + cx0 + x];

            if (!v)
                continue;
            if (x & 1) {
                row[x >> 1] |= (u8)(v << 4);
                row[HALF_BYTES + (x >> 1)] |= (u8)(v << 4);
            } else {
                row[x >> 1] |= v;
                row[HALF_BYTES + (x >> 1)] |= v;
            }
        }
    }
    return 1;
}

/* Whether the pose at f->t reaches under the resting feet. */
static int dips_below_seat(struct face *f)
{
    int x, y;

    compose(f, f->t);
    frame_of(f);
    for (y = f->seat; y < f->fh; y++)
        for (x = 0; x < f->fw; x++)
            if (s_frame[y * f->fw + x])
                return 1;
    return 0;
}

/* Hold the loop on its resting pose, for a battler the sprite stands in for
 * (platrevamp_battle3d.c): 2 when the page must be rebuilt to show it, else 0. */
int platrevamp_blackanim_rest(int slot)
{
    struct face *f;

    if (slot < 0 || slot >= MAX_MON_SPRITES)
        return 0;
    f = &s_face[slot];
    if (!f->loaded || f->period <= 1)
        return 0;
    f->held = 1;
    if (f->t == 0)
        return 0;
    f->t = 0;
    return 2;
}

int platrevamp_blackanim_tick(int slot, int partial, int step)
{
    struct face *f;

    if (slot < 0 || slot >= MAX_MON_SPRITES)
        return 0;
    f = &s_face[slot];
    if (!f->loaded || f->period <= 1)
        return 0;
    /* A partial draw -- the faint's sink, a reveal -- shows a window of the
     * frame that ends at the feet. The loop stops for it: on the pose it is
     * in when that pose lies above the feet, else on the resting pose, since
     * a keyframe that dips under the feet would be cut at the window's edge
     * and a fainting mon has stopped moving anyway. Answer 2 asks for the page
     * to be rebuilt before this draw -- the window is already on, and the
     * usual reload would show the old pose under it for two frames. */
    if (partial) {
        if (f->held)
            return 0;
        f->held = 1;
        if (f->t == 0 || !dips_below_seat(f))
            return 0;
        f->t = 0;
        return 2;
    }
    f->held = 0;
    /* A step can pass over a tick the picture changes on, so the page is
     * asked for when ANY tick crossed is a marked one: landing past a mark
     * still draws a picture the page does not hold. */
    {
        int changed = 0;

        while (step-- > 0) {
            f->t = (f->t + 1) % f->period;
            if (f->change != NULL && f->change[f->t]) {
                changed = 1;
            }
        }
        return changed;
    }
}
