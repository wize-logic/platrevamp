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
 * The placement of a face in its 80x80 frame is the bake's rule, recomputed
 * here over the whole loop rather than eight samples of it: a front centred
 * and scaled down only when it does not fit; a back enlarged by one fixed
 * factor and cut at the feet and the sides when it does not (BACK_MAGNIFY,
 * the same number as the tool's).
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

#define ANIM_NARC        "poketool/pokegra/mmo_anim.narc"
#define POKEGRA_NARC     "poketool/pokegra/pl_pokegra.narc"
#define ANIM_STRIDE      12
#define POKEGRA_STRIDE   6
#define FRAME            80
#define ROW_BYTES        80          /* one 160-pixel row of a pair, 4bpp */
#define HALF_BYTES       40
#define PAIR_BYTES       6400
#define CANVAS           320         /* the cartridge's origin sits at its centre */
#define ORIGIN           160
#define MAP_PITCH        32          /* 2D OBJ mapping: character name = row * 32 + column */
#define FX32_ONE         4096
#define BACK_MAGNIFY     1.5f
#define MAX_PERIOD       4096
#define BBOX_SAMPLES     128
#define NODE_RESET       0           /* NNSG2dMCAnimationPlayMode: restart at each multi-cell change */

struct oam {
    s16 x, y;
    u8 w, h;
    u16 chr;
    u8 hf, vf;
};

struct cell {
    u32 first, n;
};

struct aframe {
    u16 index, duration;
    s32 sx, sy;
    u16 rot;
    s16 px, py;
};

struct seq {
    u32 first, n;
    u16 loop, mode;
};

struct node {
    u16 seq;
    s16 x, y;
    u16 attr;
};

struct mcell {
    u32 first, n;
};

struct face {
    int character;                   /* the pl_pokegra member this stands for; -1 = nothing */
    int loaded;
    u8 *map;                         /* 4bpp linear, width = cols * 8 */
    u32 cols, rows;
    struct oam *oams;   u32 noams;
    struct cell *cells; u32 ncells;
    struct aframe *cframes; u32 ncframes;
    struct seq *cseqs;  u32 ncseqs;
    struct node *nodes; u32 nnodes;
    struct mcell *mcs;  u32 nmcs;
    struct aframe *mframes; u32 nmframes;
    struct seq *mseqs;  u32 nmseqs;
    u16 pal[16];
    int x0, y0, w, h;                /* the loop's bounding box in cartridge coordinates */
    float factor;
    int left, top;
    u32 period, t;
    u8 *change;                      /* one byte a tick: the picture can change here */
};

static struct face s_face[MAX_MON_SPRITES];
static u8 s_canvas[CANVAS * CANVAS];
static u8 s_node[CANVAS * CANVAS];
static u8 s_frame[FRAME * FRAME];

/* --------------------------------------------------------------- readers */

static u16 rd16(const u8 *p) { return (u16)(p[0] | p[1] << 8); }
static u32 rd32(const u8 *p) { return (u32)(p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24); }

/* A Nitro resource: 16-byte file header, then sections of name, size, body. */
static const u8 *section(const u8 *blob, u32 len, const char *magic, u32 *out_size)
{
    u32 off = 16;

    while (off + 8 <= len) {
        u32 size = rd32(blob + off + 4);

        if (size < 8 || off + size > len)
            return NULL;
        if (memcmp(blob + off, magic, 4) == 0) {
            *out_size = size - 8;
            return blob + off + 8;
        }
        off += size;
    }
    return NULL;
}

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

static int read_charmap(struct face *f, const u8 *blob, u32 len)
{
    u32 size, dsize, doff;
    const u8 *s = section(blob, len, "RAHC", &size);

    if (s == NULL || size < 24)
        return 0;
    f->rows = rd16(s);
    f->cols = rd16(s + 2);
    if (rd32(s + 4) != 3 || !(rd32(s + 12) & 1))
        return 0;                           /* not a linear 4bpp bitmap */
    dsize = rd32(s + 16);
    doff = rd32(s + 20);
    if (doff > size || dsize > size - doff || dsize < f->cols * 4 * f->rows * 8)
        return 0;
    f->map = malloc(dsize);
    if (f->map == NULL)
        return 0;
    memcpy(f->map, s + doff, dsize);
    return 1;
}

static const u8 k_shape_w[3][4] = { { 8, 16, 32, 64 }, { 16, 32, 32, 64 }, { 8, 8, 16, 32 } };
static const u8 k_shape_h[3][4] = { { 8, 16, 32, 64 }, { 8, 8, 16, 32 }, { 16, 32, 32, 64 } };

static int read_cells(struct face *f, const u8 *blob, u32 len)
{
    u32 size, count, attr, array, mapping, csize, heads, oams_at, i, total = 0;
    const u8 *s = section(blob, len, "KBEC", &size);

    if (s == NULL || size < 12)
        return 0;
    count = rd16(s);
    attr = rd16(s + 2);
    array = rd32(s + 4);
    mapping = rd32(s + 8);
    if (mapping != 4)
        return 0;                           /* this reads 2D character mapping only */
    csize = (attr & 1) ? 16 : 8;
    heads = array;
    oams_at = heads + count * csize;
    if (oams_at > size)
        return 0;
    f->cells = calloc(count ? count : 1, sizeof *f->cells);
    if (f->cells == NULL)
        return 0;
    for (i = 0; i < count; i++)
        total += rd16(s + heads + i * csize);
    f->oams = calloc(total ? total : 1, sizeof *f->oams);
    if (f->oams == NULL)
        return 0;
    f->ncells = count;
    f->noams = 0;
    for (i = 0; i < count; i++) {
        u32 n = rd16(s + heads + i * csize);
        u32 off = rd32(s + heads + i * csize + 4);
        u32 j;

        f->cells[i].first = f->noams;
        f->cells[i].n = 0;
        if (oams_at + off + n * 6 > size)
            continue;
        for (j = 0; j < n; j++) {
            const u8 *o = s + oams_at + off + j * 6;
            u32 a0 = rd16(o), a1 = rd16(o + 2), a2 = rd16(o + 4);
            struct oam *m = &f->oams[f->noams++];
            int y = (int)(a0 & 0xFF), x = (int)(a1 & 0x1FF);
            u32 shape = (a0 >> 14) & 3, sz = (a1 >> 14) & 3;
            u32 affine = (a0 >> 8) & 1, dbl = (a0 >> 9) & 1;

            if (y & 0x80)
                y -= 256;
            if (x & 0x100)
                x -= 512;
            if (shape > 2)
                shape = 0;
            m->w = k_shape_w[shape][sz];
            m->h = k_shape_h[shape][sz];
            m->chr = (u16)(a2 & 0x3FF);
            /* Under the affine bit attr1 bits 9..13 are the affine index, never
             * flips; a double-size OBJ stores the corner of its doubled box. */
            m->hf = affine ? 0 : (u8)((a1 >> 12) & 1);
            m->vf = affine ? 0 : (u8)((a1 >> 13) & 1);
            if (affine && dbl) {
                x += m->w / 2;
                y += m->h / 2;
            }
            m->x = (s16)x;
            m->y = (s16)y;
            f->cells[i].n++;
        }
    }
    return 1;
}

static int read_anims(const u8 *blob, u32 len, struct seq **out_seqs, u32 *out_nseqs,
                      struct aframe **out_frames, u32 *out_nframes)
{
    u32 size, count, seq_at, frame_at, content_at, i, total = 0, at = 0;
    const u8 *s = section(blob, len, "KNBA", &size);
    struct seq *seqs;
    struct aframe *frames;

    if (s == NULL || size < 16)
        return 0;
    count = rd16(s);
    seq_at = rd32(s + 4);
    frame_at = rd32(s + 8);
    content_at = rd32(s + 12);
    if (seq_at + count * 16 > size)
        return 0;
    for (i = 0; i < count; i++)
        total += rd16(s + seq_at + i * 16);
    seqs = calloc(count ? count : 1, sizeof *seqs);
    frames = calloc(total ? total : 1, sizeof *frames);
    if (seqs == NULL || frames == NULL) {
        free(seqs);
        free(frames);
        return 0;
    }
    for (i = 0; i < count; i++) {
        const u8 *q = s + seq_at + i * 16;
        u32 n = rd16(q), element = rd32(q + 4) & 0xFFFF, foff = rd32(q + 12), j;

        seqs[i].loop = rd16(q + 2);
        seqs[i].mode = (u16)rd32(q + 8);
        seqs[i].first = at;
        seqs[i].n = 0;
        if (frame_at + foff + n * 8 > size)
            continue;
        for (j = 0; j < n; j++) {
            const u8 *fr = s + frame_at + foff + j * 8;
            u32 content = rd32(fr);
            const u8 *c = s + content_at + content;
            struct aframe *a = &frames[at];

            if (content_at + content + 2 > size)
                break;
            a->duration = rd16(fr + 4);
            a->index = rd16(c);
            a->sx = a->sy = FX32_ONE;
            a->rot = 0;
            a->px = a->py = 0;
            if (element == 1 && content_at + content + 16 <= size) {
                a->rot = rd16(c + 2);
                a->sx = (s32)rd32(c + 4);
                a->sy = (s32)rd32(c + 8);
                a->px = (s16)rd16(c + 12);
                a->py = (s16)rd16(c + 14);
            } else if (element == 2 && content_at + content + 8 <= size) {
                a->px = (s16)rd16(c + 4);
                a->py = (s16)rd16(c + 6);
            }
            at++;
            seqs[i].n++;
        }
    }
    *out_seqs = seqs;
    *out_nseqs = count;
    *out_frames = frames;
    *out_nframes = at;
    return 1;
}

static int read_multicells(struct face *f, const u8 *blob, u32 len)
{
    u32 size, count, array, nodes, i, total = 0, at = 0;
    const u8 *s = section(blob, len, "KBCM", &size);

    if (s == NULL || size < 12)
        return 0;
    count = rd16(s);
    array = rd32(s + 4);
    nodes = rd32(s + 8);
    if (array + count * 8 > size)
        return 0;
    for (i = 0; i < count; i++)
        total += rd16(s + array + i * 8);
    f->mcs = calloc(count ? count : 1, sizeof *f->mcs);
    f->nodes = calloc(total ? total : 1, sizeof *f->nodes);
    if (f->mcs == NULL || f->nodes == NULL)
        return 0;
    f->nmcs = count;
    for (i = 0; i < count; i++) {
        u32 n = rd16(s + array + i * 8), off = rd32(s + array + i * 8 + 4), k;

        f->mcs[i].first = at;
        f->mcs[i].n = 0;
        if (nodes + off + n * 8 > size)
            continue;
        for (k = 0; k < n; k++) {
            const u8 *p = s + nodes + off + k * 8;

            f->nodes[at].seq = rd16(p);
            f->nodes[at].x = (s16)rd16(p + 2);
            f->nodes[at].y = (s16)rd16(p + 4);
            f->nodes[at].attr = rd16(p + 6);
            at++;
            f->mcs[i].n++;
        }
    }
    f->nnodes = at;
    return 1;
}

/* ----------------------------------------------------------- composition */

static u8 map_pixel(const struct face *f, u32 x, u32 y)
{
    u32 i = y * f->cols * 8 + x;
    u8 b = f->map[i >> 1];

    return (i & 1) ? (u8)(b >> 4) : (u8)(b & 0xF);
}

/* The frame a sequence shows at tick t from its start. */
static const struct aframe *frame_at(const struct face *f, const struct seq *q, u32 t)
{
    const struct aframe *fr = f->cframes + q->first;
    u32 n = q->n, total = 0, i;
    int reverse = (q->mode == 3 || q->mode == 4);
    int loop = (q->mode == 2 || q->mode == 4);

    if (n == 0)
        return NULL;
#define AT(i) (&fr[reverse ? (n - 1 - (i)) : (i)])
    for (i = 0; i < n; i++)
        total += AT(i)->duration;
    if (total == 0)
        return AT(0);
    if (t >= total) {
        u32 loop_at, head = 0, span;

        if (!loop)
            return AT(n - 1);
        loop_at = q->loop < n - 1 ? q->loop : n - 1;
        for (i = 0; i < loop_at; i++)
            head += AT(i)->duration;
        span = total - head;
        t = span > 0 ? head + (t - head) % span : head;
    }
    for (i = 0; i < n; i++) {
        if (t < AT(i)->duration)
            return AT(i);
        t -= AT(i)->duration;
    }
    return AT(n - 1);
#undef AT
}

/* Draw one cell at (ox, oy) through the node's own scale and turn about that
 * point. The OBJ with the lower index is in front, so the list is walked back
 * to front and the earlier ones overwrite. */
static void compose_cell(const struct face *f, const struct cell *c, int ox, int oy,
                         s32 sx, s32 sy, u32 rot)
{
    int minx = CANVAS, miny = CANVAS, maxx = -1, maxy = -1;
    u32 j;

    for (j = c->n; j-- > 0;) {
        const struct oam *m = &f->oams[c->first + j];
        u32 tw = m->w / 8, th = m->h / 8, t;

        for (t = 0; t < tw * th; t++) {
            u32 tx = t % tw, ty = t / tw;
            u32 row = m->chr / MAP_PITCH + ty, col = m->chr % MAP_PITCH + tx, k;
            int dx, dy;

            if (row >= f->rows || col >= f->cols)
                continue;                   /* past the map: transparent */
            dx = m->x + (int)(m->hf ? (tw - 1 - tx) * 8 : tx * 8);
            dy = m->y + (int)(m->vf ? (th - 1 - ty) * 8 : ty * 8);
            for (k = 0; k < 64; k++) {
                u8 v = map_pixel(f, col * 8 + k % 8, row * 8 + k / 8);
                int px, py;

                if (!v)
                    continue;
                px = dx + (int)(m->hf ? 7 - k % 8 : k % 8) + ORIGIN;
                py = dy + (int)(m->vf ? 7 - k / 8 : k / 8) + ORIGIN;
                if (px < 0 || px >= CANVAS || py < 0 || py >= CANVAS)
                    continue;
                s_node[py * CANVAS + px] = v;
                if (px < minx) minx = px;
                if (px > maxx) maxx = px;
                if (py < miny) miny = py;
                if (py > maxy) maxy = py;
            }
        }
    }
    if (maxx < 0)
        return;
    if (sx == FX32_ONE && sy == FX32_ONE && rot == 0) {
        int x, y;

        for (y = miny; y <= maxy; y++) {
            for (x = minx; x <= maxx; x++) {
                u8 v = s_node[y * CANVAS + x];
                int X = x + ox, Y = y + oy;

                if (v && X >= 0 && X < CANVAS && Y >= 0 && Y < CANVAS)
                    s_canvas[Y * CANVAS + X] = v;
            }
        }
    } else {
        float fx = (float)sx / FX32_ONE, fy = (float)sy / FX32_ONE;
        float theta = (float)rot * 2.0f * 3.14159265f / 65536.0f;
        float c = cosf(theta), s = sinf(theta);
        int lx0 = minx - ORIGIN, ly0 = miny - ORIGIN, lx1 = maxx + 1 - ORIGIN, ly1 = maxy + 1 - ORIGIN;
        float cx[4] = { lx0 * fx, lx1 * fx, lx0 * fx, lx1 * fx };
        float cy[4] = { ly0 * fy, ly0 * fy, ly1 * fy, ly1 * fy };
        float tx0 = 1e9f, tx1 = -1e9f, ty0 = 1e9f, ty1 = -1e9f;
        int i, X, Y, X0, X1, Y0, Y1;

        if (fx == 0.0f || fy == 0.0f)
            goto done;
        for (i = 0; i < 4; i++) {
            float rx = cx[i] * c - cy[i] * s, ry = cx[i] * s + cy[i] * c;

            if (rx < tx0) tx0 = rx;
            if (rx > tx1) tx1 = rx;
            if (ry < ty0) ty0 = ry;
            if (ry > ty1) ty1 = ry;
        }
        X0 = (int)floorf(tx0); X1 = (int)ceilf(tx1);
        Y0 = (int)floorf(ty0); Y1 = (int)ceilf(ty1);
        for (Y = Y0; Y <= Y1; Y++) {
            for (X = X0; X <= X1; X++) {
                float dcx = X + 0.5f, dcy = Y + 0.5f;
                float ux = dcx * c + dcy * s, uy = -dcx * s + dcy * c;
                int lx = (int)floorf(ux / fx) + ORIGIN, ly = (int)floorf(uy / fy) + ORIGIN;
                int DX = X + ox + ORIGIN, DY = Y + oy + ORIGIN;
                u8 v;

                if (lx < minx || lx > maxx || ly < miny || ly > maxy)
                    continue;
                v = s_node[ly * CANVAS + lx];
                if (v && DX >= 0 && DX < CANVAS && DY >= 0 && DY < CANVAS)
                    s_canvas[DY * CANVAS + DX] = v;
            }
        }
    }
done:
    {
        int y;

        for (y = miny; y <= maxy; y++)
            memset(s_node + y * CANVAS + minx, 0, (size_t)(maxx - minx + 1));
    }
}

/* The picture at tick t of the multi-cell animation's first sequence, onto
 * s_canvas with the cartridge's origin at (ORIGIN, ORIGIN). */
static void compose(const struct face *f, u32 t)
{
    const struct seq *mq;
    const struct aframe *mf = NULL;
    const struct mcell *mc;
    u32 elapsed = 0, i;

    memset(s_canvas, 0, sizeof s_canvas);
    if (f->nmseqs == 0 || f->mseqs[0].n == 0)
        return;
    mq = &f->mseqs[0];
    for (i = 0; i < mq->n; i++) {
        mf = &f->mframes[mq->first + i];
        if (t < elapsed + mf->duration || i + 1 == mq->n)
            break;
        elapsed += mf->duration;
    }
    if (mf == NULL || mf->index >= f->nmcs)
        return;
    mc = &f->mcs[mf->index];
    for (i = mc->n; i-- > 0;) {
        const struct node *nd = &f->nodes[mc->first + i];
        const struct aframe *fr;
        u32 local_t;

        if (!((nd->attr >> 5) & 1) || nd->seq >= f->ncseqs)
            continue;
        local_t = ((nd->attr & 0xF) == NODE_RESET) ? t - elapsed : t;
        fr = frame_at(f, &f->cseqs[nd->seq], local_t);
        if (fr == NULL || fr->index >= f->ncells)
            continue;
        compose_cell(f, &f->cells[fr->index], nd->x + fr->px + mf->px, nd->y + fr->py + mf->py,
                     fr->sx, fr->sy, fr->rot);
    }
}

/* Every tick of one period at which the picture can change: each multi-cell
 * frame start, and inside each the keyframes of every node -- a RESET node's
 * from the frame start, a CONTINUE node's from the animation's own start. */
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

/* The loop's bounding box over its keyframes, and the placement it earns. */
static void place(struct face *f, int back)
{
    u32 marks = 0, step, t, seen = 0;
    int minx = CANVAS, miny = CANVAS, maxx = -1, maxy = -1;

    for (t = 0; t < f->period; t++)
        marks += f->change ? f->change[t] : 0;
    step = marks > BBOX_SAMPLES ? (marks + BBOX_SAMPLES - 1) / BBOX_SAMPLES : 1;
    for (t = 0; t < f->period; t++) {
        int x, y;

        if (!(f->change ? f->change[t] : t == 0))
            continue;
        if (seen++ % step)
            continue;
        compose(f, t);
        for (y = 0; y < CANVAS; y++) {
            const u8 *row = s_canvas + y * CANVAS;

            for (x = 0; x < CANVAS; x++) {
                if (!row[x])
                    continue;
                if (x < minx) minx = x;
                if (x > maxx) maxx = x;
                if (y < miny) miny = y;
                if (y > maxy) maxy = y;
            }
        }
    }
    if (maxx < 0) {
        f->x0 = f->y0 = ORIGIN;
        f->w = f->h = 1;
    } else {
        f->x0 = minx;
        f->y0 = miny;
        f->w = maxx + 1 - minx;
        f->h = maxy + 1 - miny;
    }
    /* A front is scaled down only when it does not fit; a back is enlarged up
     * to BACK_MAGNIFY and never past the frame, the tool's own rule. */
    f->factor = 1.0f;
    if (back) {
        float a = (float)FRAME / f->w, b = (float)FRAME / f->h;
        float cap = a < b ? a : b;

        f->factor = BACK_MAGNIFY < cap ? BACK_MAGNIFY : cap;
        if (f->factor < 1.0f)
            f->factor = 1.0f;
    }
    if (f->w * f->factor > FRAME || f->h * f->factor > FRAME) {
        float a = (float)FRAME / f->w, b = (float)FRAME / f->h;

        f->factor = a < b ? a : b;
    }
    {
        int fw = (int)floorf(f->w * f->factor + 0.5f), fh = (int)floorf(f->h * f->factor + 0.5f);

        f->top = fh <= FRAME ? (FRAME - fh) / 2 : 0;
        f->left = (FRAME - fw) / 2;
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

                if (v && X >= 0 && X < FRAME && Y >= 0 && Y < FRAME)
                    s_frame[Y * FRAME + X] = v;
            }
        }
    } else if (f->factor > 1.0f) {
        int fw = (int)floorf(f->w * f->factor + 0.5f), fh = (int)floorf(f->h * f->factor + 0.5f), X, Y;

        for (Y = 0; Y < fh; Y++) {
            int sy = (int)(Y / f->factor);
            int DY = f->top + Y;

            if (sy > f->h - 1) sy = f->h - 1;
            if (DY < 0 || DY >= FRAME)
                continue;
            for (X = 0; X < fw; X++) {
                int sx = (int)(X / f->factor);
                int DX = f->left + X;
                u8 v;

                if (sx > f->w - 1) sx = f->w - 1;
                if (DX < 0 || DX >= FRAME)
                    continue;
                v = s_canvas[(f->y0 + sy) * CANVAS + f->x0 + sx];
                if (v)
                    s_frame[DY * FRAME + DX] = v;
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
                if (cover >= 0.5f * inv * inv && DX >= 0 && DX < FRAME && DY >= 0 && DY < FRAME)
                    s_frame[DY * FRAME + DX] = (u8)nearest_colour(f->pal, ar / cover, ag / cover, ab / cover);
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
    place(f, !front);
    f->t = 0;
    f->loaded = 1;
    return 1;
}

/* Lay the picture at the slot's current tick into the first pair of a
 * freshly read sheet, both halves. 1 when done; 0 when the fill has no cells
 * for this member, and the caller plays the baked strip instead. */
int platrevamp_blackanim_lay(int slot, int character, u8 *raw, u32 bytes)
{
    struct face *f;
    int x, y;

    if (slot < 0 || slot >= MAX_MON_SPRITES || raw == NULL || bytes < PAIR_BYTES)
        return 0;
    f = &s_face[slot];
    if (f->character != character || !f->loaded) {
        if (!load(f, character))
            return 0;
    }
    compose(f, f->t);
    frame_of(f);
    for (y = 0; y < FRAME; y++) {
        u8 *row = raw + y * ROW_BYTES;

        memset(row, 0, ROW_BYTES);
        for (x = 0; x < FRAME; x++) {
            u8 v = s_frame[y * FRAME + x];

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

/* Once a frame, per drawn sprite: the loop's clock. 1 when the picture can
 * have changed and the page wants laying again. */
int platrevamp_blackanim_tick(int slot)
{
    struct face *f;

    if (slot < 0 || slot >= MAX_MON_SPRITES)
        return 0;
    f = &s_face[slot];
    if (!f->loaded || f->period <= 1)
        return 0;
    f->t = (f->t + 1) % f->period;
    return f->change ? f->change[f->t] : 0;
}
