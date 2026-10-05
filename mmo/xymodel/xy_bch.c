/* xy_bch.c -- the BCH (H3D) files of a Pokemon X/Y model, as pkmodel reads them.
 *
 * A BCH is five sections: contents (structures), strings, GPU commands, raw
 * data (textures, vertices, indices) and a relocation table. Each relocation
 * word names a pointer slot (offset >> 2 in its source section) and the
 * section the pointer is relative to; applying them first leaves every
 * pointer in the copy as a file offset, so the structures below are read
 * straight from fixed field offsets (the SPICA layouts h3d.py lists, for
 * the backward-compatibility versions 5..0x20 X and Y use).
 *
 * Raw buffers have no length of their own. bch.py's link_rawbufs gives each
 * one the bytes from its address to the next address any command buffer
 * points at (or the end of the raw section), and model.py reads vertices and
 * indices through that window, zero-padding a vertex read that runs past it.
 * The same window is kept here so a short buffer reads the same.
 *
 * Only what the scene needs is parsed: the first model, the textures, and
 * the visibility and material animations. Shaders, LUTs and skeletal
 * animations are skipped.
 */

#include "xy_internal.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Relocation targets (SPICA H3DSection) */
enum {
    S_CONTENTS, S_STRINGS, S_COMMANDS, S_COMMANDS_SRC, S_RAW, S_RAW_TEX, S_RAW_VTX,
    S_RAW_IDX16, S_RAW_IDX8, S_RAWEXT, S_RAWEXT_TEX, S_RAWEXT_VTX, S_RAWEXT_IDX16,
    S_RAWEXT_IDX8, S_BASE
};

/* Registers model.py reads */
#define R_FACECULLING_CONFIG 0x040
#define R_TEXUNIT0_DIM 0x082
#define R_COLOR_OPERATION 0x100
#define R_BLEND_FUNC 0x101
#define R_FRAGOP_ALPHA_TEST 0x104
#define R_DEPTH_COLOR_MASK 0x107
#define R_ATTRIBBUFFERS_FORMAT_LOW 0x201
#define R_ATTRIBBUFFERS_FORMAT_HIGH 0x202
#define R_ATTRIBBUFFER0_CONFIG1 0x204
#define R_ATTRIBBUFFER0_CONFIG2 0x205
#define R_INDEXBUFFER_CONFIG 0x227
#define R_NUMVERTICES 0x228
#define R_FIXEDATTRIB_INDEX 0x232
#define R_FIXEDATTRIB_DATA0 0x233
#define R_VSH_NUM_ATTR 0x242
#define R_PRIMITIVE_CONFIG 0x25E
#define R_VSH_PERM_LOW 0x2BB
#define R_VSH_PERM_HIGH 0x2BC
#define R_VSH_FLOATUNIFORM_INDEX 0x2C0

/* animation primitive types (h3d.py P_*) */
enum { P_FLOAT, P_INT, P_VEC2, P_VEC3, P_TRANSFORM, P_RGBA, P_TEXTURE, P_QUAT, P_BOOL, P_MTX };

/* ------------------------------------------------------------------ PICA */

int xy_pica_parse(const uint32_t *w, int n, xy_pica_cmd **out)
{
    int cap = 64, cnt = 0, i = 0;
    xy_pica_cmd *c = malloc(cap * sizeof *c);
    if (!c)
        return -1;
    while (i + 1 < n) {
        uint32_t param = w[i], hdr = w[i + 1];
        int pidx = i;
        i += 2;
        int reg = hdr & 0xFFFF;
        int extra = (hdr >> 20) & 0x7FF;
        int need = (hdr >> 31) ? extra + 1 : 1;
        if (cnt + need > cap) {
            while (cnt + need > cap)
                cap *= 2;
            xy_pica_cmd *nc = realloc(c, cap * sizeof *c);
            if (!nc) {
                free(c);
                return -1;
            }
            c = nc;
        }
        if (hdr >> 31) {
            /* consecutive registers: one parameter each; the loop reads one
             * word past the buffer's end the way pica.parse would fail, so
             * stop there instead */
            for (int k = 0; k <= extra; k++) {
                xy_pica_cmd *o = &c[cnt++];
                o->reg = reg + k;
                o->index = pidx;
                o->np = 1;
                o->p0 = param;
                o->more = NULL;
                if (k < extra) {
                    if (i >= n)
                        break;
                    param = w[i];
                    pidx = i;
                    i++;
                }
            }
        } else {
            xy_pica_cmd *o = &c[cnt++];
            int avail = n - i;
            if (extra > avail)
                extra = avail;
            o->reg = reg;
            o->index = pidx;
            o->np = 1 + extra;
            o->p0 = param;
            o->more = w + i;
            i += extra;
        }
        if (i & 1)
            i++;
    }
    *out = c;
    return cnt;
}

static uint32_t cmd_param(const xy_pica_cmd *c, int k)
{
    return k == 0 ? c->p0 : c->more[k - 1];
}

static float u2f(uint32_t u)
{
    float f;
    memcpy(&f, &u, 4);
    return f;
}

float xy_float24(uint32_t v)
{
    v &= 0xFFFFFF;
    if ((v & 0x7FFFFF) == 0)
        return 0.0f;
    uint32_t mant = v & 0xFFFF, exp = (v >> 16) & 0x7F, sign = v >> 23;
    return u2f((sign << 31) | ((exp + 64) << 23) | (mant << 7));
}

/* pica.vec_f24: three words packing a float24 vec4 */
static void vec_f24(uint32_t w0, uint32_t w1, uint32_t w2, float out[4])
{
    out[0] = xy_float24(w2 & 0xFFFFFF);
    out[1] = xy_float24((w2 >> 24) | ((w1 & 0xFFFF) << 8));
    out[2] = xy_float24((w1 >> 16) | ((w0 & 0xFF) << 16));
    out[3] = xy_float24(w0 >> 8);
}

void xy_pica_uniforms_run(xy_pica_uniforms *u, const xy_pica_cmd *c, int n, int index_reg)
{
    int idx = 0, f32 = 0, nb = 0;
    uint32_t buf[4];
    for (int i = 0; i < n; i++) {
        if (c[i].reg == index_reg) {
            idx = c[i].p0 & 0xFF;
            f32 = (int)(c[i].p0 >> 31);
            nb = 0;
        } else if (c[i].reg >= index_reg + 1 && c[i].reg <= index_reg + 8) {
            for (int k = 0; k < c[i].np; k++) {
                buf[nb++] = cmd_param(&c[i], k);
                if (f32 && nb == 4) {
                    /* the words come w, z, y, x */
                    if (idx < 256) {
                        u->v[idx][0] = u2f(buf[3]);
                        u->v[idx][1] = u2f(buf[2]);
                        u->v[idx][2] = u2f(buf[1]);
                        u->v[idx][3] = u2f(buf[0]);
                        u->set[idx] = 1;
                    }
                    idx++;
                    nb = 0;
                } else if (!f32 && nb == 3) {
                    if (idx < 256) {
                        vec_f24(buf[0], buf[1], buf[2], u->v[idx]);
                        u->set[idx] = 1;
                    }
                    idx++;
                    nb = 0;
                }
            }
        }
    }
}

/* ---------------------------------------------------------------- reading */

typedef struct {
    xy_bch *b;
    uint8_t *cmd_target;        /* per word of the file: relocation target + 1 */
    uint32_t *starts;           /* raw buffer addresses, sorted, unique */
    int nstarts;
    int bad;
    char *err;
    size_t ec;
} rd;

static void fail(rd *r, const char *fmt, ...)
{
    if (!r->bad && r->err && r->ec) {
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(r->err, r->ec, fmt, ap);
        va_end(ap);
    }
    r->bad = 1;
}

static uint32_t le32(const uint8_t *p)
{
    return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint32_t u32at(rd *r, uint32_t p)
{
    if ((size_t)p + 4 > r->b->len) {
        fail(r, "BCH read past the end (%#x)", p);
        return 0;
    }
    return le32(r->b->data + p);
}

static int u16at(rd *r, uint32_t p)
{
    if ((size_t)p + 2 > r->b->len) {
        fail(r, "BCH read past the end (%#x)", p);
        return 0;
    }
    return r->b->data[p] | (r->b->data[p + 1] << 8);
}

static int u8at(rd *r, uint32_t p)
{
    if ((size_t)p >= r->b->len) {
        fail(r, "BCH read past the end (%#x)", p);
        return 0;
    }
    return r->b->data[p];
}

static float f32at(rd *r, uint32_t p)
{
    return u2f(u32at(r, p));
}

/* A NUL-terminated string at file offset a, into a name buffer ("" for a
 * null pointer). */
static void cstr(rd *r, uint32_t a, char out[XY_NAME])
{
    out[0] = 0;
    if (!a)
        return;
    size_t i = 0;
    while (a + i < r->b->len && r->b->data[a + i]) {
        if (i + 1 < XY_NAME)
            out[i] = (char)r->b->data[a + i];
        i++;
    }
    if (a + i >= r->b->len) {
        fail(r, "BCH string runs off the end");
        out[0] = 0;
        return;
    }
    out[i < XY_NAME ? i : XY_NAME - 1] = 0;
}

static void str_field(rd *r, uint32_t p, char out[XY_NAME])
{
    cstr(r, u32at(r, p), out);
}

/* bch.py legacy_diff: targets were renumbered between versions */
static int legacy_diff(int target, int bc)
{
    if (7 < bc && bc < 0x21 && target >= S_RAW_VTX)
        return -1;
    if (bc < 7 && target >= S_COMMANDS_SRC)
        return 1;
    return 0;
}

static int section_base(rd *r, int s, uint32_t hdr[5], uint32_t *base)
{
    switch (s) {
    case S_CONTENTS: *base = hdr[0]; return 0;
    case S_STRINGS: *base = hdr[1]; return 0;
    case S_COMMANDS: case S_COMMANDS_SRC: *base = hdr[2]; return 0;
    case S_RAW: case S_RAW_TEX: case S_RAW_VTX: case S_RAW_IDX8: *base = hdr[3]; return 0;
    case S_RAW_IDX16: *base = hdr[3] | 0x80000000u; return 0;
    case S_BASE: *base = 0; return 0;
    }
    fail(r, "BCH relocation target %d", s);
    return -1;
}

static int cmp_u32(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}

/* Applies the relocation table and notes, for every relocated word inside
 * the command section, the section it points into; then the raw buffer
 * boundaries link_rawbufs uses. */
static int relocate(rd *r)
{
    xy_bch *b = r->b;
    uint8_t *d = b->data;
    uint32_t hdr[5], reloc = le32(d + 24), reloc_len = le32(d + 44);
    for (int i = 0; i < 4; i++)
        hdr[i] = le32(d + 8 + 4 * i);
    uint32_t raw_len = le32(d + 40);
    if ((size_t)reloc + reloc_len > b->len) {
        fail(r, "BCH relocation table past the end");
        return -1;
    }
    uint8_t *orig = malloc(reloc_len ? reloc_len : 1);
    r->cmd_target = calloc(b->len / 4 + 1, 1);
    if (!orig || !r->cmd_target) {
        free(orig);
        fail(r, "out of memory");
        return -1;
    }
    memcpy(orig, d + reloc, reloc_len);
    int nrel = 0;
    for (uint32_t o = 0; o + 4 <= reloc_len; o += 4) {
        uint32_t v = le32(orig + o);
        uint32_t ptr = v & 0x1FFFFFF;
        int target = (v >> 25) & 0xF, source = v >> 29;
        target += legacy_diff(target, b->bc);
        if (target != S_STRINGS)
            ptr <<= 2;
        uint32_t sb, tb;
        if (section_base(r, source, hdr, &sb) || section_base(r, target, hdr, &tb))
            break;
        uint32_t addr = sb + ptr;
        if ((size_t)addr + 4 > b->len) {
            fail(r, "BCH relocation past the end");
            break;
        }
        uint32_t cur = le32(d + addr) + tb;
        d[addr] = cur & 0xFF;
        d[addr + 1] = (cur >> 8) & 0xFF;
        d[addr + 2] = (cur >> 16) & 0xFF;
        d[addr + 3] = cur >> 24;
        if (source == S_COMMANDS || source == S_COMMANDS_SRC) {
            r->cmd_target[addr / 4] = (uint8_t)(target + 1);
            nrel++;
        }
    }
    free(orig);
    if (r->bad)
        return -1;
    /* every raw buffer starts where some command points; each runs to the
     * next start or the raw section's end */
    r->starts = malloc((nrel + 1) * sizeof *r->starts);
    if (!r->starts) {
        fail(r, "out of memory");
        return -1;
    }
    int ns = 0;
    for (size_t w = 0; w < b->len / 4; w++)
        if (r->cmd_target[w])
            r->starts[ns++] = le32(d + w * 4) & 0x7FFFFFFF;
    r->starts[ns++] = hdr[3] + raw_len;
    qsort(r->starts, ns, sizeof *r->starts, cmp_u32);
    int u = 0;
    for (int i = 0; i < ns; i++)
        if (!u || r->starts[u - 1] != r->starts[i])
            r->starts[u++] = r->starts[i];
    r->nstarts = u;
    return 0;
}

/* The raw buffer a relocated command word points at. */
static const uint8_t *rawbuf(rd *r, uint32_t word, size_t *len)
{
    uint32_t a = word & 0x7FFFFFFF;
    int lo = 0, hi = r->nstarts;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (r->starts[mid] <= a)
            lo = mid + 1;
        else
            hi = mid;
    }
    uint32_t end = lo < r->nstarts ? r->starts[lo] : a;
    if (end > r->b->len)
        end = (uint32_t)r->b->len;
    if (a > end) {
        *len = 0;
        return r->b->data + (a < r->b->len ? a : r->b->len);
    }
    *len = end - a;
    return r->b->data + a;
}

/* A command list field (pointer, word count) at p. */
typedef struct {
    const uint32_t *w;
    uint32_t addr;
    int n;
} cmds;

static cmds cmds_at(rd *r, uint32_t p)
{
    cmds c = {NULL, 0, 0};
    uint32_t a = u32at(r, p), n = u32at(r, p + 4);
    if (!a || !n)
        return c;
    if ((a & 3) || (size_t)a + (size_t)n * 4 > r->b->len) {
        fail(r, "BCH command list past the end");
        return c;
    }
    c.w = (const uint32_t *)(void *)(r->b->data + a);
    c.addr = a;
    c.n = (int)n;
    return c;
}

/* The words of a command list, host order (the file is little-endian). */
static uint32_t *cmd_words(const cmds *c)
{
    uint32_t *w = malloc((c->n ? c->n : 1) * sizeof *w);
    if (!w)
        return NULL;
    const uint8_t *p = (const uint8_t *)c->w;
    for (int i = 0; i < c->n; i++)
        w[i] = le32(p + 4 * i);
    return w;
}

/* The relocation target (or -1) of word i of a command list. */
static int cmd_reloc(rd *r, const cmds *c, int i)
{
    return (int)r->cmd_target[(c->addr + 4 * i) / 4] - 1;
}

/* ------------------------------------------------------------- the model */

static int read_bool_list(rd *r, uint32_t p, uint8_t **out, int *n)
{
    uint32_t a = u32at(r, p), cnt = u32at(r, p + 4);
    *out = NULL;
    *n = 0;
    if (!a || !cnt)
        return 0;
    if ((size_t)a + (cnt + 31) / 32 * 4 > r->b->len + 3 || cnt > (1u << 24)) {
        fail(r, "BCH bool list past the end");
        return -1;
    }
    *out = malloc(cnt);
    if (!*out) {
        fail(r, "out of memory");
        return -1;
    }
    for (uint32_t i = 0; i < cnt; i++)
        (*out)[i] = (u32at(r, a + (i >> 5) * 4) >> (i & 31)) & 1;
    *n = (int)cnt;
    return 0;
}

/* read_tree: the node list runs until the highest child index seen; the
 * names are those of the nodes after the root. */
static int read_tree(rd *r, uint32_t a, xy_bch *b)
{
    int mx = 0, i = 0, cap = 16;
    uint32_t p = a;
    b->nodes = malloc(cap * XY_NAME);
    if (!b->nodes) {
        fail(r, "out of memory");
        return -1;
    }
    while (i <= mx && !r->bad) {
        int l = u16at(r, p + 4), rr = u16at(r, p + 6);
        uint32_t na = u32at(r, p + 8);
        if (l > mx)
            mx = l;
        if (rr > mx)
            mx = rr;
        if (i > 0) {
            if (i - 1 >= cap) {
                cap *= 2;
                char (*nn)[XY_NAME] = realloc(b->nodes, cap * XY_NAME);
                if (!nn) {
                    fail(r, "out of memory");
                    return -1;
                }
                b->nodes = nn;
            }
            cstr(r, na, b->nodes[i - 1]);
        }
        p += 12;
        i++;
    }
    b->nnodes = i - 1;
    b->has_nodes = 1;
    return r->bad ? -1 : 0;
}

/* decode_mesh: the vertex layout from a mesh's enable commands. */
static int read_mesh_layout(rd *r, const cmds *c, xy_h3d_mesh *m)
{
    uint32_t *w = cmd_words(c);
    xy_pica_cmd *pc = NULL;
    int n = w ? xy_pica_parse(w, c->n, &pc) : -1;
    if (n < 0) {
        free(w);
        fail(r, "out of memory");
        return -1;
    }
    uint64_t fmts = 0, battr = 0, perm = 0;
    int total = 0, fixed_index = 0;
    uint32_t fixedw[64][3];
    uint8_t fixedset[64];
    memset(fixedw, 0, sizeof fixedw);
    memset(fixedset, 0, sizeof fixedset);
    for (int i = 0; i < n; i++) {
        uint32_t p = pc[i].p0;
        switch (pc[i].reg) {
        case R_ATTRIBBUFFERS_FORMAT_LOW: fmts |= p; break;
        case R_ATTRIBBUFFERS_FORMAT_HIGH: fmts |= (uint64_t)p << 32; break;
        case R_ATTRIBBUFFER0_CONFIG1: battr |= p; break;
        case R_ATTRIBBUFFER0_CONFIG2:
            battr |= (uint64_t)(p & 0xFFFF) << 32;
            m->stride = (p >> 16) & 0xFF;
            break;
        case R_FIXEDATTRIB_INDEX: fixed_index = (int)p; break;
        case R_FIXEDATTRIB_DATA0: case R_FIXEDATTRIB_DATA0 + 1: case R_FIXEDATTRIB_DATA0 + 2:
            if (fixed_index >= 0 && fixed_index < 64) {
                fixedw[fixed_index][pc[i].reg - R_FIXEDATTRIB_DATA0] = p;
                fixedset[fixed_index] = 1;
            }
            break;
        case R_VSH_NUM_ATTR: total = (int)p + 1; break;
        case R_VSH_PERM_LOW: perm |= p; break;
        case R_VSH_PERM_HIGH: perm |= (uint64_t)p << 32; break;
        }
    }
    xy_pica_uniforms *u = calloc(1, sizeof *u);
    if (!u) {
        free(pc);
        free(w);
        fail(r, "out of memory");
        return -1;
    }
    xy_pica_uniforms_run(u, pc, n, R_VSH_FLOATUNIFORM_INDEX);
    float scales[8];
    for (int k = 0; k < 4; k++) {
        scales[k] = u->set[7] ? u->v[7][k] : 0.0f;
        scales[4 + k] = u->set[8] ? u->v[8][k] : 0.0f;
    }
    for (int k = 0; k < 4; k++)
        m->pos_offset[k] = u->set[6] ? u->v[6][k] : 0.0f;
    free(u);
    if (total > XY_H3D_ATTRS)
        total = XY_H3D_ATTRS;
    for (int i = 0; i < total; i++) {
        if ((fmts >> (48 + i)) & 1) {
            int k = m->nfixed++;
            m->fixed_name[k] = (int)((perm >> (i * 4)) & 0xF);
            if (fixedset[i])
                vec_f24(fixedw[i][0], fixedw[i][1], fixedw[i][2], m->fixed[k]);
            else
                vec_f24(0, 0, 0, m->fixed[k]);
        } else {
            int pidx = (int)((battr >> (i * 4)) & 0xF);
            int name = (int)((perm >> (pidx * 4)) & 0xF);
            int fmt = (int)((fmts >> (pidx * 4)) & 0xF);
            xy_h3d_attr *a = &m->attrs[m->nattrs++];
            a->name = name;
            a->format = fmt & 3;
            a->elements = (fmt >> 2) + 1;
            /* scale_of: uniforms 7 and 8 hold position..texcoord2 and the
             * bone weights; bone indices are never scaled */
            if (name <= 6)
                a->scale = scales[name];
            else if (name == 8)
                a->scale = scales[7];
            else
                a->scale = 1.0f;
        }
    }
    free(pc);
    free(w);
    /* the vertex buffer: the last relocation into the vertex section */
    for (int i = 0; i < c->n; i++)
        if (cmd_reloc(r, c, i) == S_RAW_VTX)
            m->vtx = rawbuf(r, le32((const uint8_t *)c->w + 4 * i), &m->vtx_len);
    return 0;
}

/* read_indices */
static int read_submesh(rd *r, uint32_t p, xy_h3d_submesh *s)
{
    s->skinning = u8at(r, p);
    s->nbones = u16at(r, p + 2);
    for (int k = 0; k < 20; k++)
        s->bones[k] = (uint16_t)u16at(r, p + 4 + 2 * k);
    if (s->nbones > 20)
        s->nbones = 20;
    cmds c = cmds_at(r, p + 44);
    if (r->bad)
        return -1;
    uint32_t *w = cmd_words(&c);
    xy_pica_cmd *pc = NULL;
    int n = w ? xy_pica_parse(w, c.n, &pc) : -1;
    if (n < 0) {
        free(w);
        fail(r, "out of memory");
        return -1;
    }
    int count = 0;
    for (int i = 0; i < n; i++) {
        if (pc[i].reg == R_NUMVERTICES)
            count = (int)pc[i].p0;
        else if (pc[i].reg == R_PRIMITIVE_CONFIG)
            s->mode = (int)(pc[i].p0 >> 8);
    }
    free(pc);
    free(w);
    const uint8_t *buf = NULL;
    size_t len = 0;
    int is16 = 0;
    for (int i = 0; i < c.n; i++) {
        int t = cmd_reloc(r, &c, i);
        if (t == S_RAW_IDX16 || t == S_RAW_IDX8) {
            buf = rawbuf(r, le32((const uint8_t *)c.w + 4 * i), &len);
            is16 = t == S_RAW_IDX16;
        }
    }
    if (!buf)
        return 0;
    /* a short window yields fewer indices, as numpy's frombuffer of the slice */
    size_t avail = is16 ? len / 2 : len;
    if (count < 0)
        count = 0;
    if ((size_t)count > avail)
        count = (int)avail;
    s->idx = malloc((count ? count : 1) * sizeof *s->idx);
    if (!s->idx) {
        fail(r, "out of memory");
        return -1;
    }
    for (int i = 0; i < count; i++)
        s->idx[i] = is16 ? (uint32_t)(buf[2 * i] | (buf[2 * i + 1] << 8)) : buf[i];
    s->nidx = count;
    return 0;
}

#define MESH_SIZE 56
#define SUBMESH_SIZE 52
#define BONE_SIZE 100

static int read_meshes(rd *r, uint32_t p, xy_bch *b)
{
    uint32_t a = u32at(r, p), n = u32at(r, p + 4);
    if (!a || !n)
        return 0;
    if ((size_t)a + (size_t)n * MESH_SIZE > b->len) {
        fail(r, "BCH mesh list past the end");
        return -1;
    }
    b->meshes = calloc(n, sizeof *b->meshes);
    if (!b->meshes) {
        fail(r, "out of memory");
        return -1;
    }
    b->nmeshes = (int)n;
    for (uint32_t i = 0; i < n && !r->bad; i++) {
        uint32_t q = a + i * MESH_SIZE;
        xy_h3d_mesh *m = &b->meshes[i];
        m->material = u16at(r, q);
        m->node = u16at(r, q + 4);
        m->key = u16at(r, q + 6);
        cmds en = cmds_at(r, q + 8);
        if (r->bad || read_mesh_layout(r, &en, m))
            return -1;
        uint32_t sa = u32at(r, q + 16), sn = u32at(r, q + 20);
        if (!sa || !sn)
            continue;
        if ((size_t)sa + (size_t)sn * SUBMESH_SIZE > b->len) {
            fail(r, "BCH sub-mesh list past the end");
            return -1;
        }
        m->subs = calloc(sn, sizeof *m->subs);
        if (!m->subs) {
            fail(r, "out of memory");
            return -1;
        }
        m->nsubs = (int)sn;
        for (uint32_t k = 0; k < sn; k++)
            if (read_submesh(r, sa + k * SUBMESH_SIZE, &m->subs[k]))
                return -1;
    }
    return r->bad ? -1 : 0;
}

static int read_bones(rd *r, uint32_t p, xy_bch *b)
{
    uint32_t a = u32at(r, p), n = u32at(r, p + 4);
    if (!a || !n)
        return 0;
    if ((size_t)a + (size_t)n * BONE_SIZE > b->len) {
        fail(r, "BCH skeleton past the end");
        return -1;
    }
    b->bones = calloc(n, sizeof *b->bones);
    if (!b->bones) {
        fail(r, "out of memory");
        return -1;
    }
    b->nbones = (int)n;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t q = a + i * BONE_SIZE;
        xy_bone *bo = &b->bones[i];
        bo->flags = u32at(r, q);
        bo->parent = (int16_t)u16at(r, q + 4);
        for (int k = 0; k < 3; k++) {
            bo->s[k] = f32at(r, q + 8 + 4 * k);
            bo->r[k] = f32at(r, q + 20 + 4 * k);
            bo->t[k] = f32at(r, q + 32 + 4 * k);
        }
        str_field(r, q + 92, bo->name);
    }
    return r->bad ? -1 : 0;
}

/* build_material's reading of the fragment commands */
static int read_fragment(rd *r, uint32_t mp, xy_h3d_material *m)
{
    cmds c = cmds_at(r, mp + 200);
    if (r->bad)
        return -1;
    m->cull = 2;
    m->depth_write = 1;
    m->texcoord_source[0] = 0;
    m->texcoord_source[1] = 1;
    m->texcoord_source[2] = 2;
    if (!c.n)
        return 0;
    uint32_t *w = cmd_words(&c);
    xy_pica_cmd *pc = NULL;
    int n = w ? xy_pica_parse(w, c.n, &pc) : -1;
    if (n < 0) {
        free(w);
        fail(r, "out of memory");
        return -1;
    }
    uint32_t bf = 0x01000100;
    for (int i = 0; i < n; i++) {
        uint32_t p = pc[i].p0;
        switch (pc[i].reg) {
        case R_FRAGOP_ALPHA_TEST:
            if (p & 1) {
                m->alpha_test = 1;
                m->alpha_func = (p >> 4) & 7;
                m->alpha_ref = (p >> 8) & 0xFF;
            }
            break;
        case R_COLOR_OPERATION: m->blend = (p >> 8) & 1; break;
        case R_BLEND_FUNC: bf = p; break;
        case R_FACECULLING_CONFIG: m->cull = p & 3; break;
        case R_DEPTH_COLOR_MASK: m->depth_write = (p >> 12) & 1; break;
        }
    }
    /* blending switched on with One/Zero factors draws opaque */
    if (m->blend && ((bf >> 16) & 0xF) == 1 && ((bf >> 20) & 0xF) == 0)
        m->blend = 0;
    xy_pica_uniforms *u = calloc(1, sizeof *u);
    if (!u) {
        free(pc);
        free(w);
        fail(r, "out of memory");
        return -1;
    }
    xy_pica_uniforms_run(u, pc, n, R_VSH_FLOATUNIFORM_INDEX);
    if (u->set[10])
        for (int k = 0; k < 3; k++)
            m->texcoord_source[k] = (int)nearbyint(u->v[10][k]);
    free(u);
    free(pc);
    free(w);
    return 0;
}

static int read_materials(rd *r, uint32_t p, xy_bch *b)
{
    uint32_t a = u32at(r, p), n = u32at(r, p + 4);
    if (!a || !n)
        return 0;
    /* the texture mappers are inline up to version 0x21 */
    uint32_t size = b->bc < 0x21 ? 88 : 40, names = b->bc < 0x21 ? 72 : 24;
    if ((size_t)a + (size_t)n * size > b->len) {
        fail(r, "BCH material list past the end");
        return -1;
    }
    b->mats = calloc(n, sizeof *b->mats);
    if (!b->mats) {
        fail(r, "out of memory");
        return -1;
    }
    b->nmats = (int)n;
    for (uint32_t i = 0; i < n && !r->bad; i++) {
        uint32_t q = a + i * size;
        xy_h3d_material *m = &b->mats[i];
        for (int k = 0; k < 3; k++)
            str_field(r, q + names + 4 * k, m->tex[k]);
        str_field(r, q + names + 12, m->name);
        for (int k = 0; k < 3; k++) {
            if (b->bc < 0x21) {
                uint32_t tm = q + 24 + 16 * k;
                m->wrap[k][0] = u8at(r, tm + 1);
                m->wrap[k][1] = u8at(r, tm + 2);
            }
        }
        uint32_t mp = u32at(r, q);
        if (!mp) {
            fail(r, "BCH material without parameters");
            return -1;
        }
        for (int k = 0; k < 3; k++) {
            uint32_t tc = mp + 12 + 24 * k;
            m->transform[k] = u8at(r, tc + 1);
            m->mapping[k] = u8at(r, tc + 2);
            m->coord[k].scale[0] = f32at(r, tc + 4);
            m->coord[k].scale[1] = f32at(r, tc + 8);
            m->coord[k].rotation = f32at(r, tc + 12);
            m->coord[k].translation[0] = f32at(r, tc + 16);
            m->coord[k].translation[1] = f32at(r, tc + 20);
        }
        m->bump_mode = u8at(r, mp + 166);
        m->bump_texture = u8at(r, mp + 167);
        if (read_fragment(r, mp, m))
            return -1;
    }
    return r->bad ? -1 : 0;
}

static int read_model(rd *r, uint32_t p, xy_bch *b)
{
    b->has_model = 1;
    /* Flags, BoneScaling, SilhouetteMaterialsCount, WorldTransform, then
     * the material dict at 52 */
    uint32_t q = p + 52;
    if (read_materials(r, q, b))
        return -1;
    q += 12;
    if (read_meshes(r, q, b))
        return -1;
    q += 8 + 4 * 8;             /* meshes, the four layer ranges */
    if (b->bc >= 7)
        q += 8;                 /* sub-mesh cullings */
    if (read_bones(r, q, b))
        return -1;
    q += 12;
    if (read_bool_list(r, q, &b->node_vis, &b->nvis))
        return -1;
    q += 8;
    str_field(r, q, b->model_name);
    q += 8;                     /* name, MeshNodesCount */
    uint32_t tree = u32at(r, q);
    if (tree && read_tree(r, tree, b))
        return -1;
    return r->bad ? -1 : 0;
}

/* ------------------------------------------------------------- textures */

static int read_texture(rd *r, uint32_t p, xy_h3d_texture *t)
{
    cmds c = cmds_at(r, p);
    t->format = u8at(r, p + 24);
    str_field(r, p + 28, t->name);
    if (r->bad || !c.n)
        return r->bad ? -1 : 0;
    uint32_t *w = cmd_words(&c);
    xy_pica_cmd *pc = NULL;
    int n = w ? xy_pica_parse(w, c.n, &pc) : -1;
    if (n < 0) {
        free(w);
        fail(r, "out of memory");
        return -1;
    }
    for (int i = 0; i < n; i++)
        if (pc[i].reg == R_TEXUNIT0_DIM) {
            t->h = pc[i].p0 & 0x7FF;
            t->w = (pc[i].p0 >> 16) & 0x7FF;
        }
    free(pc);
    free(w);
    /* the first relocated word, whatever its section */
    for (int i = 0; i < c.n; i++)
        if (cmd_reloc(r, &c, i) >= 0) {
            t->data = rawbuf(r, le32((const uint8_t *)c.w + 4 * i), &t->len);
            break;
        }
    return 0;
}

/* ----------------------------------------------------------- animations */

static const int QUANT_SIZE[8] = {16, 8, 6, 12, 6, 4, 8, 4};

static int32_t sext(uint32_t v, int shift_left)
{
    /* (v << shift_left) as a signed 32-bit value, shifted back by 20 */
    return (int32_t)(v << shift_left) >> 20;
}

/* KeyFrameGroup.read_custom and decode_keys */
static int read_curve(rd *r, uint32_t p, xy_h3d_curve *c)
{
    uint32_t da = u32at(r, p + 12);
    if (u32at(r, p + 16) != 1) {
        fail(r, "BCH curve with %u segments", u32at(r, p + 16));
        return -1;
    }
    c->interp = u8at(r, da + 8);
    int quant = u8at(r, da + 9);
    int count = u16at(r, da + 10);
    double vscale = f32at(r, da + 16), voff = f32at(r, da + 20), fscale = f32at(r, da + 24);
    uint32_t ka = u32at(r, da + 28);
    if (r->bad)
        return -1;
    if (quant > 7) {
        fail(r, "BCH keyframe quantization %d", quant);
        return -1;
    }
    if ((size_t)ka + (size_t)count * QUANT_SIZE[quant] > r->b->len) {
        fail(r, "BCH keyframes past the end");
        return -1;
    }
    c->keys = malloc((count ? count : 1) * sizeof *c->keys);
    if (!c->keys) {
        fail(r, "out of memory");
        return -1;
    }
    c->nkeys = count;
    const uint8_t *d = r->b->data;
    for (int k = 0; k < count; k++) {
        uint32_t q = ka + k * QUANT_SIZE[quant];
        const uint8_t *s = d + q;
        double f = 0, v = 0, in = 0, out = 0;
        switch (quant) {
        case 0:
            f = u2f(le32(s)); v = u2f(le32(s + 4));
            in = u2f(le32(s + 8)); out = u2f(le32(s + 12));
            break;
        case 1: {
            uint32_t fv = le32(s);
            f = fv & 0xFFF;
            v = (fv >> 12) & 0xFFFFF;
            in = (int16_t)(s[4] | (s[5] << 8)) / 256.0;
            out = (int16_t)(s[6] | (s[7] << 8)) / 256.0;
            break;
        }
        case 2: {
            f = s[0];
            v = s[1] | (s[2] << 8);
            uint32_t sl = s[3] | (s[4] << 8) | ((uint32_t)s[5] << 16);
            in = sext(sl, 20) / 32.0;
            out = sext(sl, 8) / 32.0;
            break;
        }
        case 3:
            f = u2f(le32(s)); v = u2f(le32(s + 4));
            in = out = u2f(le32(s + 8));
            break;
        case 4:
            f = (s[0] | (s[1] << 8)) / 32.0;
            v = s[2] | (s[3] << 8);
            in = out = (int16_t)(s[4] | (s[5] << 8)) / 256.0;
            break;
        case 5: {
            f = s[0];
            uint32_t vs = s[1] | (s[2] << 8) | ((uint32_t)s[3] << 16);
            v = vs & 0xFFF;
            in = out = sext(vs, 8) / 32.0;
            break;
        }
        case 6:
            f = u2f(le32(s)); v = u2f(le32(s + 4));
            break;
        case 7: {
            uint32_t fv = le32(s);
            f = fv & 0xFFF;
            v = (fv >> 12) & 0xFFFFF;
            break;
        }
        }
        c->keys[k][0] = f * fscale;
        c->keys[k][1] = v * vscale + voff;
        c->keys[k][2] = in;
        c->keys[k][3] = out;
    }
    return 0;
}

double xy_h3d_curve_value(const xy_h3d_curve *c, double frame)
{
    double (*k)[4] = c->keys;
    int n = c->nkeys;
    if (!n)
        return 0.0;
    if (n == 1 || frame <= k[0][0])
        return k[0][1];
    if (frame >= k[n - 1][0])
        return k[n - 1][1];
    int lo = 0, hi = n - 1;
    while (hi - lo > 1) {
        int mid = (lo + hi) / 2;
        if (k[mid][0] <= frame)
            lo = mid;
        else
            hi = mid;
    }
    const double *a = k[lo], *b = k[hi];
    if (c->interp == 0 || b[0] == a[0])
        return a[1];
    double t = (frame - a[0]) / (b[0] - a[0]);
    if (c->interp == 1)
        return a[1] + (b[1] - a[1]) * t;
    double d = b[0] - a[0];
    double t2 = t * t, t3 = t * t * t;
    double h1 = 2 * t3 - 3 * t2 + 1;
    double h2 = -2 * t3 + 3 * t2;
    double h3 = t3 - 2 * t2 + t;
    double h4 = t3 - t2;
    return h1 * a[1] + h2 * b[1] + (h3 * a[3] + h4 * b[2]) * d;
}

static int read_element(rd *r, uint32_t p, xy_h3d_elem *e)
{
    str_field(r, p, e->name);
    e->target = u16at(r, p + 4);
    e->prim = u16at(r, p + 6);
    uint32_t q = p + 8;
    int n = 0;
    switch (e->prim) {
    case P_FLOAT: case P_TEXTURE: n = 1; break;
    case P_VEC2: n = 2; break;
    case P_VEC3: n = 3; break;
    case P_RGBA: n = 4; break;
    }
    if (n) {
        /* flags: bit i constant, bit 8+i absent; then one slot per axis */
        uint32_t flags = u32at(r, q);
        e->n = n;
        for (int i = 0; i < n && !r->bad; i++) {
            uint32_t slot = q + 4 + 4 * i;
            if (flags & (1u << (8 + i)))
                e->slot[i] = 0;
            else if (flags & (1u << i)) {
                e->slot[i] = 1;
                e->cval[i] = f32at(r, slot);
            } else {
                e->slot[i] = 2;
                if (read_curve(r, u32at(r, slot), &e->curve[i]))
                    return -1;
            }
        }
    } else if (e->prim == P_BOOL) {
        e->is_bool = 1;
        e->bool_start = f32at(r, q);
        if (read_bool_list(r, q + 12, &e->bools, &e->nbool))
            return -1;
    }
    return r->bad ? -1 : 0;
}

static int read_anim(rd *r, uint32_t p, xy_h3d_anim *an)
{
    str_field(r, p, an->name);
    an->type = u8at(r, p + 4);
    an->flags = u8at(r, p + 5);
    an->frames = f32at(r, p + 8);
    uint32_t a = u32at(r, p + 12), n = u32at(r, p + 16);
    if (r->bad)
        return -1;
    if (!a || !n)
        return 0;
    if ((size_t)a + (size_t)n * 4 > r->b->len) {
        fail(r, "BCH animation elements past the end");
        return -1;
    }
    an->elems = calloc(n, sizeof *an->elems);
    if (!an->elems) {
        fail(r, "out of memory");
        return -1;
    }
    an->nelems = (int)n;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t ep = u32at(r, a + 4 * i);
        if (ep && read_element(r, ep, &an->elems[i]))
            return -1;
    }
    return 0;
}

static void free_anims(xy_h3d_anim *a, int n)
{
    for (int i = 0; i < n; i++) {
        for (int k = 0; k < a[i].nelems; k++) {
            xy_h3d_elem *e = &a[i].elems[k];
            for (int s = 0; s < 4; s++)
                free(e->curve[s].keys);
            free(e->bools);
        }
        free(a[i].elems);
    }
    free(a);
}

/* ------------------------------------------------------------------ load */

void xy_bch_free(xy_bch *b)
{
    if (!b)
        return;
    for (int i = 0; i < b->nmeshes; i++) {
        for (int k = 0; k < b->meshes[i].nsubs; k++)
            free(b->meshes[i].subs[k].idx);
        free(b->meshes[i].subs);
    }
    free(b->meshes);
    free(b->bones);
    free(b->mats);
    free(b->nodes);
    free(b->node_vis);
    free(b->texs);
    free_anims(b->vis_anims, b->nvis_anims);
    free_anims(b->mat_anims, b->nmat_anims);
    free(b->data);
    free(b);
}

/* The pointer list of root dict `k` (H3D: Models, Materials, Shaders,
 * Textures, LUTs, Lights, Cameras, Fogs, SkeletalAnimations,
 * MaterialAnimations, VisibilityAnimations, ...). */
static uint32_t root_dict(rd *r, int k, uint32_t *n)
{
    uint32_t contents = le32(r->b->data + 8);
    uint32_t a = u32at(r, contents + 12 * k);
    *n = u32at(r, contents + 12 * k + 4);
    if (!a)
        *n = 0;
    if (*n && (size_t)a + (size_t)*n * 4 > r->b->len) {
        fail(r, "BCH root dictionary past the end");
        *n = 0;
    }
    return a;
}

static int read_anim_dict(rd *r, int k, xy_h3d_anim **out, int *nout)
{
    uint32_t n, a = root_dict(r, k, &n);
    if (!n)
        return r->bad ? -1 : 0;
    *out = calloc(n, sizeof **out);
    if (!*out) {
        fail(r, "out of memory");
        return -1;
    }
    *nout = (int)n;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t p = u32at(r, a + 4 * i);
        if (p && read_anim(r, p, &(*out)[i]))
            return -1;
    }
    return 0;
}

xy_bch *xy_bch_load(const uint8_t *p, size_t n, char *err, size_t ec)
{
    if (n < 0x38 || memcmp(p, "BCH\0", 4)) {
        if (err && ec)
            snprintf(err, ec, "not a BCH file");
        return NULL;
    }
    if (p[4] > 0x20 || p[4] < 5) {
        if (err && ec)
            snprintf(err, ec, "BCH backward compatibility %#x (only X/Y-era files)", p[4]);
        return NULL;
    }
    xy_bch *b = calloc(1, sizeof *b);
    rd r = {b, NULL, NULL, 0, 0, err, ec};
    if (!b || !(b->data = malloc(n))) {
        free(b);
        if (err && ec)
            snprintf(err, ec, "out of memory");
        return NULL;
    }
    memcpy(b->data, p, n);
    b->len = n;
    b->bc = p[4];
    if (relocate(&r))
        goto bad;
    uint32_t nm, am = root_dict(&r, 0, &nm);
    if (nm) {
        uint32_t mp = u32at(&r, am);
        if (mp && read_model(&r, mp, b))
            goto bad;
    }
    uint32_t nt, at = root_dict(&r, 3, &nt);
    if (nt) {
        b->texs = calloc(nt, sizeof *b->texs);
        if (!b->texs) {
            fail(&r, "out of memory");
            goto bad;
        }
        b->ntexs = (int)nt;
        for (uint32_t i = 0; i < nt; i++) {
            uint32_t tp = u32at(&r, at + 4 * i);
            if (tp && read_texture(&r, tp, &b->texs[i]))
                goto bad;
        }
    }
    if (read_anim_dict(&r, 9, &b->mat_anims, &b->nmat_anims) ||
        read_anim_dict(&r, 10, &b->vis_anims, &b->nvis_anims))
        goto bad;
    if (r.bad)
        goto bad;
    free(r.cmd_target);
    free(r.starts);
    return b;
bad:
    free(r.cmd_target);
    free(r.starts);
    xy_bch_free(b);
    return NULL;
}

/* -------------------------------------------------------------- vertices */

int xy_h3d_vertex_arrays(const xy_h3d_mesh *m, int count, float *out[XY_H3D_ATTRS],
                         int elems[XY_H3D_ATTRS])
{
    static const int FMT_SIZE[4] = {1, 1, 2, 4};
    for (int i = 0; i < XY_H3D_ATTRS; i++) {
        out[i] = NULL;
        elems[i] = 0;
    }
    size_t stride = (size_t)m->stride;
    int off = 0;
    for (int ai = 0; ai < m->nattrs; ai++) {
        const xy_h3d_attr *a = &m->attrs[ai];
        int size = FMT_SIZE[a->format], ne = a->elements;
        off = (off + size - 1) / size * size;
        float *v = malloc((size_t)(count ? count : 1) * ne * sizeof *v);
        if (!v) {
            for (int i = 0; i < XY_H3D_ATTRS; i++) {
                free(out[i]);
                out[i] = NULL;
            }
            return -1;
        }
        for (int i = 0; i < count; i++)
            for (int e = 0; e < ne; e++) {
                /* bytes past the buffer's window read as zero */
                size_t o = (size_t)i * stride + off + (size_t)e * size;
                uint8_t s[4] = {0, 0, 0, 0};
                for (int k = 0; k < size; k++)
                    if (o + k < m->vtx_len)
                        s[k] = m->vtx[o + k];
                float raw;
                switch (a->format) {
                case 0: raw = (float)(int8_t)s[0]; break;
                case 1: raw = (float)s[0]; break;
                case 2: raw = (float)(int16_t)(s[0] | (s[1] << 8)); break;
                default: raw = u2f(le32(s)); break;
                }
                float x = raw * a->scale;
                if (a->name == 0)
                    x = x + m->pos_offset[e < 4 ? e : 3];
                v[(size_t)i * ne + e] = x;
            }
        if (a->name >= 0 && a->name < XY_H3D_ATTRS) {
            free(out[a->name]);
            out[a->name] = v;
            elems[a->name] = ne;
        } else
            free(v);
        off += size * ne;
    }
    return 0;
}

int xy_h3d_strip_to_list(const uint32_t *idx, int n, uint32_t *out)
{
    int k = 0;
    for (int i = 0; i + 2 < n; i++) {
        uint32_t a = idx[i], b = idx[i + 1], c = idx[i + 2];
        if (a == b || b == c || a == c)
            continue;
        if (i % 2 == 0) {
            out[k++] = a;
            out[k++] = b;
        } else {
            out[k++] = b;
            out[k++] = a;
        }
        out[k++] = c;
    }
    return k;
}

/* -------------------------------------------------------------- textures */

/* Pixel order inside an 8x8 tile (Morton order): stored pixel k sits at
 * x = SWIZZLE[k] & 7, y = SWIZZLE[k] >> 3. */
static const uint8_t SWIZZLE[64] = {
    0, 1, 8, 9, 2, 3, 10, 11, 16, 17, 24, 25, 18, 19, 26, 27,
    4, 5, 12, 13, 6, 7, 14, 15, 20, 21, 28, 29, 22, 23, 30, 31,
    32, 33, 40, 41, 34, 35, 42, 43, 48, 49, 56, 57, 50, 51, 58, 59,
    36, 37, 44, 45, 38, 39, 46, 47, 52, 53, 60, 61, 54, 55, 62, 63};

static const int BPP[14] = {32, 24, 16, 16, 16, 16, 16, 8, 8, 8, 4, 4, 4, 8};

static const int ETC_LUT[8][4] = {
    {2, 8, -2, -8}, {5, 17, -5, -17}, {9, 29, -9, -29}, {13, 42, -13, -42},
    {18, 60, -18, -60}, {24, 80, -24, -80}, {33, 106, -33, -106}, {47, 183, -47, -183}};

static uint8_t expand(uint32_t v, int bits)
{
    return (uint8_t)((v << (8 - bits)) | (v >> (2 * bits - 8)));
}

static uint32_t bswap32(uint32_t v)
{
    return (v >> 24) | ((v >> 8) & 0xFF00) | ((v << 8) & 0xFF0000) | (v << 24);
}

static int clampi(int v)
{
    return v < 0 ? 0 : v > 255 ? 255 : v;
}

/* textures._decode_etc1, working on the byte-swapped halves as SPICA does */
static void decode_etc1(const uint8_t *data, int w, int h, int alpha, uint8_t *img)
{
    int stride = alpha ? 16 : 8, blk = 0;
    for (int ty = 0; ty < h; ty += 8)
        for (int tx = 0; tx < w; tx += 8)
            for (int sb = 0; sb < 4; sb++, blk++) {
                const uint8_t *s = data + (size_t)blk * stride;
                uint64_t ablk = ~(uint64_t)0;
                if (alpha) {
                    ablk = (uint64_t)le32(s) | ((uint64_t)le32(s + 4) << 32);
                    s += 8;
                }
                uint32_t high = bswap32(le32(s + 4)), low = bswap32(le32(s));
                int flip = (high >> 24) & 1, diff = (high >> 25) & 1;
                int t1 = (high >> 29) & 7, t2 = (high >> 26) & 7;
                int base1[3], base2[3];
                for (int k = 0; k < 3; k++) {
                    int c = (high >> (8 * k)) & 0xFF;
                    if (diff) {
                        int a5 = (c >> 3) & 31, d = c & 7;
                        if (d >= 4)
                            d -= 8;
                        int b2 = (a5 + d) & 31;
                        base1[k] = (a5 << 3) | (a5 >> 2);
                        base2[k] = (b2 << 3) | (b2 >> 2);
                    } else {
                        base1[k] = ((c >> 4) & 15) * 17;
                        base2[k] = (c & 15) * 17;
                    }
                }
                int bx = tx + (sb & 1) * 4, by = ty + (sb >> 1) * 4;
                for (int y = 0; y < 4; y++)
                    for (int x = 0; x < 4; x++) {
                        int idx = x * 4 + y;
                        uint32_t lsb, msb;
                        if (idx < 8) {
                            lsb = (low >> (idx + 24)) & 1;
                            msb = ((low << 1) >> (idx + 8)) & 2;
                        } else {
                            lsb = (low >> (idx + 8)) & 1;
                            msb = ((low << 1) >> (idx - 8)) & 2;
                        }
                        int sel = (int)(lsb + msb);
                        int second = flip ? y >= 2 : x >= 2;
                        int mod = ETC_LUT[second ? t2 : t1][sel];
                        const int *base = second ? base2 : base1;
                        uint8_t *o = img + ((size_t)(by + y) * w + bx + x) * 4;
                        for (int k = 0; k < 3; k++)
                            o[k] = (uint8_t)clampi(base[k] + mod);
                        o[3] = (uint8_t)(((ablk >> (((x & 3) * 4 + (y & 3)) << 2)) & 15) * 17);
                    }
            }
}

uint8_t *xy_texture_decode(const uint8_t *data, size_t len, int w, int h, int fmt)
{
    if (fmt < 0 || fmt > 13 || w <= 0 || h <= 0 || (w & 7) || (h & 7))
        return NULL;
    size_t n = (size_t)w * h;
    size_t need = fmt >= 12 ? n / 16 * (fmt == 13 ? 16 : 8) : n * BPP[fmt] / 8;
    if (len < need)
        return NULL;
    uint8_t *img = malloc(n * 4);
    if (!img)
        return NULL;
    if (fmt >= 12) {
        decode_etc1(data, w, h, fmt == 13, img);
        return img;
    }
    size_t k = 0;
    for (int ty = 0; ty < h; ty += 8)
        for (int tx = 0; tx < w; tx += 8)
            for (int s = 0; s < 64; s++, k++) {
                int x = tx + (SWIZZLE[s] & 7), y = ty + (SWIZZLE[s] >> 3);
                uint8_t *o = img + ((size_t)y * w + x) * 4;
                const uint8_t *p;
                uint32_t v;
                switch (fmt) {
                case 0:                 /* RGBA8 stored A B G R */
                    p = data + k * 4;
                    o[0] = p[3]; o[1] = p[2]; o[2] = p[1]; o[3] = p[0];
                    break;
                case 1:                 /* RGB8 stored B G R */
                    p = data + k * 3;
                    o[0] = p[2]; o[1] = p[1]; o[2] = p[0]; o[3] = 255;
                    break;
                case 2:
                    v = data[k * 2] | (data[k * 2 + 1] << 8);
                    o[0] = expand((v >> 11) & 31, 5);
                    o[1] = expand((v >> 6) & 31, 5);
                    o[2] = expand((v >> 1) & 31, 5);
                    o[3] = (v & 1) * 255;
                    break;
                case 3:
                    v = data[k * 2] | (data[k * 2 + 1] << 8);
                    o[0] = expand((v >> 11) & 31, 5);
                    o[1] = expand((v >> 5) & 63, 6);
                    o[2] = expand(v & 31, 5);
                    o[3] = 255;
                    break;
                case 4:
                    v = data[k * 2] | (data[k * 2 + 1] << 8);
                    o[0] = ((v >> 12) & 15) * 17;
                    o[1] = ((v >> 8) & 15) * 17;
                    o[2] = ((v >> 4) & 15) * 17;
                    o[3] = (v & 15) * 17;
                    break;
                case 5:                 /* LA8: A, L */
                    p = data + k * 2;
                    o[0] = o[1] = o[2] = p[1];
                    o[3] = p[0];
                    break;
                case 6:                 /* HiLo8 */
                    p = data + k * 2;
                    o[0] = p[1];
                    o[1] = p[0];
                    o[2] = 0;
                    o[3] = 255;
                    break;
                case 7:
                    o[0] = o[1] = o[2] = data[k];
                    o[3] = 255;
                    break;
                case 8:
                    o[0] = o[1] = o[2] = 255;
                    o[3] = data[k];
                    break;
                case 9:                 /* LA4: L high nibble, A low */
                    o[0] = o[1] = o[2] = (data[k] >> 4) * 17;
                    o[3] = (data[k] & 15) * 17;
                    break;
                case 10: case 11:
                    v = (k & 1) ? data[k >> 1] >> 4 : data[k >> 1] & 15;
                    if (fmt == 10) {
                        o[0] = o[1] = o[2] = (uint8_t)(v * 17);
                        o[3] = 255;
                    } else {
                        o[0] = o[1] = o[2] = 255;
                        o[3] = (uint8_t)(v * 17);
                    }
                    break;
                }
            }
    return img;
}
