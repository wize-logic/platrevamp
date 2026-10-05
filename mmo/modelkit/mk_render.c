/* mk_render.c -- run a model the way the DS does, and draw what comes out.
 *
 * mk_render_model walks the model's SBC bytecode (NitroSystem
 * libraries/g3d/src/sbc.c) and feeds each shape's display list through a
 * float GX geometry engine: matrix stack, lighting, texture matrix, primitive
 * assembly. Alongside every matrix it carries a "provenance" -- which node
 * worlds, with which weights and offsets, the matrix is made of -- so the glTF
 * exporter can turn the same pass into joints, weights and a rest pose without
 * a second interpretation of the bytecode.
 *
 * mk_raster_draw is a small perspective-correct rasterizer with the DS's
 * texture modes, colour-0 transparency, translucency and back/front culling.
 */

#include "mk.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------ provenance */
static int prov_add(mk_drawlist *d, const mk_prov *p)
{
    if (d->nprov == d->provcap) {
        d->provcap = d->provcap ? d->provcap * 2 : 64;
        d->provs = mk_grow(d->provs, sizeof(mk_prov) * (size_t)d->provcap);
    }
    d->provs[d->nprov] = *p;
    return d->nprov++;
}
static int prov_node(mk_drawlist *d, int node)
{
    mk_prov p;
    memset(&p, 0, sizeof p);
    p.n = 1;
    p.node[0] = (s16)node;
    p.w[0] = 1;
    m4_identity(&p.off[0]);
    return prov_add(d, &p);
}
static int prov_root(mk_drawlist *d, const mat4 *m)
{
    mk_prov p;
    memset(&p, 0, sizeof p);
    p.n = 1;
    p.node[0] = -1;
    p.w[0] = 1;
    p.off[0] = *m;
    return prov_add(d, &p);
}
static int prov_mul(mk_drawlist *d, int src, const mat4 *op)
{
    mk_prov p = d->provs[src];
    for (int i = 0; i < p.n; i++)
        m4_mul(&p.off[i], &p.off[i], op);
    return prov_add(d, &p);
}

/* ------------------------------------------------------------ GX state */
typedef struct {
    mat4 pos;
    mat4 vec;
    int prov;
} gxmtx;

typedef struct {
    const mk_scene *sc;
    mk_drawlist *out;
    gxmtx cur;
    gxmtx stack[32];
    int mtxMode;
    /* texture matrix as s' = a[0]s + a[1]t + a[2], t' = a[3]s + a[4]t + a[5] */
    float tm[6];
    int tmSet;
    /* material state */
    u32 polyAttr, texParam, plttBase;
    u16 diff, amb, spec, emi;
    int curMat, curShp, curNode;
    int tex, pal;
    /* vertex state */
    float col[3];
    float nrm[3];
    int hasNrm;
    float lit[3];
    int hasLit;
    float uv[2], fuv[2];
    int hasUv;
    float v[3];
    /* primitive assembly */
    int prim;
    int nv;
    mk_vtx verts[4];
    int stripOdd;
    int inPrim;
} gx;

static void col555(u16 c, float *o)
{
    o[0] = (float)(c & 31) / 31.0f;
    o[1] = (float)((c >> 5) & 31) / 31.0f;
    o[2] = (float)((c >> 10) & 31) / 31.0f;
}

static void emit_tri(gx *g, const mk_vtx *a, const mk_vtx *b, const mk_vtx *c)
{
    mk_drawlist *d = g->out;
    if (d->npoly == d->cap) {
        d->cap = d->cap ? d->cap * 2 : 256;
        d->polys = mk_grow(d->polys, sizeof(mk_poly) * (size_t)d->cap);
    }
    mk_poly *p = &d->polys[d->npoly++];
    memset(p, 0, sizeof *p);
    p->mat = g->curMat;
    p->shp = g->curShp;
    p->node = g->curNode;
    p->polyAttr = g->polyAttr;
    p->texParam = g->texParam;
    p->plttBase = g->plttBase;
    p->tex = g->tex;
    p->pal = g->pal;
    memcpy(p->texMtx, g->tm, sizeof g->tm);
    if (!g->tmSet || ((g->texParam >> 30) & 3) != 1) {
        p->texMtx[0] = 1; p->texMtx[1] = 0; p->texMtx[2] = 0;
        p->texMtx[3] = 0; p->texMtx[4] = 1; p->texMtx[5] = 0;
    }
    p->nvtx = 3;
    p->v[0] = *a;
    p->v[1] = *b;
    p->v[2] = *c;
}

static void light_vertex(gx *g, const float *nModel)
{
    const mk_scene *sc = g->sc;
    float n[3];
    m4_xform_dir(&g->cur.vec, nModel, n);
    m4_xform_dir(&sc->view, n, n);
    float l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (l > 0)
        n[0] /= l, n[1] /= l, n[2] /= l;
    float dif[3], amb[3], spe[3], emi[3];
    col555(g->diff, dif);
    col555(g->amb, amb);
    col555(g->spec, spe);
    col555(g->emi, emi);
    float o[3] = {emi[0], emi[1], emi[2]};
    for (int i = 0; i < 4; i++) {
        if (!(g->polyAttr & (1u << i)) || !sc->lightOn[i])
            continue;
        float lc[3], *L = (float *)sc->lightDir[i];
        col555(sc->lightColor[i], lc);
        float dl = -(L[0] * n[0] + L[1] * n[1] + L[2] * n[2]);
        if (dl < 0)
            dl = 0;
        /* half vector between the light and the viewer looking down -z */
        float h[3] = {-L[0], -L[1], -L[2] + 1};
        float hl = sqrtf(h[0] * h[0] + h[1] * h[1] + h[2] * h[2]);
        float sl = 0;
        if (hl > 0) {
            sl = (h[0] * n[0] + h[1] * n[1] + h[2] * n[2]) / hl;
            sl = sl < 0 ? 0 : sl * sl;
        }
        for (int k = 0; k < 3; k++)
            o[k] += lc[k] * (dif[k] * dl + amb[k] + spe[k] * sl);
    }
    for (int k = 0; k < 3; k++)
        g->lit[k] = o[k] > 1 ? 1 : o[k];
    g->hasLit = 1;
}

static void push_vertex(gx *g)
{
    mk_vtx vx;
    memset(&vx, 0, sizeof vx);
    float w[3];
    m4_xform(&g->cur.pos, g->v, w);
    m4_xform(&g->sc->view, w, vx.pos);
    memcpy(vx.fpos, g->v, sizeof vx.fpos);
    if (g->hasNrm) {
        m4_xform_dir(&g->cur.vec, g->nrm, w);
        m4_xform_dir(&g->sc->view, w, vx.nrm);
        memcpy(vx.fnrm, g->nrm, sizeof vx.fnrm);
        vx.has_nrm = 1;
    }
    const float *c = g->hasLit && (g->polyAttr & 15) ? g->lit : g->col;
    vx.col_last = g->hasNrm && !g->hasLit;
    memcpy(vx.col, c, 3 * sizeof(float));
    memcpy(vx.fcol, g->col, sizeof vx.fcol);
    vx.has_col = 1;
    vx.col[3] = (float)((g->polyAttr >> 16) & 31) / 31.0f;
    vx.uv[0] = g->uv[0];
    vx.uv[1] = g->uv[1];
    vx.fuv[0] = g->fuv[0];
    vx.fuv[1] = g->fuv[1];
    vx.has_uv = g->hasUv;
    vx.prov = g->cur.prov;
    if (!g->inPrim)
        return;
    g->verts[g->nv++] = vx;
    switch (g->prim) {
    case 0:
        if (g->nv == 3) {
            emit_tri(g, &g->verts[0], &g->verts[1], &g->verts[2]);
            g->nv = 0;
        }
        break;
    case 1:
        if (g->nv == 4) {
            emit_tri(g, &g->verts[0], &g->verts[1], &g->verts[2]);
            emit_tri(g, &g->verts[0], &g->verts[2], &g->verts[3]);
            g->nv = 0;
        }
        break;
    case 2:
        if (g->nv == 3) {
            if (g->stripOdd)
                emit_tri(g, &g->verts[1], &g->verts[0], &g->verts[2]);
            else
                emit_tri(g, &g->verts[0], &g->verts[1], &g->verts[2]);
            g->stripOdd ^= 1;
            g->verts[0] = g->verts[1];
            g->verts[1] = g->verts[2];
            g->nv = 2;
        }
        break;
    case 3:
        if (g->nv == 4) {
            /* quad strip: v0 v1 v3 v2 */
            emit_tri(g, &g->verts[0], &g->verts[1], &g->verts[3]);
            emit_tri(g, &g->verts[0], &g->verts[3], &g->verts[2]);
            g->verts[0] = g->verts[2];
            g->verts[1] = g->verts[3];
            g->nv = 2;
        }
        break;
    }
}

static void texcoord(gx *g, float s, float t)
{
    g->fuv[0] = s;
    g->fuv[1] = t;
    g->hasUv = 1;
    if (g->tmSet && ((g->texParam >> 30) & 3) == 1) {
        g->uv[0] = g->tm[0] * s + g->tm[1] * t + g->tm[2];
        g->uv[1] = g->tm[3] * s + g->tm[4] * t + g->tm[5];
    } else {
        g->uv[0] = s;
        g->uv[1] = t;
    }
}

/* Matrix ops on the current matrix in the current mode. op is the local
 * matrix in column-vector form: cur = cur * op. */
static void mtx_mult(gx *g, const mat4 *op, int affectsVec)
{
    if (g->mtxMode == 3)
        return;   /* texture matrix ops from a display list: not emitted by g3dcvtr */
    if (g->mtxMode == 0)
        return;   /* projection: ignored, the scene owns the camera */
    m4_mul(&g->cur.pos, &g->cur.pos, op);
    if (g->mtxMode == 2 && affectsVec) {
        mat4 r = *op;
        r.m[12] = r.m[13] = r.m[14] = 0;
        m4_mul(&g->cur.vec, &g->cur.vec, &r);
    }
    g->cur.prov = prov_mul(g->out, g->cur.prov, op);
}

static void mtx_load(gx *g, const mat4 *m)
{
    if (g->mtxMode == 0 || g->mtxMode == 3)
        return;
    g->cur.pos = *m;
    if (g->mtxMode == 2) {
        g->cur.vec = *m;
        g->cur.vec.m[12] = g->cur.vec.m[13] = g->cur.vec.m[14] = 0;
    }
    g->cur.prov = prov_root(g->out, m);
}

/* DS 4x3 / 3x3 / 4x4 matrices as fx32 words in row-vector order map
 * straight into our column-major array (see mk.h). */
static void read_mtx(const u8 *p, int rows, int cols, mat4 *m)
{
    m4_identity(m);
    for (int r = 0; r < rows; r++)
        for (int c = 0; c < cols; c++)
            m->m[r * 4 + c] = (float)rds32(p + 4 * (r * cols + c)) / 4096.0f;
}

static const int gx_nparams[256] = {
    [0x10] = 1, [0x12] = 1, [0x13] = 1, [0x14] = 1, [0x16] = 16, [0x17] = 12,
    [0x18] = 16, [0x19] = 12, [0x1A] = 9, [0x1B] = 3, [0x1C] = 3,
    [0x20] = 1, [0x21] = 1, [0x22] = 1, [0x23] = 2, [0x24] = 1, [0x25] = 1,
    [0x26] = 1, [0x27] = 1, [0x28] = 1, [0x29] = 1, [0x2A] = 1, [0x2B] = 1,
    [0x30] = 1, [0x31] = 1, [0x32] = 1, [0x33] = 1, [0x34] = 32,
    [0x40] = 1, [0x50] = 1, [0x60] = 1, [0x70] = 3, [0x71] = 2, [0x72] = 1,
};

static void gx_restore(gx *g, int idx)
{
    g->cur = g->stack[idx & 31];
}

static void run_dl(gx *g, const u8 *dl, u32 len)
{
    u32 i = 0;
    while (i + 4 <= len) {
        u8 ops[4] = {dl[i], dl[i + 1], dl[i + 2], dl[i + 3]};
        i += 4;
        for (int k = 0; k < 4; k++) {
            int op = ops[k];
            int np = gx_nparams[op];
            if (i + 4u * (u32)np > len)
                return;
            const u8 *p = dl + i;
            u32 a = np ? rd32(p) : 0;
            i += 4u * (u32)np;
            switch (op) {
            case 0x10: g->mtxMode = a & 3; break;
            case 0x11:
                g->stack[31] = g->cur;   /* a push: only g3dcvtr never uses it */
                break;
            case 0x12: g->cur = g->stack[31]; break;
            case 0x13: g->stack[a & 31] = g->cur; break;
            case 0x14: gx_restore(g, (int)(a & 31)); break;
            case 0x15: { mat4 m; m4_identity(&m); mtx_load(g, &m); break; }
            case 0x16: case 0x17: {
                mat4 m;
                read_mtx(p, op == 0x16 ? 4 : 4, op == 0x16 ? 4 : 3, &m);
                if (op == 0x16) {
                    /* 4x4 load: keep it affine */
                    m.m[3] = m.m[7] = m.m[11] = 0;
                    m.m[15] = 1;
                }
                mtx_load(g, &m);
                break;
            }
            case 0x18: case 0x19: case 0x1A: {
                mat4 m;
                if (op == 0x18) {
                    read_mtx(p, 4, 4, &m);
                    m.m[3] = m.m[7] = m.m[11] = 0;
                    m.m[15] = 1;
                } else if (op == 0x19)
                    read_mtx(p, 4, 3, &m);
                else
                    read_mtx(p, 3, 3, &m);
                mtx_mult(g, &m, 1);
                break;
            }
            case 0x1B: {
                mat4 m;
                m4_identity(&m);
                for (int c = 0; c < 3; c++)
                    m.m[c * 5] = (float)rds32(p + 4 * c) / 4096.0f;
                mtx_mult(g, &m, 0);
                break;
            }
            case 0x1C: {
                mat4 m;
                m4_identity(&m);
                for (int c = 0; c < 3; c++)
                    m.m[12 + c] = (float)rds32(p + 4 * c) / 4096.0f;
                mtx_mult(g, &m, 1);
                break;
            }
            case 0x20: col555((u16)a, g->col); g->hasLit = 0; break;
            case 0x21: {
                for (int c = 0; c < 3; c++) {
                    int v = (int)((a >> (10 * c)) & 0x3FF);
                    if (v & 0x200)
                        v -= 0x400;
                    g->nrm[c] = (float)v / 512.0f;
                }
                g->hasNrm = 1;
                light_vertex(g, g->nrm);
                break;
            }
            case 0x22:
                texcoord(g, (float)(s16)(a & 0xFFFF) / 16.0f, (float)(s16)(a >> 16) / 16.0f);
                break;
            case 0x23:
                g->v[0] = (float)(s16)(a & 0xFFFF) / 4096.0f;
                g->v[1] = (float)(s16)(a >> 16) / 4096.0f;
                g->v[2] = (float)rds16(p + 4) / 4096.0f;
                push_vertex(g);
                break;
            case 0x24:
                for (int c = 0; c < 3; c++) {
                    int v = (int)((a >> (10 * c)) & 0x3FF);
                    if (v & 0x200)
                        v -= 0x400;
                    g->v[c] = (float)v / 64.0f;
                }
                push_vertex(g);
                break;
            case 0x25: case 0x26: case 0x27: {
                int ax = op == 0x25 ? 0 : op == 0x26 ? 0 : 1;
                int ay = op == 0x25 ? 1 : 2;
                g->v[ax] = (float)(s16)(a & 0xFFFF) / 4096.0f;
                g->v[ay] = (float)(s16)(a >> 16) / 4096.0f;
                push_vertex(g);
                break;
            }
            case 0x28:
                for (int c = 0; c < 3; c++) {
                    int v = (int)((a >> (10 * c)) & 0x3FF);
                    if (v & 0x200)
                        v -= 0x400;
                    g->v[c] += (float)v / 4096.0f;
                }
                push_vertex(g);
                break;
            case 0x29: g->polyAttr = a; break;
            case 0x2A: g->texParam = a; break;
            case 0x2B: g->plttBase = a; break;
            case 0x30:
                g->diff = (u16)(a & 0x7FFF);
                g->amb = (u16)((a >> 16) & 0x7FFF);
                if (a & 0x8000) {
                    col555(g->diff, g->col);
                    g->hasLit = 0;
                }
                break;
            case 0x31:
                g->spec = (u16)(a & 0x7FFF);
                g->emi = (u16)((a >> 16) & 0x7FFF);
                break;
            case 0x40:
                g->prim = (int)(a & 3);
                g->nv = 0;
                g->stripOdd = 0;
                g->inPrim = 1;
                break;
            case 0x41:
                g->inPrim = 0;
                g->nv = 0;
                break;
            default:
                break;
            }
        }
    }
}

/* ------------------------------------------------------------ texture matrix */
/* NNSi_G3dSendTexSRT{Maya,Si3d,3dsMax,Xsi} (libraries/g3d/src/cgtool), the
 * general case of each computed in float; their flag shortcuts are the same
 * formulas with S=1, R=0 or T=0. Output is row-vector (s,t,1/16,1/16), kept
 * as s' = tm0 s + tm1 t + tm2, t' = tm3 s + tm4 t + tm5 in texels. */
static void texmtx(float *tm, int mode, float sS, float sT, float sinR, float cosR, float tS,
                   float tT, float W, float H, float magW, float magH)
{
    float m00, m01, m10, m11, t30, t31;   /* t3x = m3x / 16 */
    float hw = W > 0 ? H / W : 0, wh = H > 0 ? W / H : 0;
    switch (mode) {
    case 1:   /* SI3D: no rotation */
        m00 = sS; m11 = sT; m01 = m10 = 0;
        t30 = -sS * tS * W;
        t31 = -sT * tT * H;
        break;
    case 2: { /* 3ds Max */
        float p = -W / 2 - tS * W, q = -H / 2 + tT * H;
        m00 = sS * cosR; m11 = sT * cosR;
        m01 = sT * sinR * hw; m10 = -sS * sinR * wh;
        t30 = sS * cosR * p - sS * sinR * q + W / 2;
        t31 = sT * sinR * p + sT * cosR * q + H / 2;
        break;
    }
    case 3: { /* XSI */
        float p = (tS * cosR + tT * sinR) * sS, q = (tS * sinR - tT * cosR) * sT;
        m00 = sS * cosR; m11 = sT * cosR;
        m01 = sT * sinR * hw; m10 = -sS * sinR * wh;
        t30 = W * (sS * sinR - p);
        t31 = -H * (sT * cosR + q - 1);
        break;
    }
    default:  /* Maya */
        m00 = sS * cosR; m11 = sT * cosR;
        m01 = -sT * sinR * hw; m10 = sS * sinR * wh;
        t30 = (-sS * sinR - sS * cosR + sS) * W / 2 - sS * tS * W;
        t31 = (sT * sinR - sT * cosR - sT + 2) * H / 2 + sT * tT * H;
        break;
    }
    m00 *= magW; t30 *= magW;
    m11 *= magH; t31 *= magH;
    if (mode != 1) {
        m01 *= magW;
        m10 *= magH;
    }
    tm[0] = m00; tm[1] = m10; tm[2] = t30;
    tm[3] = m01; tm[4] = m11; tm[5] = t31;
}

/* ------------------------------------------------------------ SBC */
/* NNSi_G3dFuncSbc_BB/BBY on a view-space matrix: keep the translation and
 * each axis's length, turn to face the viewer (BBY keeps the up axis's
 * screen direction). */
void mk_billboard(const mat4 *vm, int yOnly, mat4 *b)
{
    float sx = sqrtf(vm->m[0] * vm->m[0] + vm->m[1] * vm->m[1] + vm->m[2] * vm->m[2]);
    float sy = sqrtf(vm->m[4] * vm->m[4] + vm->m[5] * vm->m[5] + vm->m[6] * vm->m[6]);
    float sz = sqrtf(vm->m[8] * vm->m[8] + vm->m[9] * vm->m[9] + vm->m[10] * vm->m[10]);
    m4_identity(b);
    b->m[12] = vm->m[12];
    b->m[13] = vm->m[13];
    b->m[14] = vm->m[14];
    if (yOnly) {
        float y[2] = {vm->m[4], vm->m[5]};
        float yl = sqrtf(y[0] * y[0] + y[1] * y[1]);
        if (yl > 1e-6f) {
            y[0] /= yl;
            y[1] /= yl;
        } else
            y[0] = 0, y[1] = 1;
        b->m[0] = y[1] * sx; b->m[1] = -y[0] * sx;
        b->m[4] = y[0] * sy; b->m[5] = y[1] * sy;
        b->m[10] = sz;
    } else {
        b->m[0] = sx;
        b->m[5] = sy;
        b->m[10] = sz;
    }
}

static int node_visible_at(const mk_scene *s, int node, int dflt)
{
    int v;
    if (s->anm[MK_ANM_VIS] && mk_anim_vis(s->anm[MK_ANM_VIS], node, (int)s->frame[MK_ANM_VIS], &v))
        return v;
    return dflt;
}

/* NNSi_G3dSendJointSRTBasic/Maya as a matrix */
static void joint_matrix(const mk_scene *s, int node, const u8 *cmd, mat4 *out, mat4 *outTC,
                         mat4 *outRS, float (*scaleCache)[3], u8 *scaleOne)
{
    const mk_model *m = s->mdl;
    const mk_node *nd = &m->nodes[node];
    mk_jnt_result r;
    if (!(s->anm[MK_ANM_JNT] && mk_anim_jnt(s->anm[MK_ANM_JNT], m, node, s->frame[MK_ANM_JNT], &r))) {
        memcpy(r.t, nd->t, sizeof r.t);
        memcpy(r.r, nd->r, sizeof r.r);
        memcpy(r.s, nd->s, sizeof r.s);
        memcpy(r.invs, nd->invs, sizeof r.invs);
        r.flag = (nd->flag & 1 ? MK_JNT_TRANS_ZERO : 0) | (nd->flag & 2 ? MK_JNT_ROT_ZERO : 0) |
                 (nd->flag & 4 ? MK_JNT_SCALE_ONE : 0);
    }
    mat4 T, R, S;
    m4_identity(&T);
    m4_identity(&R);
    m4_identity(&S);
    if (!(r.flag & MK_JNT_TRANS_ZERO))
        T.m[12] = r.t[0], T.m[13] = r.t[1], T.m[14] = r.t[2];
    if (!(r.flag & MK_JNT_ROT_ZERO))
        for (int c = 0; c < 3; c++)
            for (int k = 0; k < 3; k++)
                R.m[c * 4 + k] = r.r[c * 3 + k];
    if (!(r.flag & MK_JNT_SCALE_ONE))
        S.m[0] = r.s[0], S.m[5] = r.s[1], S.m[10] = r.s[2];
    *out = T;
    if (m->scalingRule == 1 && cmd) {
        /* Maya segment scale compensate */
        u8 opFlag = cmd[3];
        int parent = cmd[2];
        if (opFlag & 2) {
            if (r.flag & MK_JNT_SCALE_ONE)
                scaleOne[node] = 1;
            else {
                scaleOne[node] = 0;
                memcpy(scaleCache[node], r.invs, sizeof r.invs);
            }
        }
        if ((opFlag & 1) && !scaleOne[parent]) {
            mat4 C;
            m4_identity(&C);
            C.m[0] = scaleCache[parent][0];
            C.m[5] = scaleCache[parent][1];
            C.m[10] = scaleCache[parent][2];
            m4_mul(out, out, &C);
        }
    }
    /* the two halves, for exporting segment scale exactly */
    *outTC = *out;
    m4_mul(outRS, &R, &S);
    m4_mul(out, out, &R);
    m4_mul(out, out, &S);
}

static void material_state(const mk_scene *s, int mi, mk_mat *st)
{
    const mk_model *m = s->mdl;
    *st = m->mats[mi];
    mk_mat_result r;
    for (int k = MK_ANM_SRT; k <= MK_ANM_MAT; k++) {
        if (!s->anm[k])
            continue;
        memset(&r, 0, sizeof r);
        if (!mk_anim_mat(s->anm[k], st->name.s, (int)s->frame[k], &r))
            continue;
        if (r.has_srt) {
            st->scaleS = r.scaleS;
            st->scaleT = r.scaleT;
            st->sinR = r.sinR;
            st->cosR = r.cosR;
            st->transS = r.transS;
            st->transT = r.transT;
            st->flag |= 1;
            st->texImageParam = (st->texImageParam & ~0xC0000000u) | (1u << 30);
        }
        if (r.has_pat && s->tex) {
            for (int t = 0; t < s->tex->ntex; t++)
                if (!strcmp(s->tex->tex[t].name.s, r.texName.s)) {
                    st->tex = t;
                    st->texName = r.texName;
                    u32 e = s->tex->tex[t].extra;
                    st->origW = (u16)(e & 0x7FF);
                    st->origH = (u16)((e >> 11) & 0x3FF);
                }
            if (r.pat_has_pal)
                for (int p = 0; p < s->tex->npal; p++)
                    if (!strcmp(s->tex->pal[p].name.s, r.palName.s)) {
                        st->pal = p;
                        st->palName = r.palName;
                    }
        }
        if (r.has_col) {
            st->diffAmb = (st->diffAmb & 0x8000u) | r.diff | (u32)r.amb << 16;
            st->specEmi = (st->specEmi & 0x8000u) | r.spec | (u32)r.emi << 16;
            st->polyAttr = (st->polyAttr & ~0x1F0000u) | (u32)(r.alpha & 31) << 16;
            st->polyAttrMask |= 0x1F0000u;
            st->flag |= 0x40 | 0x80 | 0x200 | 0x400;
        }
    }
}

static void apply_material(gx *g, const mk_mat *st)
{
    static const u32 colMask[8] = {0, 0x7fff, 0x7fff0000, 0x7fff7fff, 0x8000, 0xffff,
                                   0x7fff8000, 0x7fffffff};
    /* global defaults, as NNS_G3dGlbInit leaves them */
    u32 glbC0 = 0x4210 | 0x8000 | (0x2108u << 16);   /* diffuse 16, ambient 8 */
    u32 glbC1 = 0;
    u32 glbPoly = 0x001F00C0u | 1;                     /* light0, front, alpha 31 */
    u32 mk0 = colMask[(st->flag >> 6) & 7], mk1 = colMask[(st->flag >> 9) & 7];
    u32 c0 = (glbC0 & ~mk0) | (st->diffAmb & mk0);
    u32 c1 = (glbC1 & ~mk1) | (st->specEmi & mk1);
    g->polyAttr = (glbPoly & ~st->polyAttrMask) | (st->polyAttr & st->polyAttrMask);
    g->texParam = st->texImageParam;
    g->plttBase = st->texPlttBase;
    g->diff = (u16)(c0 & 0x7FFF);
    g->amb = (u16)((c0 >> 16) & 0x7FFF);
    if (c0 & 0x8000) {
        col555(g->diff, g->col);
        g->hasLit = 0;
    }
    g->spec = (u16)(c1 & 0x7FFF);
    g->emi = (u16)((c1 >> 16) & 0x7FFF);
    g->tex = st->tex;
    g->pal = st->pal;
    /* the texture's own format bits ride in from the texset */
    if (st->tex >= 0 && g->sc->tex) {
        u32 tp = g->sc->tex->tex[st->tex].param;
        g->texParam = (g->texParam & 0xC00F0000u) | (tp & 0x3FF00000u);
    }
    g->tmSet = 0;
    if (st->flag & 1) {
        float W = st->origW, H = st->origH;
        if (st->tex >= 0 && g->sc->tex && (W == 0 || H == 0)) {
            W = (float)g->sc->tex->tex[st->tex].w;
            H = (float)g->sc->tex->tex[st->tex].h;
        }
        texmtx(g->tm, g->sc->mdl->texMtxMode, st->scaleS, st->scaleT, st->sinR, st->cosR,
               st->transS, st->transT, W, H, st->magW ? st->magW : 1, st->magH ? st->magH : 1);
        g->tmSet = 1;
    }
}

void mk_scene_init(mk_scene *s, const mk_model *m, const mk_texset *t)
{
    memset(s, 0, sizeof *s);
    s->mdl = m;
    s->tex = t;
    m4_identity(&s->view);
    /* one white light from over the viewer's shoulder, like a field scene */
    s->lightOn[0] = 1;
    s->lightColor[0] = 0x7FFF;
    float L[3] = {-0.3f, -0.6f, -0.75f};
    float l = sqrtf(L[0] * L[0] + L[1] * L[1] + L[2] * L[2]);
    for (int k = 0; k < 3; k++)
        s->lightDir[0][k] = L[k] / l;
}

void mk_drawlist_free(mk_drawlist *d)
{
    free(d->polys);
    free(d->provs);
    free(d->world);
    free(d->local);
    free(d->sscTC);
    free(d->sscRS);
    free(d->visible);
    free(d->matState);
    memset(d, 0, sizeof *d);
}

void mk_render_model(const mk_scene *s, mk_drawlist *out)
{
    const mk_model *m = s->mdl;
    memset(out, 0, sizeof *out);
    out->nnode = m->numNode;
    out->world = mk_alloc(sizeof(mat4) * (size_t)(m->numNode + 1));
    out->local = mk_alloc(sizeof(mat4) * (size_t)(m->numNode + 1));
    out->sscTC = mk_alloc(sizeof(mat4) * (size_t)(m->numNode + 1));
    out->sscRS = mk_alloc(sizeof(mat4) * (size_t)(m->numNode + 1));
    out->visible = mk_alloc(sizeof(int) * (size_t)(m->numNode + 1));
    out->matState = mk_alloc(sizeof(mk_mat) * (size_t)(m->numMat + 1));
    for (int i = 0; i < m->numNode; i++) {
        m4_identity(&out->world[i]);
        m4_identity(&out->local[i]);
        m4_identity(&out->sscTC[i]);
        m4_identity(&out->sscRS[i]);
    }
    for (int i = 0; i < m->numMat; i++)
        material_state(s, i, &out->matState[i]);
    gx *g = mk_alloc(sizeof *g);
    g->sc = s;
    g->out = out;
    m4_identity(&g->cur.pos);
    m4_identity(&g->cur.vec);
    g->cur.prov = prov_root(out, &g->cur.pos);
    for (int i = 0; i < 32; i++)
        g->stack[i] = g->cur;
    g->mtxMode = 2;
    g->curMat = g->curShp = g->curNode = -1;
    g->tex = g->pal = -1;
    g->col[0] = g->col[1] = g->col[2] = 1;
    float (*scaleCache)[3] = mk_alloc(sizeof(float) * 3 * 256);
    u8 *scaleOne = mk_alloc(256);
    memset(scaleOne, 1, 256);
    int nodeVisible = 1, matTransparent = 0, matValid = 0;
    const u8 *c = m->sbc, *end = m->sbc + m->sbcLen;
    int guard = 0;
    while (c < end && guard++ < 1 << 20) {
        int cmd = *c & 0x1F, opt = *c & 0xE0;
        switch (cmd) {
        case 0x00:
            c += 1;
            break;
        case 0x01:
            c = end;
            break;
        case 0x02: {
            if (c + 3 > end) { c = end; break; }
            int n = c[1];
            g->curNode = n;
            nodeVisible = node_visible_at(s, n, c[2] & 1);
            if (n < m->numNode)
                out->visible[n] = nodeVisible;
            c += 3;
            break;
        }
        case 0x03:
            if (c + 2 > end) { c = end; break; }
            if (nodeVisible || s->drawHidden)
                gx_restore(g, c[1]);
            c += 2;
            break;
        case 0x04: {
            if (c + 2 > end) { c = end; break; }
            int mi = c[1];
            if (mi < m->numMat && (nodeVisible || s->drawHidden || !(matValid && mi == g->curMat))) {
                const mk_mat *st = &out->matState[mi];
                g->curMat = mi;
                matValid = 1;
                u32 alpha = ((st->polyAttrMask & 0x1F0000u) ? st->polyAttr : 0x1F0000u) & 0x1F0000u;
                if (alpha || s->drawHidden) {
                    matTransparent = 0;
                    apply_material(g, st);
                    if (st->flag & 0x20)
                        g->polyAttr &= ~0x1F0000u;   /* wireframe */
                } else
                    matTransparent = 1;
            }
            c += 2;
            break;
        }
        case 0x05: {
            if (c + 2 > end) { c = end; break; }
            int si = c[1];
            if ((nodeVisible || s->drawHidden) && !matTransparent && si < m->numShp) {
                g->curShp = si;
                run_dl(g, m->shps[si].dl, m->shps[si].dlLen);
            }
            c += 2;
            break;
        }
        case 0x06: {
            int len = 4 + (opt == 0x20 || opt == 0x60) + (opt == 0x40 || opt == 0x60);
            if (c + len > end) { c = end; break; }
            int n = c[1];
            if (opt == 0x40)
                gx_restore(g, c[4]);
            else if (opt == 0x60)
                gx_restore(g, c[5]);
            if (n < m->numNode) {
                mat4 J;
                joint_matrix(s, n, c, &J, &out->sscTC[n], &out->sscRS[n], scaleCache, scaleOne);
                m4_mul(&g->cur.pos, &g->cur.pos, &J);
                mat4 Jr = J;
                Jr.m[12] = Jr.m[13] = Jr.m[14] = 0;
                m4_mul(&g->cur.vec, &g->cur.vec, &Jr);
                out->world[n] = g->cur.pos;
                out->local[n] = J;
                g->cur.prov = prov_node(out, n);
            }
            if (opt == 0x20 || opt == 0x60)
                g->stack[c[4] & 31] = g->cur;
            c += len;
            break;
        }
        case 0x07: case 0x08: {
            int len = 2 + (opt == 0x40 || opt == 0x60) + (opt == 0x20 || opt == 0x60);
            if (c + len > end) { c = end; break; }
            if (opt == 0x40)
                gx_restore(g, c[2]);
            else if (opt == 0x60)
                gx_restore(g, c[3]);
            /* billboard: in view space keep translation and axis lengths,
             * face the camera (BBY keeps the model's up axis upright) */
            mat4 vm, inv, b;
            m4_mul(&vm, &s->view, &g->cur.pos);
            mk_billboard(&vm, cmd == 0x08, &b);
            m4_invert(&inv, &s->view);
            m4_mul(&g->cur.pos, &inv, &b);
            if (c[1] < m->numNode) {
                /* bound to the node in its billboard space: the exporter's
                 * inverse bind for a billboard joint is its rest billboard */
                g->cur.prov = prov_node(out, c[1]);
            } else
                g->cur.prov = prov_root(out, &g->cur.pos);
            if (opt == 0x20 || opt == 0x60)
                g->stack[c[2] & 31] = g->cur;
            c += len;
            break;
        }
        case 0x09: {
            if (c + 3 > end) { c = end; break; }
            int dst = c[1], num = c[2];
            if (c + 3 + 3 * num > end) { c = end; break; }
            mat4 sum, sumN;
            memset(&sum, 0, sizeof sum);
            memset(&sumN, 0, sizeof sumN);
            mk_prov pv;
            memset(&pv, 0, sizeof pv);
            for (int i = 0; i < num; i++) {
                const u8 *e = c + 3 + 3 * i;
                int slot = e[0] & 31, jn = e[1];
                float w = (float)e[2] / 256.0f;
                gxmtx *sm = &g->stack[slot];
                mat4 X = sm->pos, Y = sm->vec;
                if (jn < m->numNode && m->nodes[jn].has_evp) {
                    m4_mul(&X, &X, &m->nodes[jn].invM);
                    mat4 n3;
                    m4_identity(&n3);
                    for (int cc = 0; cc < 3; cc++)
                        for (int r = 0; r < 3; r++)
                            n3.m[cc * 4 + r] = m->nodes[jn].invN[cc * 3 + r];
                    m4_mul(&Y, &Y, &n3);
                }
                for (int k = 0; k < 16; k++) {
                    sum.m[k] += w * X.m[k];
                    sumN.m[k] += w * Y.m[k];
                }
                const mk_prov *sp = &out->provs[sm->prov];
                for (int q = 0; q < sp->n && pv.n < MK_MAX_INFL; q++) {
                    pv.node[pv.n] = sp->node[q];
                    pv.w[pv.n] = sp->w[q] * w;
                    pv.off[pv.n] = sp->off[q];
                    if (jn < m->numNode && m->nodes[jn].has_evp)
                        m4_mul(&pv.off[pv.n], &pv.off[pv.n], &m->nodes[jn].invM);
                    pv.n++;
                }
            }
            sum.m[15] = 1;
            sumN.m[15] = 1;
            sumN.m[12] = sumN.m[13] = sumN.m[14] = 0;
            g->cur.pos = sum;
            g->cur.vec = sumN;
            g->cur.prov = prov_add(out, &pv);
            g->stack[dst & 31] = g->cur;
            c += 3 + 3 * num;
            break;
        }
        case 0x0A: {
            if (c + 9 > end) { c = end; break; }
            u32 rel = rd32(c + 1), sz = rd32(c + 5);
            if ((size_t)rel + sz <= (size_t)(end - c))
                run_dl(g, c + rel, sz);
            c += 9;
            break;
        }
        case 0x0B: {
            mat4 S;
            m4_identity(&S);
            float v = opt == 0 ? m->posScale : m->invPosScale;
            S.m[0] = S.m[5] = S.m[10] = v;
            mtx_mult(g, &S, 0);
            c += 1;
            break;
        }
        case 0x0C: case 0x0D:
            /* env/projection mapping: the texgen bits already say NORMAL or
             * VERTEX; the rasterizer derives those coordinates itself */
            c += 3;
            break;
        default:
            c = end;   /* unknown opcode: stop rather than misread */
            break;
        }
    }
    free(scaleCache);
    free(scaleOne);
    free(g);
}

/* ------------------------------------------------------------ rasterizer */
void mk_raster_init(mk_raster *r, int w, int h)
{
    memset(r, 0, sizeof *r);
    r->w = w;
    r->h = h;
    r->rgba = mk_alloc((size_t)w * (size_t)h * 4);
    r->depth = mk_alloc(sizeof(float) * (size_t)w * (size_t)h);
    r->clear = 0xFF403830u;
}
void mk_raster_free(mk_raster *r)
{
    for (int i = 0; i < r->ncache; i++)
        free(r->cache[i].px);
    free(r->cache);
    free(r->rgba);
    free(r->depth);
    memset(r, 0, sizeof *r);
}
void mk_raster_clear(mk_raster *r)
{
    size_t n = (size_t)r->w * (size_t)r->h;
    for (size_t i = 0; i < n; i++) {
        wr32(r->rgba + 4 * i, r->clear);
        r->depth[i] = 1e30f;
    }
}

static struct mk_texcache *tex_get(mk_raster *r, const mk_texset *ts, int tex, int pal)
{
    if (!ts || tex < 0 || tex >= ts->ntex || ts->tex[tex].fmt == MK_TEXFMT_NONE)
        return NULL;
    for (int i = 0; i < r->ncache; i++)
        if (r->cache[i].tex == tex && r->cache[i].pal == pal && r->cache[i].px)
            return &r->cache[i];
    r->cache = mk_grow(r->cache, sizeof(*r->cache) * (size_t)(r->ncache + 1));
    struct mk_texcache *c = &r->cache[r->ncache++];
    c->tex = tex;
    c->pal = pal;
    c->w = ts->tex[tex].w;
    c->h = ts->tex[tex].h;
    c->px = mk_tex_decode(&ts->tex[tex], pal >= 0 && pal < ts->npal ? &ts->pal[pal] : NULL);
    return c;
}

typedef struct {
    float x, y, z, w;     /* clip */
    float c[4];
    float uv[2];
} cvtx;

static void wrapc(int *v, int size, int rep, int flip)
{
    if (rep) {
        if (flip) {
            int p = *v % (size * 2);
            if (p < 0)
                p += size * 2;
            *v = p < size ? p : size * 2 - 1 - p;
        } else {
            int p = *v % size;
            *v = p < 0 ? p + size : p;
        }
    } else {
        if (*v < 0) *v = 0;
        if (*v >= size) *v = size - 1;
    }
}

typedef struct {
    mk_raster *r;
    struct mk_texcache *tc;
    u32 texParam, polyAttr;
    int translucent, pass;
} drawctx;

static void raster_tri(drawctx *dc, const cvtx *a, const cvtx *b, const cvtx *c)
{
    mk_raster *r = dc->r;
    float W = (float)r->w, H = (float)r->h;
    const cvtx *v[3] = {a, b, c};
    float sx[3], sy[3], sz[3], iw[3];
    for (int i = 0; i < 3; i++) {
        iw[i] = 1.0f / v[i]->w;
        sx[i] = (v[i]->x * iw[i] * 0.5f + 0.5f) * W;
        sy[i] = (0.5f - v[i]->y * iw[i] * 0.5f) * H;
        sz[i] = v[i]->z * iw[i];
    }
    float area = (sx[1] - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (sy[1] - sy[0]);
    if (fabsf(area) < 1e-9f)
        return;
    /* screen y points down: a negative area is counter-clockwise on screen
     * in y-up terms, i.e. the front face */
    int front = area < 0;
    if (front && !(dc->polyAttr & 0x80))
        return;
    if (!front && !(dc->polyAttr & 0x40))
        return;
    int x0 = (int)floorf(fminf(sx[0], fminf(sx[1], sx[2])));
    int x1 = (int)ceilf(fmaxf(sx[0], fmaxf(sx[1], sx[2])));
    int y0 = (int)floorf(fminf(sy[0], fminf(sy[1], sy[2])));
    int y1 = (int)ceilf(fmaxf(sy[0], fmaxf(sy[1], sy[2])));
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > r->w - 1) x1 = r->w - 1;
    if (y1 > r->h - 1) y1 = r->h - 1;
    int mode = (dc->polyAttr >> 4) & 3;
    int rs = (dc->texParam >> 16) & 1, rt = (dc->texParam >> 17) & 1;
    int fs = (dc->texParam >> 18) & 1, ft = (dc->texParam >> 19) & 1;
    float inv = 1.0f / area;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            float px = (float)x + 0.5f, py = (float)y + 0.5f;
            float w0 = ((sx[1] - px) * (sy[2] - py) - (sx[2] - px) * (sy[1] - py)) * inv;
            float w1 = ((sx[2] - px) * (sy[0] - py) - (sx[0] - px) * (sy[2] - py)) * inv;
            float w2 = 1 - w0 - w1;
            if (w0 < -1e-5f || w1 < -1e-5f || w2 < -1e-5f)
                continue;
            float z = w0 * sz[0] + w1 * sz[1] + w2 * sz[2];
            size_t pi = (size_t)y * (size_t)r->w + (size_t)x;
            if (z >= r->depth[pi])
                continue;
            float pw = w0 * iw[0] + w1 * iw[1] + w2 * iw[2];
            float p0 = w0 * iw[0] / pw, p1 = w1 * iw[1] / pw, p2 = w2 * iw[2] / pw;
            float col[4];
            for (int k = 0; k < 4; k++)
                col[k] = p0 * a->c[k] + p1 * b->c[k] + p2 * c->c[k];
            if (dc->tc && !r->notex) {
                float u = p0 * a->uv[0] + p1 * b->uv[0] + p2 * c->uv[0];
                float t = p0 * a->uv[1] + p1 * b->uv[1] + p2 * c->uv[1];
                int iu = (int)floorf(u), it = (int)floorf(t);
                wrapc(&iu, dc->tc->w, rs, fs);
                wrapc(&it, dc->tc->h, rt, ft);
                const u8 *tp = dc->tc->px + ((size_t)it * (size_t)dc->tc->w + (size_t)iu) * 4;
                float ta = tp[3] / 255.0f;
                if (mode == 1) {
                    for (int k = 0; k < 3; k++)
                        col[k] = col[k] * (1 - ta) + tp[k] / 255.0f * ta;
                } else {
                    for (int k = 0; k < 3; k++)
                        col[k] *= tp[k] / 255.0f;
                    col[3] *= ta;
                }
            }
            if (col[3] <= 0.004f)
                continue;
            int trans = col[3] < 0.996f;
            if (trans != dc->pass)
                continue;
            u8 *o = r->rgba + pi * 4;
            for (int k = 0; k < 3; k++) {
                float cv = col[k] < 0 ? 0 : col[k] > 1 ? 1 : col[k];
                if (trans)
                    o[k] = (u8)(o[k] * (1 - col[3]) + cv * 255 * col[3] + 0.5f);
                else
                    o[k] = (u8)(cv * 255 + 0.5f);
            }
            o[3] = 255;
            if (!trans)
                r->depth[pi] = z;
        }
}

static void clip_draw(drawctx *dc, cvtx *in, int n)
{
    /* clip against w > near (z > -w) */
    cvtx a[8], b[8];
    int na = n;
    memcpy(a, in, sizeof(cvtx) * (size_t)n);
    int nb = 0;
    for (int i = 0; i < na; i++) {
        cvtx *p = &a[i], *q = &a[(i + 1) % na];
        float dp = p->z + p->w, dq = q->z + q->w;
        if (dp >= 0)
            b[nb++] = *p;
        if ((dp >= 0) != (dq >= 0)) {
            float t = dp / (dp - dq);
            cvtx m;
            m.x = p->x + (q->x - p->x) * t;
            m.y = p->y + (q->y - p->y) * t;
            m.z = p->z + (q->z - p->z) * t;
            m.w = p->w + (q->w - p->w) * t;
            for (int k = 0; k < 4; k++)
                m.c[k] = p->c[k] + (q->c[k] - p->c[k]) * t;
            for (int k = 0; k < 2; k++)
                m.uv[k] = p->uv[k] + (q->uv[k] - p->uv[k]) * t;
            b[nb++] = m;
        }
    }
    for (int i = 1; i + 1 < nb; i++)
        raster_tri(dc, &b[0], &b[i], &b[i + 1]);
}

static void to_clip(const mat4 *proj, const float *p, cvtx *o)
{
    const float *m = proj->m;
    o->x = m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + m[12];
    o->y = m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + m[13];
    o->z = m[2] * p[0] + m[6] * p[1] + m[10] * p[2] + m[14];
    o->w = m[3] * p[0] + m[7] * p[1] + m[11] * p[2] + m[15];
}

void mk_raster_line(mk_raster *r, const mat4 *proj, const float a[3], const float b[3], u32 rgba)
{
    cvtx ca, cb;
    to_clip(proj, a, &ca);
    to_clip(proj, b, &cb);
    if (ca.w <= 1e-4f || cb.w <= 1e-4f)
        return;
    float x0 = (ca.x / ca.w * 0.5f + 0.5f) * (float)r->w, y0 = (0.5f - ca.y / ca.w * 0.5f) * (float)r->h;
    float x1 = (cb.x / cb.w * 0.5f + 0.5f) * (float)r->w, y1 = (0.5f - cb.y / cb.w * 0.5f) * (float)r->h;
    int steps = (int)fmaxf(fabsf(x1 - x0), fabsf(y1 - y0)) + 1;
    if (steps > 4096)
        steps = 4096;
    for (int i = 0; i <= steps; i++) {
        float t = (float)i / (float)steps;
        int x = (int)(x0 + (x1 - x0) * t), y = (int)(y0 + (y1 - y0) * t);
        if (x >= 0 && y >= 0 && x < r->w && y < r->h)
            wr32(r->rgba + 4 * ((size_t)y * (size_t)r->w + (size_t)x), rgba);
    }
}

void mk_raster_draw(mk_raster *r, const mk_drawlist *d, const mk_texset *ts, const mat4 *proj)
{
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < d->npoly; i++) {
            const mk_poly *p = &d->polys[i];
            int mode = (p->polyAttr >> 4) & 3;
            if (mode == 3)
                continue;   /* shadow volume polygons */
            drawctx dc = {r, NULL, p->texParam, p->polyAttr, 0, pass};
            if (((p->texParam >> 26) & 7) && p->tex >= 0)
                dc.tc = tex_get(r, ts, p->tex, p->pal);
            cvtx v[3];
            int texgen = (p->texParam >> 30) & 3;
            for (int k = 0; k < 3; k++) {
                to_clip(proj, p->v[k].pos, &v[k]);
                float lit = 1;
                memcpy(v[k].c, p->v[k].col, sizeof v[k].c);
                if (r->nolight && p->v[k].has_nrm)
                    v[k].c[0] = v[k].c[1] = v[k].c[2] = lit;
                if (((p->polyAttr >> 16) & 31) == 0)
                    v[k].c[3] = 1;
                v[k].uv[0] = p->v[k].uv[0];
                v[k].uv[1] = p->v[k].uv[1];
                if (texgen == 2 && dc.tc && p->v[k].has_nrm) {
                    /* sphere-ish env map from the view-space normal */
                    v[k].uv[0] = (p->v[k].nrm[0] * 0.5f + 0.5f) * (float)dc.tc->w;
                    v[k].uv[1] = (0.5f - p->v[k].nrm[1] * 0.5f) * (float)dc.tc->h;
                }
            }
            if (r->wire || ((p->polyAttr >> 16) & 31) == 0) {
                if (pass)
                    continue;
                u32 col = 0xFF000000u | (u32)(v[0].c[2] * 255) << 16 | (u32)(v[0].c[1] * 255) << 8 |
                          (u32)(v[0].c[0] * 255);
                if (r->wire)
                    col = 0xFFE0E0E0u;
                for (int k = 0; k < 3; k++)
                    mk_raster_line(r, proj, p->v[k].pos, p->v[(k + 1) % 3].pos, col);
                continue;
            }
            clip_draw(&dc, v, 3);
        }
}

void mk_fit_camera(const mk_drawlist *d, float yaw, float pitch, float zoom, float aspect,
                   mat4 *view, mat4 *proj, float center[3], float *radius)
{
    float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
    int any = 0;
    for (int i = 0; i < d->npoly; i++)
        for (int k = 0; k < 3; k++)
            for (int a = 0; a < 3; a++) {
                float v = d->polys[i].v[k].pos[a];
                lo[a] = fminf(lo[a], v);
                hi[a] = fmaxf(hi[a], v);
                any = 1;
            }
    if (!any)
        for (int a = 0; a < 3; a++)
            lo[a] = -1, hi[a] = 1;
    float c[3], rad = 0;
    for (int a = 0; a < 3; a++) {
        c[a] = (lo[a] + hi[a]) / 2;
        rad += (hi[a] - lo[a]) * (hi[a] - lo[a]) / 4;
    }
    rad = sqrtf(rad);
    if (rad < 1e-3f)
        rad = 1;
    if (center)
        memcpy(center, c, sizeof c);
    if (radius)
        *radius = rad;
    float fov = 0.6f;
    float dist = rad / sinf(fov / 2) * zoom;
    float eye[3] = {c[0] + dist * cosf(pitch) * sinf(yaw), c[1] + dist * sinf(pitch),
                    c[2] + dist * cosf(pitch) * cosf(yaw)};
    float up[3] = {0, 1, 0};
    m4_lookat(view, eye, c, up);
    float zn = dist - rad * 1.5f;
    if (zn < dist * 0.01f)
        zn = dist * 0.01f;
    m4_perspective(proj, fov, aspect, zn, dist + rad * 2);
}
