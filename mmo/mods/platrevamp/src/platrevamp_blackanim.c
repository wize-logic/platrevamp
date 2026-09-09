/*
 * platrevamp_blackanim.c -- Black's battle sprite loop, composed live.
 *
 * A Gen 5 battle sprite is not a picture. It is a character map, a bank of
 * cells over it, a cell animation for each moving part, and a multi-cell that
 * says which part sits where; the console composes those every frame and the
 * motion is mostly INSIDE the long multi-cell frames, where every part runs
 * its own sequence (mmo/ASSETS.md, "Black's loops"). A fill bakes eight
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
 * in front (both measured 2026-08-31, mmo/ASSETS.md).
 *
 * The placement of a face in its frame is the bake's rule, recomputed here over
 * the whole loop rather than eight samples of it: the resting keyframe scaled
 * down only when it does not fit, seated by the species' height byte so the
 * engine's feet land where the fill put them, and cut at the edges where a
 * keyframe travels past them (BACK_MAGNIFY is 1.0, the same number as the
 * tool's). The frame itself comes from the page layout the sprite manager
 * draws through (platrevamp_spriteframe.c): the cartridge's 80x80, or 128x88 in
 * a single battle, where a wing that the cartridge's frame cut off fits.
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

#include "pc_modfs.h"
#endif

/*
 * THE COMPOSING ITSELF IS SHARED. The Nitro readers, frame_at, compose_cell
 * and compose moved to mmo/src/blackcompose.c so the fill that BAKES a strip
 * and this file that draws one LIVE cannot drift into composing differently;
 * everything engine-facing -- modfs, the slot table, place(), frame_of() --
 * stayed here. The canvas and the box compose() sets are that file's.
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
#define BACK_MAGNIFY     1.0f       /* no enlargement; see place() */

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

static void mark_changes(struct face *f)
{
    const struct seq *mq;
    u32 period = 0, start = 0, i;

    f->period = 1;
    if (f->nmseqs == 0 || f->mseqs[0].n == 0)
        return;
    mq = &f->mseqs[0];
    for (i = 0; i < mq->n; i++)
        period += f->mframes[mq->first + i].duration;
    if (period == 0 || period > MAX_PERIOD)
        period = period ? MAX_PERIOD : 1;
    f->period = period;
    f->change = calloc(period, 1);
    if (f->change == NULL) {
        f->period = 1;
        return;
    }
    f->change[0] = 1;
    for (i = 0; i < mq->n; i++) {
        const struct aframe *mf = &f->mframes[mq->first + i];
        u32 duration = mf->duration, k;

        if (duration == 0)
            continue;
        if (start < period)
            f->change[start] = 1;
        if (mf->index < f->nmcs) {
            const struct mcell *mc = &f->mcs[mf->index];

            for (k = 0; k < mc->n; k++) {
                const struct node *nd = &f->nodes[mc->first + k];
                const struct seq *q;
                u32 total = 0, j, base;

                if (!((nd->attr >> 5) & 1) || nd->seq >= f->ncseqs)
                    continue;
                q = &f->cseqs[nd->seq];
                for (j = 0; j < q->n; j++)
                    total += f->cframes[q->first + j].duration;
                if (total == 0)
                    total = 1;
                if ((nd->attr & 0xF) == NODE_RESET) {
                    for (base = 0; base < duration; base += total) {
                        u32 st = 0;

                        for (j = 0; j < q->n; j++) {
                            if (base + st < duration && start + base + st < period)
                                f->change[start + base + st] = 1;
                            st += f->cframes[q->first + j].duration;
                        }
                    }
                } else {
                    for (base = (start / total) * total; base < start + duration; base += total) {
                        u32 st = 0;

                        for (j = 0; j < q->n; j++) {
                            if (base + st >= start && base + st < start + duration && base + st < period)
                                f->change[base + st] = 1;
                            st += f->cframes[q->first + j].duration;
                        }
                    }
                }
            }
        }
        start += duration;
    }
}

/* The loop's bounding box over its keyframes, and the placement it earns in a
 * frame of fw x fh.
 *
 * The union is the registration origin and nothing more: what has to FIT the
 * frame is the RESTING keyframe. A flap frame is far wider than the pose it
 * flaps from and shorter with it -- Lugia rests at 96x85 and one of its
 * keyframes is 140x52 -- so measuring the union, or the widest keyframe, shrank
 * the pose a battle sits on: Lugia drew at 0.57 and read half size. The loop is
 * centred horizontally on its resting keyframe; vertically the resting pose is
 * seated with the species' height byte of blank rows under it, which is what
 * the engine adds to the sprite's position to bring the feet to the platform
 * (nudged up only when the pose would not fit above that seat). A keyframe that
 * travels off the edge is cropped there, which is what this game's own art
 * does (70 of its 493 backs touch the bottom row). tools/portsprites.py fit()
 * carries the same rule, and they must agree: the strip it bakes is what every
 * other reader of the sheet shows. */
static void place(struct face *f, int back, int fw, int fh)
{
    u32 marks = 0, step, t, seen = 0;
    int minx = CANVAS, miny = CANVAS, maxx = -1, maxy = -1;
    int refy = 0, refh = 1, have_ref = 0;

    if (fw < FRAME || fw > FRAME_MAX_W) fw = FRAME;
    if (fh < FRAME || fh > FRAME_MAX_H) fh = FRAME;
    f->fw = fw;
    f->fh = fh;
    /* THE BOX IS THE LOOP'S, NOT THE FRAME'S. Nothing below the sampling loop
     * reads fw or fh, so a face that has already been measured re-fits into a
     * new frame -- which is all a battle's 80 -> 128x88 asks for -- without
     * composing its keyframes a second time. */
    if (f->boxed) {
        minx = f->x0;
        miny = f->y0;
        maxx = f->x0 + f->w - 1;
        maxy = f->y0 + f->h - 1;
        refy = f->refy;
        refh = f->refh;
        have_ref = 1;
        goto fit;
    }
    for (t = 0; t < f->period; t++)
        marks += f->change ? f->change[t] : 0;
    step = marks > BBOX_SAMPLES ? (marks + BBOX_SAMPLES - 1) / BBOX_SAMPLES : 1;
    for (t = 0; t < f->period; t++) {
        int kminx, kminy, kmaxx, kmaxy;

        if (!(f->change ? f->change[t] : t == 0))
            continue;
        if (seen++ % step)
            continue;
        compose(f, t);
        kminx = s_cminx;
        kminy = s_cminy;
        kmaxx = s_cmaxx;
        kmaxy = s_cmaxy;
        if (kmaxx < 0)
            continue;
        if (kminx < minx) minx = kminx;
        if (kmaxx > maxx) maxx = kmaxx;
        if (kminy < miny) miny = kminy;
        if (kmaxy > maxy) maxy = kmaxy;
        if (!have_ref) {
            have_ref = 1;
            refy = kminy;
            refh = kmaxy + 1 - kminy;
        }
    }
    if (maxx < 0) {
        f->x0 = f->y0 = ORIGIN;
        f->w = f->h = 1;
        refy = f->y0;
    } else {
        f->x0 = minx;
        f->y0 = miny;
        f->w = maxx + 1 - minx;
        f->h = maxy + 1 - miny;
    }
    f->refy = refy;
    f->refh = refh;
    f->boxed = 1;
fit:
    (void)have_ref;
    /* THE WHOLE LOOP FITS, AND THE BYTE IS THE ROOM BELOW THE FEET (the rule
     * tools/portsprites.py fit() wrote the byte with; both must agree). The
     * engine seats a sprite by its height byte and the seat is byte-invariant --
     * the feet land at (frame bottom - byte) = y + 40 whatever the byte -- so
     * the byte says how much of the frame lies below the resting feet, and
     * Black's loops need that room: a keyframe that dips under the resting pose
     * was cut at the frame's bottom in play and at the feet in every faint.
     * With the loop's extent scaled to fit the frame and the resting pose
     * seated `byte` rows up, every keyframe lies inside the frame and nothing
     * is cropped. A back is no longer magnified. */
    {
        int refbot = refy + refh, dip = (f->y0 + f->h) - refbot, rise = refy - f->y0;
        int rbot, fw2, byte;
        float above = (float)(refh + rise);

        (void)back;
        f->factor = 1.0f;
        if (f->w * f->factor > fw)
            f->factor = (float)fw / f->w;
        byte = f->hasByte ? f->byte : (int)floorf(dip * f->factor + 0.5f);
        if (byte < 0) byte = 0;
        if (byte > fh - 1) byte = fh - 1;
        if (above > 0.0f && above * f->factor > fh - byte)
            f->factor = (float)(fh - byte) / above;
        if (byte > 0 && dip > 0 && dip * f->factor > byte + 0.5f)
            f->factor = (float)byte / dip;
        if (!f->hasByte)
            byte = (int)floorf(dip * f->factor + 0.5f);
        rbot = (int)floorf((refbot - f->y0) * f->factor + 0.5f);
        fw2 = (int)floorf(f->w * f->factor + 0.5f);
        if (fw2 < 1) fw2 = 1;
        f->top = (fh - byte) - rbot;
        f->left = (fw - fw2) / 2;
        f->seat = fh - byte;
    }
}

static int nearest_colour(const u16 *pal, float r, float g, float b)
{
    int best = 1, i;
    float bd = 1e9f;

    for (i = 1; i < 16; i++) {
        float cr = (float)(pal[i] & 31), cg = (float)((pal[i] >> 5) & 31), cb = (float)((pal[i] >> 10) & 31);
        float d = (cr - r) * (cr - r) + (cg - g) * (cg - g) + (cb - b) * (cb - b);

        if (d < bd) {
            bd = d;
            best = i;
        }
    }
    return best;
}

/* s_canvas -> s_frame by the face's placement. */
static void frame_of(const struct face *f)
{
    memset(s_frame, 0, sizeof s_frame);
    if (f->factor == 1.0f) {
        int x, y;

        for (y = 0; y < f->h; y++) {
            for (x = 0; x < f->w; x++) {
                u8 v = s_canvas[(f->y0 + y) * CANVAS + f->x0 + x];
                int X = f->left + x, Y = f->top + y;

                if (v && X >= 0 && X < f->fw && Y >= 0 && Y < f->fh)
                    s_frame[Y * f->fw + X] = v;
            }
        }
    } else if (f->factor > 1.0f) {
        int fw = (int)floorf(f->w * f->factor + 0.5f), fh = (int)floorf(f->h * f->factor + 0.5f), X, Y;

        for (Y = 0; Y < fh; Y++) {
            int sy = (int)(Y / f->factor);
            int DY = f->top + Y;

            if (sy > f->h - 1) sy = f->h - 1;
            if (DY < 0 || DY >= f->fh)
                continue;
            for (X = 0; X < fw; X++) {
                int sx = (int)(X / f->factor);
                int DX = f->left + X;
                u8 v;

                if (sx > f->w - 1) sx = f->w - 1;
                if (DX < 0 || DX >= f->fw)
                    continue;
                v = s_canvas[(f->y0 + sy) * CANVAS + f->x0 + sx];
                if (v)
                    s_frame[DY * f->fw + DX] = v;
            }
        }
    } else {
        int nw = (int)floorf(f->w * f->factor + 0.5f), nh = (int)floorf(f->h * f->factor + 0.5f), X, Y;
        float inv = 1.0f / f->factor;

        if (nw < 1) nw = 1;
        if (nh < 1) nh = 1;
        for (Y = 0; Y < nh; Y++) {
            for (X = 0; X < nw; X++) {
                float sx0 = X * inv, sx1 = (X + 1) * inv, sy0 = Y * inv, sy1 = (Y + 1) * inv;
                float cover = 0.0f, ar = 0.0f, ag = 0.0f, ab = 0.0f;
                int yy, xx, DX = f->left + X, DY = f->top + Y;

                for (yy = (int)floorf(sy0); yy < (int)ceilf(sy1); yy++) {
                    float wy = (sy1 < yy + 1 ? sy1 : yy + 1) - (sy0 > yy ? sy0 : yy);

                    for (xx = (int)floorf(sx0); xx < (int)ceilf(sx1); xx++) {
                        float wx = (sx1 < xx + 1 ? sx1 : xx + 1) - (sx0 > xx ? sx0 : xx);
                        float a = wx * wy;
                        u8 v;
                        u16 c;

                        if (xx >= f->w || yy >= f->h)
                            continue;
                        v = s_canvas[(f->y0 + yy) * CANVAS + f->x0 + xx];
                        if (!v)
                            continue;
                        c = f->pal[v];
                        cover += a;
                        ar += (float)(c & 31) * a;
                        ag += (float)((c >> 5) & 31) * a;
                        ab += (float)((c >> 10) & 31) * a;
                    }
                }
                if (cover >= 0.5f * inv * inv && DX >= 0 && DX < f->fw && DY >= 0 && DY < f->fh)
                    s_frame[DY * f->fw + DX] = (u8)nearest_colour(f->pal, ar / cover, ag / cover, ab / cover);
            }
        }
    }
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
    place(f, f->back, FRAME, FRAME);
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
    }
    if (f->fw != fw || f->fh != fh)
        place(f, f->back, fw, fh);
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

int platrevamp_blackanim_tick(int slot, int partial)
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
    f->t = (f->t + 1) % f->period;
    return f->change ? f->change[f->t] : 0;
}
