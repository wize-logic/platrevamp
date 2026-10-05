/* mk_g3d.c -- G3D file parsing, texture decoding, animation evaluation and the
 * resource dictionary writer. Structure layouts are NitroSystem's
 * include/nnsys/g3d/binres/res_struct.h; evaluation follows
 * libraries/g3d/src/anm/nsb{ca,ta,tp,ma,va}.c. */

#include "mk.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

const char *const mk_texfmt_names[8] = {"none", "a3i5", "pal4", "pal16",
                                        "pal256", "comp4x4", "a5i3", "direct"};
const char *const mk_anm_kind_names[MK_ANM_KINDS] = {"joint", "texsrt", "texpat", "matcolor",
                                                     "visibility"};

#define FX(v) ((float)(v) / 4096.0f)

void mk_name_read(mk_name *n, const u8 *p)
{
    memcpy(n->s, p, MK_NAME);
    n->s[MK_NAME] = 0;
}

/* ------------------------------------------------------------ dictionary */
int mk_dict_read(const u8 *base, size_t avail, mk_dict *d)
{
    memset(d, 0, sizeof *d);
    if (avail < 8)
        return -1;
    int n = base[1];
    u16 ofsEntry = rd16(base + 6);
    if ((size_t)ofsEntry + 4 > avail)
        return -1;
    const u8 *hdr = base + ofsEntry;
    int unit = rd16(hdr), ofsName = rd16(hdr + 2);
    if ((size_t)ofsEntry + (size_t)ofsName + 16u * (size_t)n > avail ||
        (size_t)ofsEntry + 4 + (size_t)unit * (size_t)n > avail)
        return -1;
    d->count = n;
    d->unit = unit;
    d->names = mk_alloc(sizeof(mk_name) * (size_t)(n + 1));
    d->data = mk_alloc(sizeof(u8 *) * (size_t)(n + 1));
    for (int i = 0; i < n; i++) {
        mk_name_read(&d->names[i], hdr + ofsName + 16 * i);
        d->data[i] = hdr + 4 + unit * i;
    }
    return 0;
}

void mk_dict_free(mk_dict *d)
{
    free(d->names);
    free(d->data);
    memset(d, 0, sizeof *d);
}

int mk_dict_find(const mk_dict *d, const char *name)
{
    for (int i = 0; i < d->count; i++)
        if (!strncmp(d->names[i].s, name, MK_NAME))
            return i;
    return -1;
}

/* Patricia tree in NitroSystem's shape: the root (node 0) carries refBit 127
 * and only its left link; a name's bit b is (word[b>>5] >> (b&31)) & 1, and a
 * search descends while the parent's refBit is greater than the child's. */
static int name_bit(const u8 *nm, int b)
{
    return (nm[b >> 3] >> (b & 7)) & 1;
}

void mk_dict_write(mk_buf *b, int count, const char *const *names, int unit, const u8 *data)
{
    u8 (*nm)[16] = mk_alloc(16 * (size_t)(count + 1));
    for (int i = 0; i < count; i++)
        strncpy((char *)nm[i], names[i], 16);
    struct tn { u8 ref, l, r, e; } *t = mk_alloc(sizeof(struct tn) * (size_t)(count + 1));
    static const u8 zero[16];
    t[0].ref = 127;
    t[0].l = t[0].r = t[0].e = 0;
    int nn = 1;
    for (int i = 0; i < count; i++) {
        const u8 *k = nm[i];
        /* search */
        int p = 0, x = t[0].l;
        while (t[p].ref > t[x].ref) {
            p = x;
            x = name_bit(k, t[x].ref) ? t[x].r : t[x].l;
        }
        const u8 *xk = (x == 0) ? zero : nm[t[x].e];
        int d = -1;
        for (int bit = 127; bit >= 0; bit--)
            if (name_bit(k, bit) != name_bit(xk, bit)) {
                d = bit;
                break;
            }
        if (d < 0)
            continue;   /* duplicate name: the first one wins, as lookup would */
        p = 0;
        x = t[0].l;
        while (t[p].ref > t[x].ref && t[x].ref > d) {
            p = x;
            x = name_bit(k, t[x].ref) ? t[x].r : t[x].l;
        }
        int n = nn++;
        t[n].ref = (u8)d;
        t[n].e = (u8)i;
        if (name_bit(k, d)) {
            t[n].r = (u8)n;
            t[n].l = (u8)x;
        } else {
            t[n].l = (u8)n;
            t[n].r = (u8)x;
        }
        if (p == 0)
            t[0].l = (u8)n;
        else if (name_bit(k, t[p].ref))
            t[p].r = (u8)n;
        else
            t[p].l = (u8)n;
    }
    size_t ofsEntry = 8 + 4 * (size_t)(count + 1);
    size_t size = ofsEntry + 4 + (size_t)unit * (size_t)count + 16 * (size_t)count;
    buf_u8(b, 0);
    buf_u8(b, (u8)count);
    buf_u16(b, (u16)size);
    buf_u16(b, 8);
    buf_u16(b, (u16)ofsEntry);
    for (int i = 0; i <= count; i++) {
        buf_u8(b, t[i].ref);
        buf_u8(b, t[i].l);
        buf_u8(b, t[i].r);
        buf_u8(b, t[i].e);
    }
    buf_u16(b, (u16)unit);
    buf_u16(b, (u16)(4 + unit * count));
    buf_put(b, data, (size_t)unit * (size_t)count);
    buf_put(b, nm, 16 * (size_t)count);
    free(nm);
    free(t);
}

/* ------------------------------------------------------------ TEX0 */
static int parse_tex0(const u8 *blk, size_t avail, mk_texset *ts)
{
    memset(ts, 0, sizeof *ts);
    if (avail < 60)
        return -1;
    u32 texOfs = rd32(blk + 20), texDict = rd16(blk + 14);
    u32 cmpOfs = rd32(blk + 36), cmpIdxOfs = rd32(blk + 40);
    u32 palDict = rd16(blk + 52), palOfs = rd32(blk + 56);
    u32 texSize = (u32)rd16(blk + 12) << 3, cmpSize = (u32)rd16(blk + 28) << 3;
    (void)texSize;
    (void)cmpSize;
    mk_dict td, pd;
    if (mk_dict_read(blk + texDict, avail - texDict, &td))
        return -1;
    if (palDict >= avail || mk_dict_read(blk + palDict, avail - palDict, &pd)) {
        mk_dict_free(&td);
        return -1;
    }
    ts->ntex = td.count;
    ts->tex = mk_alloc(sizeof(mk_tex) * (size_t)(td.count + 1));
    for (int i = 0; i < td.count; i++) {
        mk_tex *t = &ts->tex[i];
        t->name = td.names[i];
        t->param = rd32(td.data[i]);
        t->extra = rd32(td.data[i] + 4);
        t->fmt = (t->param >> 26) & 7;
        t->w = 8 << ((t->param >> 20) & 7);
        t->h = 8 << ((t->param >> 23) & 7);
        t->color0 = (t->param >> 29) & 1;
        u32 addr = (t->param & 0xFFFF) << 3;
        static const int bpp[8] = {0, 8, 2, 4, 8, 2, 8, 16};
        size_t sz = (size_t)t->w * (size_t)t->h * (size_t)bpp[t->fmt] / 8;
        u32 base = t->fmt == MK_TEXFMT_COMP4x4 ? cmpOfs : texOfs;
        if ((size_t)base + addr + sz > avail) {
            mk_warn("texture %s runs past TEX0", t->name.s);
            t->fmt = MK_TEXFMT_NONE;
            continue;
        }
        t->data = blk + base + addr;
        t->size = sz;
        if (t->fmt == MK_TEXFMT_COMP4x4) {
            if ((size_t)cmpIdxOfs + addr / 2 + sz / 2 > avail) {
                t->fmt = MK_TEXFMT_NONE;
                continue;
            }
            t->idx4x4 = blk + cmpIdxOfs + addr / 2;
        }
    }
    ts->npal = pd.count;
    ts->pal = mk_alloc(sizeof(mk_pal) * (size_t)(pd.count + 1));
    for (int i = 0; i < pd.count; i++) {
        mk_pal *p = &ts->pal[i];
        p->name = pd.names[i];
        p->offset = rd16(pd.data[i]);
        p->flag = rd16(pd.data[i] + 2);
        size_t at = (size_t)palOfs + ((size_t)p->offset << 3);
        if (at > avail)
            at = avail;
        p->data = blk + at;
        p->avail = (avail - at) / 2;
    }
    mk_dict_free(&td);
    mk_dict_free(&pd);
    return 0;
}

u8 *mk_tex_decode(const mk_tex *t, const mk_pal *p)
{
    int w = t->w, h = t->h;
    u8 *o = mk_alloc((size_t)w * (size_t)h * 4);
    const u8 *d = t->data;
    size_t npal = p ? p->avail : 0;
#define PAL(i) ((size_t)(i) < npal ? rd16(p->data + 2 * (size_t)(i)) : 0x7C1F)
    for (int y = 0; y < h && t->fmt != MK_TEXFMT_COMP4x4; y++)
        for (int x = 0; x < w; x++) {
            size_t i = (size_t)y * (size_t)w + (size_t)x;
            u8 *px = o + i * 4;
            int idx, a = 255;
            switch (t->fmt) {
            case MK_TEXFMT_A3I5:
                idx = d[i] & 31;
                a = (d[i] >> 5) * 255 / 7;
                rgb555(PAL(idx), px);
                px[3] = (u8)a;
                break;
            case MK_TEXFMT_A5I3:
                idx = d[i] & 7;
                a = (d[i] >> 3) * 255 / 31;
                rgb555(PAL(idx), px);
                px[3] = (u8)a;
                break;
            case MK_TEXFMT_PAL4:
                idx = (d[i >> 2] >> ((i & 3) * 2)) & 3;
                goto pal;
            case MK_TEXFMT_PAL16:
                idx = (d[i >> 1] >> ((i & 1) * 4)) & 15;
                goto pal;
            case MK_TEXFMT_PAL256:
                idx = d[i];
            pal:
                rgb555(PAL(idx), px);
                px[3] = (t->color0 && idx == 0) ? 0 : 255;
                break;
            case MK_TEXFMT_DIRECT: {
                u16 c = rd16(d + i * 2);
                rgb555(c, px);
                px[3] = (c & 0x8000) ? 255 : 0;
                break;
            }
            default:
                px[0] = 255; px[1] = 0; px[2] = 255; px[3] = 255;
            }
        }
    if (t->fmt == MK_TEXFMT_COMP4x4) {
        int bw = w / 4;
        for (int by = 0; by < h / 4; by++)
            for (int bx = 0; bx < bw; bx++) {
                size_t bi = (size_t)by * (size_t)bw + (size_t)bx;
                u32 texels = rd32(d + bi * 4);
                u16 pi = rd16(t->idx4x4 + bi * 2);
                size_t base = (size_t)(pi & 0x3FFF) * 2;
                int mode = pi >> 14;
                u8 c[4][4];
                rgb555(PAL(base), c[0]);
                rgb555(PAL(base + 1), c[1]);
                c[0][3] = c[1][3] = 255;
                switch (mode) {
                case 0:
                    rgb555(PAL(base + 2), c[2]);
                    c[2][3] = 255;
                    memset(c[3], 0, 4);
                    break;
                case 1: case 3: {
                    /* interpolated in 5-bit channels, as the hardware does */
                    u16 p0 = PAL(base), p1 = PAL(base + 1), q2 = 0, q3 = 0;
                    for (int sh = 0; sh < 15; sh += 5) {
                        int x = (p0 >> sh) & 31, y = (p1 >> sh) & 31;
                        if (mode == 1)
                            q2 |= (u16)(((x + y) / 2) << sh);
                        else {
                            q2 |= (u16)(((x * 5 + y * 3) / 8) << sh);
                            q3 |= (u16)(((x * 3 + y * 5) / 8) << sh);
                        }
                    }
                    rgb555(q2, c[2]);
                    c[2][3] = 255;
                    if (mode == 1)
                        memset(c[3], 0, 4);
                    else {
                        rgb555(q3, c[3]);
                        c[3][3] = 255;
                    }
                    break;
                }
                case 2:
                    rgb555(PAL(base + 2), c[2]);
                    rgb555(PAL(base + 3), c[3]);
                    c[2][3] = c[3][3] = 255;
                    break;
                }
                for (int yy = 0; yy < 4; yy++)
                    for (int xx = 0; xx < 4; xx++) {
                        int v = (texels >> ((yy * 4 + xx) * 2)) & 3;
                        u8 *px = o + (((size_t)(by * 4 + yy) * (size_t)w) + (size_t)(bx * 4 + xx)) * 4;
                        memcpy(px, c[v], 4);
                    }
            }
    }
#undef PAL
    return o;
}

/* ------------------------------------------------------------ MDL0 */
static int parse_node(const u8 *p, size_t avail, mk_node *n)
{
    if (avail < 4)
        return -1;
    n->flag = rd16(p);
    s16 a00 = rds16(p + 2);
    const u8 *q = p + 4, *end = p + avail;
    n->s[0] = n->s[1] = n->s[2] = 1;
    n->invs[0] = n->invs[1] = n->invs[2] = 1;
    memset(n->r, 0, sizeof n->r);
    n->r[0] = n->r[4] = n->r[8] = 1;
    if (!(n->flag & 1)) {
        if (q + 12 > end)
            return -1;
        for (int i = 0; i < 3; i++)
            n->t[i] = FX(rds32(q + 4 * i));
        q += 12;
    }
    if (!(n->flag & 2)) {
        if (n->flag & 8) {
            static const u8 pu[9][4] = {{4, 5, 7, 8}, {3, 5, 6, 8}, {3, 4, 6, 7},
                                        {1, 2, 7, 8}, {0, 2, 6, 8}, {0, 1, 6, 7},
                                        {1, 2, 4, 5}, {0, 2, 3, 5}, {0, 1, 3, 4}};
            if (q + 4 > end)
                return -1;
            float A = FX(rds16(q)), B = FX(rds16(q + 2));
            int piv = (n->flag >> 4) & 15;
            if (piv > 8)
                return -1;
            memset(n->r, 0, sizeof n->r);
            n->r[piv] = (n->flag & 0x100) ? -1.0f : 1.0f;
            n->r[pu[piv][0]] = A;
            n->r[pu[piv][1]] = B;
            n->r[pu[piv][2]] = (n->flag & 0x200) ? -B : B;
            n->r[pu[piv][3]] = (n->flag & 0x400) ? -A : A;
            q += 4;
        } else {
            if (q + 16 > end)
                return -1;
            n->r[0] = FX(a00);
            for (int i = 0; i < 8; i++)
                n->r[1 + i] = FX(rds16(q + 2 * i));
            q += 16;
        }
    }
    if (!(n->flag & 4)) {
        if (q + 24 > end)
            return -1;
        for (int i = 0; i < 3; i++) {
            n->s[i] = FX(rds32(q + 4 * i));
            n->invs[i] = FX(rds32(q + 12 + 4 * i));
        }
    }
    return 0;
}

static int parse_model(const u8 *m, size_t avail, mk_model *md, char *err, size_t ec)
{
    if (avail < 64 + 8) {
        snprintf(err, ec, "model header truncated");
        return -1;
    }
    u32 size = rd32(m);
    if (size > avail)
        size = (u32)avail;
    u32 ofsSbc = rd32(m + 4), ofsMat = rd32(m + 8), ofsShp = rd32(m + 12), ofsEvp = rd32(m + 16);
    const u8 *in = m + 20;
    md->sbcType = in[0];
    md->scalingRule = in[1];
    md->texMtxMode = in[2];
    md->numNode = in[3];
    md->numMat = in[4];
    md->numShp = in[5];
    md->firstUnusedMtxStackID = in[6];
    md->posScale = FX(rds32(in + 8));
    md->invPosScale = FX(rds32(in + 12));
    md->numVertex = rd16(in + 16);
    md->numPolygon = rd16(in + 18);
    md->numTriangle = rd16(in + 20);
    md->numQuad = rd16(in + 22);
    for (int i = 0; i < 6; i++)
        md->box[i] = FX(rds16(in + 24 + 2 * i));
    md->boxPosScale = FX(rds32(in + 36));
    if (ofsSbc >= size || ofsMat >= size || ofsShp >= size) {
        snprintf(err, ec, "model offsets out of range");
        return -1;
    }
    md->sbc = m + ofsSbc;
    md->sbcLen = ofsMat - ofsSbc;
    /* nodes */
    const u8 *ni = m + 64;
    mk_dict nd;
    if (mk_dict_read(ni, size - 64, &nd)) {
        snprintf(err, ec, "node dictionary unreadable");
        return -1;
    }
    md->numNode = nd.count;
    md->nodes = mk_alloc(sizeof(mk_node) * (size_t)(nd.count + 1));
    for (int i = 0; i < nd.count; i++) {
        u32 o = rd32(nd.data[i]);
        md->nodes[i].name = nd.names[i];
        if (64 + o >= size || parse_node(ni + o, size - 64 - o, &md->nodes[i])) {
            snprintf(err, ec, "node %d unreadable", i);
            mk_dict_free(&nd);
            return -1;
        }
    }
    mk_dict_free(&nd);
    /* materials */
    const u8 *rm = m + ofsMat;
    mk_dict mdct;
    if (mk_dict_read(rm + 4, size - ofsMat - 4, &mdct)) {
        snprintf(err, ec, "material dictionary unreadable");
        return -1;
    }
    md->numMat = mdct.count;
    md->mats = mk_alloc(sizeof(mk_mat) * (size_t)(mdct.count + 1));
    for (int i = 0; i < mdct.count; i++) {
        mk_mat *mt = &md->mats[i];
        u32 o = rd32(mdct.data[i]);
        mt->name = mdct.names[i];
        mt->tex = mt->pal = -1;
        if (ofsMat + o + 44 > size) {
            snprintf(err, ec, "material %d truncated", i);
            mk_dict_free(&mdct);
            return -1;
        }
        const u8 *p = rm + o;
        mt->itemTag = rd16(p);
        mt->diffAmb = rd32(p + 4);
        mt->specEmi = rd32(p + 8);
        mt->polyAttr = rd32(p + 12);
        mt->polyAttrMask = rd32(p + 16);
        mt->texImageParam = rd32(p + 20);
        mt->texImageParamMask = rd32(p + 24);
        mt->texPlttBase = rd16(p + 28);
        mt->flag = rd16(p + 30);
        mt->origW = rd16(p + 32);
        mt->origH = rd16(p + 34);
        mt->magW = FX(rds32(p + 36));
        mt->magH = FX(rds32(p + 40));
        mt->scaleS = mt->scaleT = 1;
        mt->sinR = 0;
        mt->cosR = 1;
        const u8 *q = p + 44;
        if (mt->flag & 1) {
            if (!(mt->flag & 2)) {
                mt->scaleS = FX(rds32(q));
                mt->scaleT = FX(rds32(q + 4));
                q += 8;
            }
            if (!(mt->flag & 4)) {
                mt->sinR = FX(rds16(q));
                mt->cosR = FX(rds16(q + 2));
                q += 4;
            }
            if (!(mt->flag & 8)) {
                mt->transS = FX(rds32(q));
                mt->transT = FX(rds32(q + 4));
            }
        }
    }
    /* texture/palette -> material lists */
    for (int which = 0; which < 2; which++) {
        u16 od = rd16(rm + 2 * which);
        mk_dict l;
        if (od == 0 || ofsMat + od >= size || mk_dict_read(rm + od, size - ofsMat - od, &l))
            continue;
        for (int i = 0; i < l.count; i++) {
            u16 off = rd16(l.data[i]);
            int cnt = l.data[i][2];
            for (int k = 0; k < cnt; k++) {
                if (ofsMat + off + (u32)k >= size)
                    break;
                int mi = rm[off + k];
                if (mi < md->numMat) {
                    if (which == 0)
                        md->mats[mi].texName = l.names[i];
                    else
                        md->mats[mi].palName = l.names[i];
                }
            }
        }
        mk_dict_free(&l);
    }
    mk_dict_free(&mdct);
    /* shapes */
    const u8 *rs = m + ofsShp;
    mk_dict sd;
    if (mk_dict_read(rs, size - ofsShp, &sd)) {
        snprintf(err, ec, "shape dictionary unreadable");
        return -1;
    }
    md->numShp = sd.count;
    md->shps = mk_alloc(sizeof(mk_shp) * (size_t)(sd.count + 1));
    for (int i = 0; i < sd.count; i++) {
        mk_shp *s = &md->shps[i];
        u32 o = rd32(sd.data[i]);
        s->name = sd.names[i];
        if (ofsShp + o + 16 > size) {
            snprintf(err, ec, "shape %d truncated", i);
            mk_dict_free(&sd);
            return -1;
        }
        const u8 *p = rs + o;
        s->itemTag = rd16(p);
        s->flag = rd32(p + 4);
        u32 ofsDL = rd32(p + 8), sizeDL = rd32(p + 12);
        if (ofsShp + o + ofsDL + sizeDL > size) {
            snprintf(err, ec, "shape %d display list out of range", i);
            mk_dict_free(&sd);
            return -1;
        }
        s->dl = p + ofsDL;
        s->dlLen = sizeDL;
    }
    mk_dict_free(&sd);
    /* envelope matrices, indexed by node; present when the SBC mixes */
    if (ofsEvp && ofsEvp < size && ofsEvp != ofsSbc) {
        size_t nev = (size - ofsEvp) / 84;
        if (nev > (size_t)md->numNode)
            nev = (size_t)md->numNode;
        for (size_t i = 0; i < nev; i++) {
            const u8 *p = m + ofsEvp + 84 * i;
            mk_node *n = &md->nodes[i];
            n->has_evp = 1;
            m4_identity(&n->invM);
            for (int r = 0; r < 4; r++)
                for (int c = 0; c < 3; c++)
                    n->invM.m[r * 4 + c] = FX(rds32(p + 4 * (r * 3 + c)));
            for (int k = 0; k < 9; k++)
                n->invN[k] = FX(rds32(p + 48 + 4 * k));
        }
        md->has_evp = nev > 0;
    }
    return 0;
}

int mk_bind_textures(mk_model *m, const mk_texset *ts)
{
    int found = 0;
    for (int i = 0; i < m->numMat; i++) {
        mk_mat *mt = &m->mats[i];
        mt->tex = mt->pal = -1;
        if (!ts)
            continue;
        for (int k = 0; k < ts->ntex; k++)
            if (mt->texName.s[0] && !strcmp(ts->tex[k].name.s, mt->texName.s))
                mt->tex = k;
        for (int k = 0; k < ts->npal; k++)
            if (mt->palName.s[0] && !strcmp(ts->pal[k].name.s, mt->palName.s))
                mt->pal = k;
        found += mt->tex >= 0;
    }
    return found;
}

/* ------------------------------------------------------------ animations */
static int parse_anim(const u8 *a, size_t avail, int kind, mk_anim *an)
{
    if (avail < 8)
        return -1;
    an->kind = kind;
    an->base = a;
    an->avail = avail;
    an->numFrame = rd16(a + 4);
    switch (kind) {
    case MK_ANM_JNT:
        if (avail < 16)
            return -1;
        an->numNode = rd16(a + 6);
        an->flag = rd32(a + 8);
        if (20 + 2 * (size_t)an->numNode > avail)
            return -1;
        return 0;
    case MK_ANM_VIS:
        an->numNode = rd16(a + 6);
        return 12 + ((size_t)an->numNode * (size_t)an->numFrame + 31) / 32 * 4 <= avail ? 0 : -1;
    case MK_ANM_SRT:
        an->flag = a[6];
        an->texMtxMode = a[7];
        return mk_dict_read(a + 8, avail - 8, &an->dict);
    case MK_ANM_PAT:
        if (avail < 16)
            return -1;
        return mk_dict_read(a + 12, avail - 12, &an->dict);
    case MK_ANM_MAT:
        an->flag = rd16(a + 6);
        return mk_dict_read(a + 8, avail - 8, &an->dict);
    }
    return -1;
}

int mk_g3d_sniff(const u8 *d, size_t n)
{
    static const char *const m[] = {"BMD0", "BTX0", "BCA0", "BTA0", "BTP0", "BMA0", "BVA0"};
    if (n < 16)
        return 0;
    for (int i = 0; i < 7; i++)
        if (!memcmp(d, m[i], 4))
            return 1;
    return 0;
}

int mk_g3d_load(const u8 *src, size_t n, mk_g3d *g, char *err, size_t ec)
{
    memset(g, 0, sizeof *g);
    if (!mk_g3d_sniff(src, n)) {
        snprintf(err, ec, "not a G3D file");
        return -1;
    }
    g->bytes = mk_alloc(n);
    memcpy(g->bytes, src, n);
    g->len = n;
    const u8 *d = g->bytes;
    memcpy(g->magic, d, 4);
    int nblk = rd16(d + 14);
    u32 hs = rd16(d + 12);
    if (hs < 16 || hs + 4u * (u32)nblk > n) {
        snprintf(err, ec, "bad header");
        return -1;
    }
    for (int b = 0; b < nblk; b++) {
        u32 bo = rd32(d + hs + 4 * b);
        if (bo + 8 > n) {
            snprintf(err, ec, "block %d out of range", b);
            return -1;
        }
        const u8 *blk = d + bo;
        size_t bsz = rd32(blk + 4);
        if (bsz > n - bo)
            bsz = n - bo;
        if (!memcmp(blk, "MDL0", 4)) {
            mk_dict md;
            if (mk_dict_read(blk + 8, bsz - 8, &md)) {
                snprintf(err, ec, "model set dictionary unreadable");
                return -1;
            }
            g->nmodel = md.count;
            g->models = mk_alloc(sizeof(mk_model) * (size_t)(md.count + 1));
            for (int i = 0; i < md.count; i++) {
                u32 o = rd32(md.data[i]);
                g->models[i].name = md.names[i];
                if (o >= bsz || parse_model(blk + o, bsz - o, &g->models[i], err, ec)) {
                    mk_dict_free(&md);
                    if (o >= bsz)
                        snprintf(err, ec, "model %d out of range", i);
                    return -1;
                }
            }
            mk_dict_free(&md);
        } else if (!memcmp(blk, "TEX0", 4)) {
            if (parse_tex0(blk, bsz, &g->tex)) {
                snprintf(err, ec, "TEX0 unreadable");
                return -1;
            }
            g->has_tex = 1;
        } else {
            static const char *const k[] = {"JNT0", "SRT0", "PAT0", "MAT0", "VIS0"};
            int kind = -1;
            for (int i = 0; i < 5; i++)
                if (!memcmp(blk, k[i], 4))
                    kind = i;
            if (kind < 0)
                continue;
            mk_dict ad;
            if (mk_dict_read(blk + 8, bsz - 8, &ad)) {
                snprintf(err, ec, "animation dictionary unreadable");
                return -1;
            }
            g->anims = mk_grow(g->anims, sizeof(mk_anim) * (size_t)(g->nanim + ad.count + 1));
            for (int i = 0; i < ad.count; i++) {
                u32 o = rd32(ad.data[i]);
                mk_anim *an = &g->anims[g->nanim];
                memset(an, 0, sizeof *an);
                an->name = ad.names[i];
                if (o >= bsz || parse_anim(blk + o, bsz - o, kind, an)) {
                    snprintf(err, ec, "%s animation %d unreadable", k[kind], i);
                    mk_dict_free(&ad);
                    return -1;
                }
                g->nanim++;
            }
            mk_dict_free(&ad);
        }
    }
    for (int i = 0; i < g->nmodel; i++)
        mk_bind_textures(&g->models[i], g->has_tex ? &g->tex : NULL);
    return 0;
}

void mk_g3d_free(mk_g3d *g)
{
    for (int i = 0; i < g->nmodel; i++) {
        free(g->models[i].nodes);
        free(g->models[i].mats);
        free(g->models[i].shps);
    }
    free(g->models);
    free(g->tex.tex);
    free(g->tex.pal);
    for (int i = 0; i < g->nanim; i++)
        mk_dict_free(&g->anims[i].dict);
    free(g->anims);
    free(g->bytes);
    memset(g, 0, sizeof *g);
}

/* ------------------------------------------------------------ track fetch */
/* The shared frame->index rule of every animation kind: with a step of 2 or
 * 4 the file keeps every step-th frame up to last_interp and every frame after
 * it; in-between frames average the neighbours (3:1 for the quarter points).
 * Returns the index pair and weight of the first, so a caller can blend any
 * value type the same way. */
typedef struct {
    u32 i0, i1;
    int w0;    /* out of 4 */
} kpick;
static kpick pick(u32 info, u32 frame, u32 lastMask, int lastShift)
{
    kpick k = {frame, frame, 4};
    u32 step = info & 0xC0000000u;
    if (!step)
        return k;
    u32 last = (info & lastMask) >> lastShift;
    if (step == 0x40000000u) {
        if (frame & 1) {
            if (frame > last) {
                k.i0 = k.i1 = (last >> 1) + 1;
            } else {
                k.i0 = frame >> 1;
                k.i1 = k.i0 + 1;
                k.w0 = 2;
            }
        } else
            k.i0 = k.i1 = frame >> 1;
    } else {
        if (frame & 3) {
            if (frame > last) {
                k.i0 = k.i1 = (last >> 2) + (frame & 3);
            } else if (frame & 1) {
                if (frame & 2) {
                    k.i1 = frame >> 2;
                    k.i0 = k.i1 + 1;
                } else {
                    k.i0 = frame >> 2;
                    k.i1 = k.i0 + 1;
                }
                k.w0 = 3;
            } else {
                k.i0 = frame >> 2;
                k.i1 = k.i0 + 1;
                k.w0 = 2;
            }
        } else
            k.i0 = k.i1 = frame >> 2;
    }
    return k;
}

/* bounded element read: a corrupt offset reads zero rather than past the end */
static s32 elem(const mk_anim *a, u32 off, u32 idx, int fx16)
{
    size_t at = off + (size_t)idx * (fx16 ? 2 : 4);
    if (at + (fx16 ? 2 : 4) > a->avail)
        return 0;
    return fx16 ? rds16(a->base + at) : rds32(a->base + at);
}

/* ------------------------------------------------------------ joint */
static const u8 pivotUtil[9][4] = {{4, 5, 7, 8}, {3, 5, 6, 8}, {3, 4, 6, 7},
                                   {1, 2, 7, 8}, {0, 2, 6, 8}, {0, 1, 6, 7},
                                   {1, 2, 4, 5}, {0, 2, 3, 5}, {0, 1, 3, 4}};

static void cross3(const float *a, const float *b, float *o)
{
    o[0] = a[1] * b[2] - a[2] * b[1];
    o[1] = a[2] * b[0] - a[0] * b[2];
    o[2] = a[0] * b[1] - a[1] * b[0];
}
static void norm3(float *v)
{
    float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (l > 0)
        v[0] /= l, v[1] /= l, v[2] /= l;
}

/* getRotDataByIdx_: returns 1 when row 2 must come from the cross product */
static int rot_by_idx(const mk_anim *a, u16 info, float *r)
{
    u32 o3 = rd32(a->base + 12), o5 = rd32(a->base + 16);
    if (info & 0x8000) {
        u32 at = o3 + (u32)(info & 0x7FFF) * 6;
        if (at + 6 > a->avail) {
            memset(r, 0, 36);
            r[0] = r[4] = r[8] = 1;
            return 0;
        }
        u16 pinfo = rd16(a->base + at);
        float A = FX(rds16(a->base + at + 2)), B = FX(rds16(a->base + at + 4));
        int piv = pinfo & 15;
        if (piv > 8)
            piv = 0;
        memset(r, 0, 36);
        r[piv] = (pinfo & 0x10) ? -1.0f : 1.0f;
        r[pivotUtil[piv][0]] = A;
        r[pivotUtil[piv][1]] = B;
        r[pivotUtil[piv][2]] = (pinfo & 0x20) ? -B : B;
        r[pivotUtil[piv][3]] = (pinfo & 0x40) ? -A : A;
        return 0;
    }
    u32 at = o5 + (u32)(info & 0x7FFF) * 10;
    if (at + 10 > a->avail) {
        memset(r, 0, 36);
        r[0] = r[4] = r[8] = 1;
        return 0;
    }
    s16 dd[5];
    for (int i = 0; i < 5; i++)
        dd[i] = rds16(a->base + at + 2 * i);
    s16 _12 = (s16)(dd[4] & 7);
    r[4] = FX(dd[4] >> 3);
    _12 = (s16)((_12 << 3) | (dd[0] & 7));
    r[0] = FX(dd[0] >> 3);
    _12 = (s16)((_12 << 3) | (dd[1] & 7));
    r[1] = FX(dd[1] >> 3);
    _12 = (s16)((_12 << 3) | (dd[2] & 7));
    r[2] = FX(dd[2] >> 3);
    _12 = (s16)((_12 << 3) | (dd[3] & 7));
    r[3] = FX(dd[3] >> 3);
    r[5] = FX((s16)(_12 << 3) >> 3);
    return 1;
}

static void rot_final(float *r, int doCross)
{
    if (doCross)
        cross3(r, r + 3, r + 6);
    else
        norm3(r + 6);
}

/* one rotation track at an integer frame */
static void rot_track_int(const mk_anim *a, const u8 *p, u32 frame, float *r)
{
    u32 info = rd32(p), off = rd32(p + 4);
    kpick k = pick(info, frame, 0x1FFF0000u, 16);
    float r1[9];
    u16 i0 = (u16)elem(a, off, k.i0, 1), i1 = (u16)elem(a, off, k.i1, 1);
    int c = rot_by_idx(a, i0, r);
    if (k.w0 == 4) {
        rot_final(r, c);
        return;
    }
    c |= rot_by_idx(a, i1, r1);
    float w0 = k.w0 / 4.0f, w1 = 1 - w0;
    for (int i = 0; i < 9; i++)
        r[i] = r[i] * w0 + r1[i] * w1;
    norm3(r);
    norm3(r + 3);
    rot_final(r, c);
}

static float val_track_int(const mk_anim *a, const u8 *p, u32 frame, int stride, int which)
{
    u32 info = rd32(p), off = rd32(p + 4);
    int fx16 = (info & 0x20000000u) != 0;
    kpick k = pick(info, frame, 0x1FFF0000u, 16);
    float v0 = FX(elem(a, off, k.i0 * (u32)stride + (u32)which, fx16));
    if (k.w0 == 4)
        return v0;
    float v1 = FX(elem(a, off, k.i1 * (u32)stride + (u32)which, fx16));
    return (v0 * (float)k.w0 + v1 * (float)(4 - k.w0)) / 4.0f;
}

int mk_anim_jnt_node(const mk_anim *a, int dataIdx)
{
    if (dataIdx >= a->numNode)
        return -1;
    u16 ofs = rd16(a->base + 20 + 2 * dataIdx);
    if ((size_t)ofs + 4 > a->avail)
        return -1;
    return (int)(rd32(a->base + ofs) >> 24);
}

/* one node's SRT at an integer frame; base = the model's rest SRT */
static void jnt_int(const mk_anim *a, const mk_node *base, int di, u32 frame, mk_jnt_result *r)
{
    u16 ofs = rd16(a->base + 20 + 2 * di);
    const u8 *p = a->base + ofs;
    u32 tag = rd32(p);
    p += 4;
    memcpy(r->t, base->t, sizeof r->t);
    memcpy(r->r, base->r, sizeof r->r);
    memcpy(r->s, base->s, sizeof r->s);
    memcpy(r->invs, base->invs, sizeof r->invs);
    r->flag = 0;
    if (tag & 1) {
        r->flag = MK_JNT_TRANS_ZERO | MK_JNT_ROT_ZERO | MK_JNT_SCALE_ONE;
        return;
    }
    if (!(tag & (2 | 4))) {
        for (int k = 0; k < 3; k++) {
            if (!(tag & (8u << k))) {
                r->t[k] = val_track_int(a, p, frame, 1, 0);
                p += 8;
            } else {
                r->t[k] = FX(rds32(p));
                p += 4;
            }
        }
    } else if (tag & 2) {
        r->flag |= MK_JNT_TRANS_ZERO;
    } else if (base->flag & 1)
        r->flag |= MK_JNT_TRANS_ZERO;
    if (!(tag & (0x40 | 0x80))) {
        if (!(tag & 0x100)) {
            rot_track_int(a, p, frame, r->r);
            p += 8;
        } else {
            int c = rot_by_idx(a, (u16)rd32(p), r->r);
            if (c)
                cross3(r->r, r->r + 3, r->r + 6);
            p += 4;
        }
    } else if (tag & 0x40) {
        r->flag |= MK_JNT_ROT_ZERO;
    } else if (base->flag & 2)
        r->flag |= MK_JNT_ROT_ZERO;
    if (!(tag & (0x200 | 0x400))) {
        for (int k = 0; k < 3; k++) {
            if (!(tag & (0x800u << k))) {
                r->s[k] = val_track_int(a, p, frame, 2, 0);
                r->invs[k] = val_track_int(a, p, frame, 2, 1);
            } else {
                r->s[k] = FX(rds32(p));
                r->invs[k] = FX(rds32(p + 4));
            }
            p += 8;
        }
    } else if (tag & 0x200) {
        r->flag |= MK_JNT_SCALE_ONE;
    } else if (base->flag & 4)
        r->flag |= MK_JNT_SCALE_ONE;
}

int mk_anim_jnt(const mk_anim *a, const mk_model *m, int node, float frame, mk_jnt_result *r)
{
    if (a->kind != MK_ANM_JNT || a->numFrame <= 0)
        return 0;
    int di = -1;
    for (int i = 0; i < a->numNode; i++)
        if (mk_anim_jnt_node(a, i) == node) {
            di = i;
            break;
        }
    if (di < 0 || node >= m->numNode)
        return 0;
    if (frame >= (float)a->numFrame)
        frame = (float)a->numFrame - 1.0f / 4096;
    if (frame < 0)
        frame = 0;
    u32 f0 = (u32)floorf(frame);
    float fr = frame - (float)f0;
    jnt_int(a, &m->nodes[node], di, f0, r);
    if (fr > 0 && (a->flag & 1)) {
        u32 f1 = f0 + 1;
        if (f1 >= (u32)a->numFrame) {
            if (!(a->flag & 2))
                return 1;
            f1 = 0;   /* END_TO_START_INTERPOLATION: blend back to frame 0 */
        }
        mk_jnt_result r1;
        jnt_int(a, &m->nodes[node], di, f1, &r1);
        for (int k = 0; k < 3; k++) {
            r->t[k] += (r1.t[k] - r->t[k]) * fr;
            r->s[k] += (r1.s[k] - r->s[k]) * fr;
            r->invs[k] += (r1.invs[k] - r->invs[k]) * fr;
        }
        for (int k = 0; k < 9; k++)
            r->r[k] += (r1.r[k] - r->r[k]) * fr;
        norm3(r->r);
        norm3(r->r + 3);
        cross3(r->r, r->r + 3, r->r + 6);
    }
    return 1;
}

/* ------------------------------------------------------------ material kinds */
static float srt_val(const mk_anim *a, u32 info, u32 data, u32 frame)
{
    if (info & 0x20000000u)
        return FX((s32)data);
    int fx16 = (info & 0x10000000u) != 0;
    kpick k = pick(info, frame, 0x0000FFFFu, 0);
    float v0 = FX(elem(a, data, k.i0, fx16));
    if (k.w0 == 4)
        return v0;
    float v1 = FX(elem(a, data, k.i1, fx16));
    return (v0 * (float)k.w0 + v1 * (float)(4 - k.w0)) / 4.0f;
}
static void srt_sincos(const mk_anim *a, u32 info, u32 data, u32 frame, float *s, float *c)
{
    if (info & 0x20000000u) {
        *s = FX((s16)(data & 0xFFFF));
        *c = FX((s16)(data >> 16));
        return;
    }
    kpick k = pick(info, frame, 0x0000FFFFu, 0);
    float s0 = FX(elem(a, data, 2 * k.i0, 1)), c0 = FX(elem(a, data, 2 * k.i0 + 1, 1));
    if (k.w0 == 4) {
        *s = s0;
        *c = c0;
        return;
    }
    float s1 = FX(elem(a, data, 2 * k.i1, 1)), c1 = FX(elem(a, data, 2 * k.i1 + 1, 1));
    *s = (s0 * (float)k.w0 + s1 * (float)(4 - k.w0)) / 4.0f;
    *c = (c0 * (float)k.w0 + c1 * (float)(4 - k.w0)) / 4.0f;
}

static u16 matc_val(const mk_anim *a, u32 info, u32 frame)
{
    if (info & 0x20000000u)
        return (u16)(info & 0xFFFF);
    u32 off = info & 0xFFFF;
    kpick k = pick(info, frame, 0x1FFF0000u, 16);
    u16 v0 = (u16)elem(a, off, k.i0, 1);
    if (k.w0 == 4)
        return v0;
    u16 v1 = (u16)elem(a, off, k.i1, 1);
    u16 o = 0;
    for (int sh = 0; sh < 15; sh += 5) {
        int c0 = (v0 >> sh) & 31, c1 = (v1 >> sh) & 31;
        o |= (u16)(((c0 * k.w0 + c1 * (4 - k.w0)) / 4) << sh);
    }
    return o;
}
static u8 matc_alpha(const mk_anim *a, u32 info, u32 frame)
{
    if (info & 0x20000000u)
        return (u8)(info & 0xFFFF);
    u32 off = info & 0xFFFF;
    kpick k = pick(info, frame, 0x1FFF0000u, 16);
    u8 v0 = off + k.i0 < a->avail ? a->base[off + k.i0] : 0;
    if (k.w0 == 4)
        return v0;
    u8 v1 = off + k.i1 < a->avail ? a->base[off + k.i1] : 0;
    return (u8)((v0 * k.w0 + v1 * (4 - k.w0)) / 4);
}

int mk_anim_mat(const mk_anim *a, const char *matName, int frame, mk_mat_result *r)
{
    int i = mk_dict_find(&a->dict, matName);
    if (i < 0 || a->numFrame <= 0)
        return 0;
    if (frame >= a->numFrame)
        frame = a->numFrame - 1;
    if (frame < 0)
        frame = 0;
    const u8 *d = a->dict.data[i];
    u32 f = (u32)frame;
    switch (a->kind) {
    case MK_ANM_SRT:
        r->has_srt = 1;
        r->scaleS = srt_val(a, rd32(d), rd32(d + 4), f);
        r->scaleT = srt_val(a, rd32(d + 8), rd32(d + 12), f);
        srt_sincos(a, rd32(d + 16), rd32(d + 20), f, &r->sinR, &r->cosR);
        r->transS = srt_val(a, rd32(d + 24), rd32(d + 28), f);
        r->transT = srt_val(a, rd32(d + 32), rd32(d + 36), f);
        return 1;
    case MK_ANM_PAT: {
        int numFV = rd16(d);
        s16 ratio = rds16(d + 4);
        u16 off = rd16(d + 6);
        if (numFV <= 0)
            return 0;
        u32 fv = (u32)((s32)ratio * frame >> 12);
        if (fv >= (u32)numFV)
            fv = (u32)numFV - 1;
#define FVF(i) (off + 4 * (size_t)(i) + 4 <= a->avail ? rd16(a->base + off + 4 * (i)) : 0)
        while (fv > 0 && FVF(fv) >= (u32)frame)
            fv--;
        while (fv + 1 < (u32)numFV && FVF(fv + 1) <= (u32)frame)
            fv++;
#undef FVF
        if (off + 4 * (size_t)fv + 4 > a->avail)
            return 0;
        int idTex = a->base[off + 4 * fv + 2], idPal = a->base[off + 4 * fv + 3];
        int numTex = a->base[6], numPal = a->base[7];
        u16 ofsTexName = rd16(a->base + 8), ofsPalName = rd16(a->base + 10);
        r->has_pat = 1;
        if (idTex < numTex && ofsTexName + 16 * (size_t)(idTex + 1) <= a->avail)
            mk_name_read(&r->texName, a->base + ofsTexName + 16 * idTex);
        r->pat_has_pal = 0;
        if (idPal != 255 && idPal < numPal && ofsPalName + 16 * (size_t)(idPal + 1) <= a->avail) {
            mk_name_read(&r->palName, a->base + ofsPalName + 16 * idPal);
            r->pat_has_pal = 1;
        }
        return 1;
    }
    case MK_ANM_MAT:
        r->has_col = 1;
        r->diff = matc_val(a, rd32(d), f);
        r->amb = matc_val(a, rd32(d + 4), f);
        r->spec = matc_val(a, rd32(d + 8), f);
        r->emi = matc_val(a, rd32(d + 12), f);
        r->alpha = matc_alpha(a, rd32(d + 16), f);
        return 1;
    }
    return 0;
}

int mk_anim_vis(const mk_anim *a, int node, int frame, int *visible)
{
    if (a->kind != MK_ANM_VIS || node >= a->numNode || a->numFrame <= 0)
        return 0;
    if (frame >= a->numFrame)
        frame = a->numFrame - 1;
    if (frame < 0)
        frame = 0;
    u32 pos = (u32)frame * (u32)a->numNode + (u32)node;
    size_t at = 12 + (pos >> 5) * 4;
    if (at + 4 > a->avail)
        return 0;
    *visible = (rd32(a->base + at) >> (pos & 31)) & 1;
    return 1;
}

/* Map containers (Gen 4 land data, HGSS and Black map blocks) carry an NSBMD
 * after their own header of permission and object tables. Rather than know
 * every game's header, find a G3D file whose own header is self-consistent:
 * byte-order mark FEFF and a size that fits. Models are preferred. */
int mk_g3d_embedded(const u8 *d, size_t n, size_t *off, size_t *len)
{
    static const char *const m[] = {"BMD0", "BTX0", "BCA0", "BTA0", "BTP0", "BMA0", "BVA0"};
    int found = 0;
    for (int pass = 0; pass < 2 && !found; pass++)
        for (size_t o = 4; o + 16 <= n; o += 4) {
            int hit = 0;
            for (int k = 0; k < (pass ? 7 : 1); k++)
                if (!memcmp(d + o, m[k], 4))
                    hit = 1;
            if (!hit || rd16(d + o + 4) != 0xFEFF)
                continue;
            u32 sz = rd32(d + o + 8);
            if (sz < 16 || sz > n - o || rd16(d + o + 12) != 16)
                continue;
            *off = o;
            *len = sz;
            found = 1;
            break;
        }
    return found;
}
