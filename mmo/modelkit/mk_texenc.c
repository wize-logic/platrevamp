/* mk_texenc.c -- RGBA8 images to DS texture formats.
 *
 * Every format the TEX0 block carries: A3I5, 4/16/256-colour palettes, the
 * 4x4-block compressed format, A5I3 and direct colour. Palettes are exact when
 * the image has few enough RGB555 colours and median-cut otherwise. The 4x4
 * encoder picks, per block, exact colours where they fit and otherwise the two
 * farthest colours with the hardware's interpolated modes, sharing identical
 * palette chunks between blocks.
 */

#include "mk.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct mk_texout {
    int fmt, w, h, color0;
    mk_buf texel;      /* texel bytes */
    mk_buf idx;        /* 4x4 palette-index words */
    mk_buf pal;        /* RGB555 palette */
} mk_texout;

static u16 to555(const u8 *p)
{
    return (u16)((p[0] >> 3) | (p[1] >> 3) << 5 | (p[2] >> 3) << 10);
}
static int dist555(u16 a, u16 b)
{
    int d = 0;
    for (int s = 0; s < 15; s += 5) {
        int x = ((a >> s) & 31) - ((b >> s) & 31);
        d += x * x;
    }
    return d;
}

/* ---------------------------------------------------------------- palette */
typedef struct {
    u16 c;
    int n;
} ccount;

static int cmp_r(const void *a, const void *b) { return (((const ccount *)a)->c & 31) - (((const ccount *)b)->c & 31); }
static int cmp_g(const void *a, const void *b) { return ((((const ccount *)a)->c >> 5) & 31) - ((((const ccount *)b)->c >> 5) & 31); }
static int cmp_b(const void *a, const void *b) { return ((((const ccount *)a)->c >> 10) & 31) - ((((const ccount *)b)->c >> 10) & 31); }

/* Median cut over the distinct colours; writes up to k colours. */
static int median_cut(ccount *cs, int n, int k, u16 *out)
{
    typedef struct { int lo, hi; } box;
    box *bx = mk_alloc(sizeof(box) * (size_t)(k + 1));
    int nb = 1;
    bx[0].lo = 0;
    bx[0].hi = n;
    while (nb < k) {
        int best = -1, bestr = 0, axis = 0;
        for (int i = 0; i < nb; i++) {
            if (bx[i].hi - bx[i].lo < 2)
                continue;
            for (int a = 0; a < 3; a++) {
                int lo = 31, hi = 0;
                for (int j = bx[i].lo; j < bx[i].hi; j++) {
                    int v = (cs[j].c >> (5 * a)) & 31;
                    if (v < lo) lo = v;
                    if (v > hi) hi = v;
                }
                if (hi - lo > bestr) {
                    bestr = hi - lo;
                    best = i;
                    axis = a;
                }
            }
        }
        if (best < 0)
            break;
        box *b = &bx[best];
        qsort(cs + b->lo, (size_t)(b->hi - b->lo), sizeof(ccount), axis == 0 ? cmp_r : axis == 1 ? cmp_g : cmp_b);
        long tot = 0, acc = 0;
        for (int j = b->lo; j < b->hi; j++)
            tot += cs[j].n;
        int mid = b->lo + 1;
        for (int j = b->lo; j < b->hi - 1; j++) {
            acc += cs[j].n;
            if (acc * 2 >= tot) {
                mid = j + 1;
                break;
            }
        }
        bx[nb].lo = mid;
        bx[nb].hi = b->hi;
        b->hi = mid;
        nb++;
    }
    for (int i = 0; i < nb; i++) {
        long r = 0, g = 0, bb = 0, t = 0;
        for (int j = bx[i].lo; j < bx[i].hi; j++) {
            r += (cs[j].c & 31) * (long)cs[j].n;
            g += ((cs[j].c >> 5) & 31) * (long)cs[j].n;
            bb += ((cs[j].c >> 10) & 31) * (long)cs[j].n;
            t += cs[j].n;
        }
        if (!t)
            t = 1;
        out[i] = (u16)((r / t) | (g / t) << 5 | (bb / t) << 10);
    }
    free(bx);
    return nb;
}

/* Palette of at most k colours for the opaque-enough pixels. */
static int build_palette(const u8 *px, int npx, int k, int alphaCut, u16 *pal)
{
    int *hist = mk_alloc(sizeof(int) * 32768);
    for (int i = 0; i < npx; i++)
        if (px[4 * i + 3] >= alphaCut)
            hist[to555(px + 4 * i)]++;
    ccount *cs = mk_alloc(sizeof(ccount) * 32768);
    int n = 0;
    for (int c = 0; c < 32768; c++)
        if (hist[c]) {
            cs[n].c = (u16)c;
            cs[n].n = hist[c];
            n++;
        }
    int out;
    if (n <= k) {
        for (int i = 0; i < n; i++)
            pal[i] = cs[i].c;
        out = n;
    } else
        out = median_cut(cs, n, k, pal);
    free(hist);
    free(cs);
    if (out == 0) {
        pal[0] = 0;
        out = 1;
    }
    return out;
}

static int nearest(const u16 *pal, int n, u16 c)
{
    int best = 0, bd = 1 << 30;
    for (int i = 0; i < n; i++) {
        int d = dist555(pal[i], c);
        if (d < bd) {
            bd = d;
            best = i;
            if (!d)
                break;
        }
    }
    return best;
}

/* ---------------------------------------------------------------- 4x4 */
static u32 chunk_find(mk_buf *pal, const u16 *c, int n)
{
    /* palette offsets are in units of two colours */
    int total = (int)(pal->n / 2);
    for (int at = 0; at + n <= total; at += 2) {
        int ok = 1;
        for (int k = 0; k < n && ok; k++)
            ok = rd16(pal->p + 2 * (at + k)) == c[k];
        if (ok)
            return (u32)(at / 2);
    }
    u32 at = (u32)(total / 2);
    for (int k = 0; k < n; k++)
        buf_u16(pal, c[k]);
    if (n & 1)
        buf_u16(pal, 0);
    return at;
}

/* hardware interpolation of modes 1 and 3, per 5-bit channel */
static void interp(u16 c0, u16 c1, int transparent, u16 *q)
{
    q[0] = c0;
    q[1] = c1;
    q[2] = q[3] = 0;
    for (int s = 0; s < 15; s += 5) {
        int x = (c0 >> s) & 31, y = (c1 >> s) & 31;
        if (transparent)
            q[2] |= (u16)(((x + y) / 2) << s);
        else {
            q[2] |= (u16)(((x * 5 + y * 3) / 8) << s);
            q[3] |= (u16)(((x * 3 + y * 5) / 8) << s);
        }
    }
}

static long block_err(const u16 *col, const int *trans, const u16 *pal, int n)
{
    long e = 0;
    for (int i = 0; i < 16; i++)
        if (!trans[i])
            e += dist555(pal[nearest(pal, n, col[i])], col[i]);
    return e;
}

/* endpoints: the extremes of the opaque colours along their principal axis */
static void endpoints(const u16 *col, const int *trans, u16 *e0, u16 *e1)
{
    float m[3] = {0, 0, 0}, cov[9] = {0};
    int n = 0;
    for (int i = 0; i < 16; i++)
        if (!trans[i]) {
            for (int c = 0; c < 3; c++)
                m[c] += (float)((col[i] >> (5 * c)) & 31);
            n++;
        }
    for (int c = 0; c < 3; c++)
        m[c] /= (float)n;
    for (int i = 0; i < 16; i++)
        if (!trans[i])
            for (int a = 0; a < 3; a++)
                for (int b = 0; b < 3; b++)
                    cov[a * 3 + b] += ((float)((col[i] >> (5 * a)) & 31) - m[a]) *
                                      ((float)((col[i] >> (5 * b)) & 31) - m[b]);
    float v[3] = {1, 1, 1};
    for (int it = 0; it < 16; it++) {
        float w[3];
        for (int a = 0; a < 3; a++)
            w[a] = cov[a * 3] * v[0] + cov[a * 3 + 1] * v[1] + cov[a * 3 + 2] * v[2];
        float l = sqrtf(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]);
        if (l < 1e-6f)
            break;
        for (int a = 0; a < 3; a++)
            v[a] = w[a] / l;
    }
    float lo = 1e9f, hi = -1e9f;
    for (int i = 0; i < 16; i++)
        if (!trans[i]) {
            float p = 0;
            for (int c = 0; c < 3; c++)
                p += ((float)((col[i] >> (5 * c)) & 31) - m[c]) * v[c];
            lo = fminf(lo, p);
            hi = fmaxf(hi, p);
        }
    *e0 = *e1 = 0;
    for (int c = 0; c < 3; c++) {
        int a = (int)lroundf(m[c] + v[c] * lo), b = (int)lroundf(m[c] + v[c] * hi);
        a = a < 0 ? 0 : a > 31 ? 31 : a;
        b = b < 0 ? 0 : b > 31 ? 31 : b;
        *e0 |= (u16)(a << (5 * c));
        *e1 |= (u16)(b << (5 * c));
    }
}

/* k colours for a block by k-means in RGB555, seeded from distinct colours */
static void kmeans555(const u16 *col, const int *trans, u16 *out, int k)
{
    int n = 0;
    u16 pts[16];
    for (int i = 0; i < 16; i++)
        if (!trans[i])
            pts[n++] = col[i];
    for (int j = 0; j < k; j++)
        out[j] = pts[(j * n) / k];
    for (int it = 0; it < 8; it++) {
        int sum[4][3] = {{0}}, cnt[4] = {0};
        for (int i = 0; i < n; i++) {
            int j = nearest(out, k, pts[i]);
            cnt[j]++;
            for (int c = 0; c < 3; c++)
                sum[j][c] += (pts[i] >> (5 * c)) & 31;
        }
        for (int j = 0; j < k; j++)
            if (cnt[j]) {
                u16 v = 0;
                for (int c = 0; c < 3; c++)
                    v |= (u16)(((sum[j][c] + cnt[j] / 2) / cnt[j]) << (5 * c));
                out[j] = v;
            }
    }
}

static void encode_4x4(const u8 *px, int w, int h, mk_texout *o)
{
    for (int by = 0; by < h / 4; by++)
        for (int bx = 0; bx < w / 4; bx++) {
            u16 col[16];
            int trans[16], nt = 0;
            for (int y = 0; y < 4; y++)
                for (int x = 0; x < 4; x++) {
                    const u8 *p = px + ((size_t)(by * 4 + y) * (size_t)w + (size_t)(bx * 4 + x)) * 4;
                    int i = y * 4 + x;
                    trans[i] = p[3] < 128;
                    nt += trans[i];
                    col[i] = to555(p);
                }
            u16 uniq[16];
            int nu = 0;
            for (int i = 0; i < 16; i++) {
                if (trans[i])
                    continue;
                int seen = 0;
                for (int k = 0; k < nu; k++)
                    if (uniq[k] == col[i])
                        seen = 1;
                if (!seen)
                    uniq[nu++] = col[i];
            }
            u32 texels = 0;
            u16 pidx;
            int cap = nt ? 3 : 4;
            if (nu <= cap) {
                u16 c[4] = {0, 0, 0, 0};
                for (int k = 0; k < nu; k++)
                    c[k] = uniq[k];
                u32 at = chunk_find(&o->pal, c, 4);
                int mode = nt ? 0 : 2;   /* 3 colours + transparent, or 4 */
                pidx = (u16)((at & 0x3FFF) | (u32)mode << 14);
                for (int i = 0; i < 16; i++) {
                    int v;
                    if (trans[i])
                        v = 3;
                    else
                        for (v = 0; v < nu && uniq[v] != col[i]; v++)
                            ;
                    texels |= (u32)v << (2 * i);
                }
            } else {
                /* too many colours: try an interpolated pair (modes 1/3,
                 * two palette entries) and explicit k-means colours
                 * (modes 0/2, four entries); keep the smaller error */
                int ncol = nt ? 3 : 4;
                u16 km[4];
                kmeans555(col, trans, km, ncol);
                u16 e0, e1;
                endpoints(col, trans, &e0, &e1);
                u16 ip[4];
                interp(e0, e1, nt, ip);
                long errK = block_err(col, trans, km, ncol), errI = block_err(col, trans, ip, ncol);
                /* refine the pair: nudge each endpoint while it helps */
                for (int it = 0; it < 24; it++) {
                    int improved = 0;
                    for (int which = 0; which < 2; which++)
                        for (int ch = 0; ch < 15; ch += 5)
                            for (int dlt = -1; dlt <= 1; dlt += 2) {
                                u16 a0 = e0, a1 = e1;
                                u16 *t = which ? &a1 : &a0;
                                int v = ((*t >> ch) & 31) + dlt;
                                if (v < 0 || v > 31)
                                    continue;
                                *t = (u16)((*t & ~(31 << ch)) | v << ch);
                                u16 q[4];
                                interp(a0, a1, nt, q);
                                long e = block_err(col, trans, q, ncol);
                                if (e < errI) {
                                    errI = e;
                                    e0 = a0;
                                    e1 = a1;
                                    memcpy(ip, q, sizeof q);
                                    improved = 1;
                                }
                            }
                    if (!improved)
                        break;
                }
                const u16 *use;
                u32 at;
                int mode;
                if (errI <= errK) {
                    u16 c2[2] = {e0, e1};
                    at = chunk_find(&o->pal, c2, 2);
                    mode = nt ? 1 : 3;
                    use = ip;
                } else {
                    u16 c4[4] = {km[0], km[1], km[2], nt ? 0 : km[3]};
                    at = chunk_find(&o->pal, c4, 4);
                    mode = nt ? 0 : 2;
                    use = km;
                }
                pidx = (u16)((at & 0x3FFF) | (u32)mode << 14);
                for (int i = 0; i < 16; i++) {
                    int v = trans[i] ? 3 : nearest(use, ncol, col[i]);
                    texels |= (u32)v << (2 * i);
                }
            }
            buf_u32(&o->texel, texels);
            buf_u16(&o->idx, pidx);
        }
}

/* ---------------------------------------------------------------- entry */
static int alpha_kind(const u8 *px, int n)
{
    int binary = 0;
    for (int i = 0; i < n; i++) {
        int a = px[4 * i + 3];
        if (a != 255 && a != 0)
            return 2;
        if (a == 0)
            binary = 1;
    }
    return binary;
}

int mk_tex_choose(const u8 *px, int w, int h)
{
    int n = w * h;
    int ak = alpha_kind(px, n);
    u16 pal[257];
    int nc = build_palette(px, n, 257, ak == 2 ? 1 : 128, pal);
    if (ak == 2)
        return nc <= 8 ? MK_TEXFMT_A5I3 : MK_TEXFMT_A3I5;
    int room = ak ? 1 : 0;
    if (nc + room <= 4)
        return MK_TEXFMT_PAL4;
    if (nc + room <= 16)
        return MK_TEXFMT_PAL16;
    if (nc + room <= 256)
        return MK_TEXFMT_PAL256;
    return MK_TEXFMT_COMP4x4;
}

/* Encode px (w*h RGBA8) as fmt. color0 asks palette index 0 to be the
 * transparent one; it is forced on when a palette format has transparency. */
void mk_tex_encode(const u8 *px, int w, int h, int fmt, int color0, mk_texout *o)
{
    memset(o, 0, sizeof *o);
    o->fmt = fmt;
    o->w = w;
    o->h = h;
    int n = w * h;
    if (fmt == MK_TEXFMT_DIRECT) {
        for (int i = 0; i < n; i++)
            buf_u16(&o->texel, (u16)(to555(px + 4 * i) | (px[4 * i + 3] >= 128 ? 0x8000 : 0)));
        return;
    }
    if (fmt == MK_TEXFMT_COMP4x4) {
        encode_4x4(px, w, h, o);
        return;
    }
    if (fmt == MK_TEXFMT_A3I5 || fmt == MK_TEXFMT_A5I3) {
        int k = fmt == MK_TEXFMT_A3I5 ? 32 : 8;
        u16 pal[32];
        int np = build_palette(px, n, k, 1, pal);
        for (int i = 0; i < np; i++)
            buf_u16(&o->pal, pal[i]);
        for (int i = 0; i < n; i++) {
            int a = px[4 * i + 3], ci = a ? nearest(pal, np, to555(px + 4 * i)) : 0;
            if (fmt == MK_TEXFMT_A3I5)
                buf_u8(&o->texel, (u8)(ci | ((a * 7 + 127) / 255) << 5));
            else
                buf_u8(&o->texel, (u8)(ci | ((a * 31 + 127) / 255) << 3));
        }
        return;
    }
    int bits = fmt == MK_TEXFMT_PAL4 ? 2 : fmt == MK_TEXFMT_PAL16 ? 4 : 8;
    int cap = 1 << bits;
    int trans = alpha_kind(px, n) != 0;
    if (trans)
        color0 = 1;
    o->color0 = color0;
    u16 pal[256];
    int np = build_palette(px, n, cap - (color0 ? 1 : 0), 128, pal + (color0 ? 1 : 0));
    if (color0) {
        pal[0] = 0;
        np++;
    }
    for (int i = 0; i < np; i++)
        buf_u16(&o->pal, pal[i]);
    u8 acc = 0;
    int nb = 0;
    for (int i = 0; i < n; i++) {
        int ci;
        if (color0 && px[4 * i + 3] < 128)
            ci = 0;
        else
            ci = (color0 ? 1 : 0) + nearest(pal + (color0 ? 1 : 0), np - (color0 ? 1 : 0), to555(px + 4 * i));
        acc |= (u8)(ci << nb);
        nb += bits;
        if (nb == 8) {
            buf_u8(&o->texel, acc);
            acc = 0;
            nb = 0;
        }
    }
}

/* A second palette for an image that shares this texture's indices: sample
 * the colour each index takes in that image. */
void mk_tex_repalette(const mk_texout *base, const u8 *px, mk_buf *pal)
{
    int n = base->w * base->h;
    int bits = base->fmt == MK_TEXFMT_PAL4 ? 2 : base->fmt == MK_TEXFMT_PAL16 ? 4 :
               base->fmt == MK_TEXFMT_PAL256 ? 8 : 0;
    int np = (int)(base->pal.n / 2);
    u16 *out = mk_alloc(sizeof(u16) * (size_t)(np + 1));
    for (int i = 0; i < np; i++)
        out[i] = rd16(base->pal.p + 2 * i);
    for (int i = 0; i < n; i++) {
        int ci;
        if (bits)
            ci = (base->texel.p[(size_t)i * (size_t)bits / 8] >> ((i * bits) & 7)) & ((1 << bits) - 1);
        else if (base->fmt == MK_TEXFMT_A3I5)
            ci = base->texel.p[i] & 31;
        else if (base->fmt == MK_TEXFMT_A5I3)
            ci = base->texel.p[i] & 7;
        else
            continue;
        if (ci < np && px[4 * i + 3] >= 1)
            out[ci] = to555(px + 4 * i);
    }
    for (int i = 0; i < np; i++)
        buf_u16(pal, out[i]);
    free(out);
}

void mk_texout_free(mk_texout *o)
{
    buf_free(&o->texel);
    buf_free(&o->idx);
    buf_free(&o->pal);
}
