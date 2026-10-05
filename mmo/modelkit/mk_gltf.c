/* mk_gltf.c -- G3D model + animations to glTF 2.0 (.gltf + .bin, or .glb).
 *
 * The geometry is whatever mk_render_model draws at the rest pose, so the
 * export can never disagree with the viewer. Each vertex's matrix provenance
 * becomes its joints and weights:
 *
 *   DS:   v = sum_i w_i * World_i(t) * off_i * v_file
 *   glTF: v = sum_i w_i * World_i(t) * IBM_i * v_rest
 *
 * IBM_i is the node's envelope inverse-bind matrix when the model mixes it
 * (so envelope vertices keep their file coordinates exactly) and the inverse
 * of its rest world otherwise; v_rest = sum_i w_i * IBM_i^-1 * off_i * v_file.
 *
 * Node locals per frame are recovered from the worlds the SBC produced
 * (inverse(parent world) * world), which carries Maya segment-scale and any
 * other scaling rule through unchanged. Texture SRT and material colour
 * animations go out through KHR_animation_pointer, visibility through
 * KHR_node_visibility, texture patterns as extras. Every Nitro material field
 * also rides in extras so `modelkit import` can rebuild the material exactly.
 */

#include "mk.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------ SBC parents */
int mk_sbc_parents(const mk_model *m, int *parent, int *billboard)
{
    return mk_sbc_scan(m, parent, billboard, NULL, NULL);
}

/* Parents, billboard modes, and which nodes inherit a billboarded parent's
 * matrix: their NODEDESC ran (without a restore) while the current matrix
 * was that parent's camera-facing one. */
int mk_sbc_scan(const mk_model *m, int *parent, int *billboard, int *inherit, int *ssc)
{
    for (int i = 0; i < m->numNode; i++) {
        parent[i] = -1;
        if (ssc)
            ssc[i] = 0;
        if (billboard)
            billboard[i] = 0;
        if (inherit)
            inherit[i] = 0;
    }
    const u8 *c = m->sbc, *end = m->sbc + m->sbcLen;
    int curBB = -1;
    while (c < end) {
        int cmd = *c & 0x1F, opt = *c & 0xE0, len;
        switch (cmd) {
        case 0x00: len = 1; break;
        case 0x01: return 0;
        case 0x02: len = 3; break;
        case 0x03: len = 2; curBB = -1; break;
        case 0x04: case 0x05: len = 2; break;
        case 0x06:
            len = 4 + (opt == 0x20 || opt == 0x60) + (opt == 0x40 || opt == 0x60);
            if (c + 3 < end && c[1] < m->numNode) {
                if (c[2] != c[1])
                    parent[c[1]] = c[2] < m->numNode ? c[2] : -1;
                if (inherit && !(opt & 0x40) && curBB >= 0 && curBB == c[2] && c[2] != c[1])
                    inherit[c[1]] = 1;
                /* Maya segment scale compensate applies to this joint */
                if (ssc && m->scalingRule == 1 && (c[3] & 1) && c[2] != c[1])
                    ssc[c[1]] = 1;
            }
            curBB = -1;
            break;
        case 0x07: case 0x08:
            len = 2 + (opt == 0x40 || opt == 0x60) + (opt == 0x20 || opt == 0x60);
            if (c + 1 < end && c[1] < m->numNode) {
                if (billboard)
                    billboard[c[1]] = cmd == 0x07 ? 1 : 2;
                curBB = c[1];
            }
            break;
        case 0x09: len = c + 2 < end ? 3 + 3 * c[2] : 3; curBB = -1; break;
        case 0x0A: len = 9; break;
        case 0x0B: len = 1; break;
        case 0x0C: case 0x0D: len = 3; break;
        default: return -1;
        }
        c += len;
    }
    return 0;
}

/* ------------------------------------------------------------ JSON out */
typedef struct {
    mk_buf j;      /* JSON text */
    mk_buf bin;    /* binary payload */
    int nviews, nacc;
    mk_buf views, accs;
} gl;

static void jsonstr(mk_buf *b, const char *s)
{
    buf_u8(b, '"');
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\')
            buf_printf(b, "\\%c", c);
        else if (c < 32)
            buf_printf(b, "\\u%04x", c);
        else
            buf_u8(b, c);
    }
    buf_u8(b, '"');
}

static int add_view(gl *g, const void *d, size_t n, int target)
{
    buf_align(&g->bin, 4);
    size_t off = g->bin.n;
    buf_put(&g->bin, d, n);
    if (g->nviews)
        buf_u8(&g->views, ',');
    buf_printf(&g->views, "{\"buffer\":0,\"byteOffset\":%lu,\"byteLength\":%lu", (unsigned long)off, (unsigned long)n);
    if (target)
        buf_printf(&g->views, ",\"target\":%d", target);
    buf_u8(&g->views, '}');
    return g->nviews++;
}

/* type: 1=SCALAR 2=VEC2 3=VEC3 4=VEC4 16=MAT4 */
static int add_acc(gl *g, const void *d, int count, int comp, int ctype, int target, int minmax,
                   int normalized)
{
    static const char *const tn[] = {"", "SCALAR", "VEC2", "VEC3", "VEC4"};
    int csize = ctype == 5126 || ctype == 5125 ? 4 : ctype == 5123 || ctype == 5122 ? 2 : 1;
    int v = add_view(g, d, (size_t)count * (size_t)comp * (size_t)csize, target);
    if (g->nacc)
        buf_u8(&g->accs, ',');
    buf_printf(&g->accs, "{\"bufferView\":%d,\"componentType\":%d,\"count\":%d,\"type\":\"%s\"", v,
               ctype, count, comp == 16 ? "MAT4" : tn[comp]);
    if (normalized)
        buf_printf(&g->accs, ",\"normalized\":true");
    if (minmax && ctype == 5126 && count > 0) {
        const float *f = d;
        float lo[16], hi[16];
        for (int k = 0; k < comp; k++)
            lo[k] = hi[k] = f[k];
        for (int i = 1; i < count; i++)
            for (int k = 0; k < comp; k++) {
                float x = f[i * comp + k];
                if (x < lo[k]) lo[k] = x;
                if (x > hi[k]) hi[k] = x;
            }
        buf_printf(&g->accs, ",\"min\":[");
        for (int k = 0; k < comp; k++)
            buf_printf(&g->accs, "%s%.9g", k ? "," : "", lo[k]);
        buf_printf(&g->accs, "],\"max\":[");
        for (int k = 0; k < comp; k++)
            buf_printf(&g->accs, "%s%.9g", k ? "," : "", hi[k]);
        buf_printf(&g->accs, "]");
    }
    buf_u8(&g->accs, '}');
    return g->nacc++;
}

/* ------------------------------------------------------------ helpers */
/* 2x3 texel-space texture matrix -> KHR_texture_transform in UV space */
static int texmtx_to_khr(const float *tm, float W, float H, float off[2], float *rot, float sc[2])
{
    if (W <= 0 || H <= 0)
        return 0;
    float a = tm[0], b = tm[1] * H / W, tx = tm[2] / W;
    float c = tm[3] * W / H, d = tm[4], ty = tm[5] / H;
    if (fabsf(a - 1) < 1e-6f && fabsf(b) < 1e-6f && fabsf(c) < 1e-6f && fabsf(d - 1) < 1e-6f &&
        fabsf(tx) < 1e-6f && fabsf(ty) < 1e-6f)
        return 0;
    /* glTF: uv' = T * R * S * uv with R = [cos sin; -sin cos] */
    float sx = sqrtf(a * a + c * c);
    float r = atan2f(-c, a);
    float cr = cosf(r), sr = sinf(r);
    float sy = fabsf(cr) > fabsf(sr) ? d / cr : b / sr;
    off[0] = tx;
    off[1] = ty;
    *rot = r;
    sc[0] = sx;
    sc[1] = sy;
    return 1;
}

typedef struct {
    float p[3], n[3], uv[2], c[4];
    u16 j[4];
    float w[4];
    float zn;      /* 1: the DS normal was (0,0,0); glTF gets a stand-in */
} xvtx;

typedef struct {
    int group;     /* vis node */
    int zeroN;     /* triangles whose NORMAL was (0,0,0): lit black on the DS */
    int mat;
    int nv, cap;
    xvtx *v;
    int ni, icap;
    u32 *idx;
    int has_nrm, has_col, has_uv;
    int ncolLast;        /* vertices whose COLOR came after their NORMAL */
} prim;

/* ------------------------------------------------------------ export */
typedef struct {
    int tex, pal;
    int image;
    int wrapS, wrapT;
} texuse;

static int frame_count(const mk_anim *a) { return a->numFrame > 0 ? a->numFrame : 1; }

int mk_export_gltf(const mk_export_opts *o, const char *path, char *err, size_t ec)
{
    const mk_model *m = &o->mdlFile->models[o->model];
    const mk_texset *ts = o->tex;
    int nn = m->numNode;
    int *parent = mk_alloc(sizeof(int) * (size_t)(nn + 1));
    int *bbmode = mk_alloc(sizeof(int) * (size_t)(nn + 1));
    int *bbinh = mk_alloc(sizeof(int) * (size_t)(nn + 1));
    int *ssc = mk_alloc(sizeof(int) * (size_t)(nn + 1));
    if (mk_sbc_scan(m, parent, bbmode, bbinh, ssc)) {
        snprintf(err, ec, "unknown SBC opcode in %s", m->name.s);
        free(parent);
        return -1;
    }

    /* rest pose */
    mk_scene sc;
    mk_scene_init(&sc, m, ts);
    sc.drawHidden = 1;   /* what an animation may reveal is geometry too */
    mk_drawlist rest;
    mk_render_model(&sc, &rest);

    /* which nodes envelope (NODEMIX) uses */
    u8 *evpUsed = mk_alloc((size_t)nn + 1);
    for (int i = 0; i < rest.nprov; i++)
        if (rest.provs[i].n > 1)
            for (int k = 0; k < rest.provs[i].n; k++)
                if (rest.provs[i].node[k] >= 0)
                    evpUsed[rest.provs[i].node[k]] = 1;
    /* inverse bind per node; joint nn is the model root */
    mat4 *ibm = mk_alloc(sizeof(mat4) * (size_t)(nn + 1)), *ibmInv = mk_alloc(sizeof(mat4) * (size_t)(nn + 1));
    for (int i = 0; i < nn; i++) {
        if (evpUsed[i] && m->nodes[i].has_evp)
            ibm[i] = m->nodes[i].invM;
        else if (bbmode[i]) {
            /* billboard geometry is in the space of the camera-facing matrix
             * (identity camera at rest) */
            mat4 bb;
            mk_billboard(&rest.world[i], bbmode[i] == 2, &bb);
            m4_invert(&ibm[i], &bb);
        } else
            m4_invert(&ibm[i], &rest.world[i]);
        ibm[i].m[3] = ibm[i].m[7] = ibm[i].m[11] = 0;
        ibm[i].m[15] = 1;
        m4_invert(&ibmInv[i], &ibm[i]);
    }
    m4_identity(&ibm[nn]);
    m4_identity(&ibmInv[nn]);

    /* textures used */
    texuse *tu = NULL;
    int ntu = 0;
    /* primitives grouped by (vis node, material) */
    prim *pr = NULL;
    int npr = 0;
    int skinned = 1;   /* always: mesh holders stay out of the node tree on import */
    for (int i = 0; i < rest.npoly; i++) {
        const mk_poly *p = &rest.polys[i];
        int zn = 1;
        for (int k = 0; k < 3; k++)
            if (!p->v[k].has_nrm || p->v[k].fnrm[0] != 0 || p->v[k].fnrm[1] != 0 || p->v[k].fnrm[2] != 0)
                zn = 0;
        int pi = -1;
        for (int k = 0; k < npr; k++)
            if (pr[k].group == p->node && pr[k].mat == p->mat && pr[k].zeroN == zn)
                pi = k;
        if (pi < 0) {
            pr = mk_grow(pr, sizeof(prim) * (size_t)(npr + 1));
            memset(&pr[npr], 0, sizeof(prim));
            pr[npr].group = p->node;
            pr[npr].mat = p->mat;
            pr[npr].zeroN = zn;
            pi = npr++;
        }
        prim *P = &pr[pi];
        /* UVs are normalized by the texture's size; with no texture set at
         * hand the material's own record of it serves */
        float W = 1, H = 1;
        if (p->tex >= 0 && ts) {
            W = (float)ts->tex[p->tex].w;
            H = (float)ts->tex[p->tex].h;
        } else if (p->mat >= 0 && m->mats[p->mat].origW && m->mats[p->mat].origH) {
            W = (float)m->mats[p->mat].origW;
            H = (float)m->mats[p->mat].origH;
        }
        for (int k = 0; k < 3; k++) {
            const mk_vtx *v = &p->v[k];
            const mk_prov *pv = &rest.provs[v->prov];
            xvtx x;
            memset(&x, 0, sizeof x);
            float wsum = 0;
            for (int q = 0; q < pv->n && q < 4; q++) {
                int jn = pv->node[q] < 0 ? nn : pv->node[q];
                mat4 t;
                m4_mul(&t, &ibmInv[jn], &pv->off[q]);
                float pp[3], np[3];
                m4_xform(&t, v->fpos, pp);
                m4_xform_dir(&t, v->fnrm, np);
                for (int a = 0; a < 3; a++) {
                    x.p[a] += pv->w[q] * pp[a];
                    x.n[a] += pv->w[q] * np[a];
                }
                /* merge duplicate joints */
                int slot = -1;
                for (int s = 0; s < 4; s++)
                    if (x.w[s] > 0 && x.j[s] == jn)
                        slot = s;
                if (slot < 0)
                    for (int s = 0; s < 4; s++)
                        if (x.w[s] == 0) {
                            slot = s;
                            break;
                        }
                if (slot >= 0) {
                    x.j[slot] = (u16)jn;
                    x.w[slot] += pv->w[q];
                }
                wsum += pv->w[q];
            }
            if (wsum > 0)
                for (int a = 0; a < 3; a++)
                    x.p[a] /= wsum;
            for (int s = 0; s < 4; s++)
                x.w[s] = wsum > 0 ? x.w[s] / wsum : (s == 0);
            if (!skinned)
                memcpy(x.p, v->pos, sizeof x.p);
            float nl = sqrtf(x.n[0] * x.n[0] + x.n[1] * x.n[1] + x.n[2] * x.n[2]);
            if (v->has_nrm && nl == 0 && !P->zeroN)
                x.zn = 1;
            if (v->has_nrm && nl > 0 && !P->zeroN) {
                for (int a = 0; a < 3; a++)
                    x.n[a] /= nl;
                P->has_nrm = 1;
            } else
                memset(x.n, 0, sizeof x.n);
            P->ncolLast += v->col_last;
            if (v->has_uv) {
                x.uv[0] = v->fuv[0] / W;
                x.uv[1] = v->fuv[1] / H;
                P->has_uv = 1;
            }
            memcpy(x.c, v->fcol, sizeof v->fcol);
            x.c[3] = 1;
            /* dedupe against the recent vertices: strips share neighbours */
            int found = -1;
            for (int s = P->nv - 1; s >= 0 && s >= P->nv - 64; s--)
                if (!memcmp(&P->v[s], &x, sizeof x)) {
                    found = s;
                    break;
                }
            if (found < 0) {
                if (P->nv == P->cap) {
                    P->cap = P->cap ? P->cap * 2 : 64;
                    P->v = mk_grow(P->v, sizeof(xvtx) * (size_t)P->cap);
                }
                P->v[P->nv] = x;
                found = P->nv++;
            }
            if (P->ni == P->icap) {
                P->icap = P->icap ? P->icap * 2 : 192;
                P->idx = mk_grow(P->idx, sizeof(u32) * (size_t)P->icap);
            }
            P->idx[P->ni++] = (u32)found;
        }
    }
    /* vertex colours only where a shape sent COLOR commands */
    for (int k = 0; k < npr; k++) {
        prim *P = &pr[k];
        for (int i = 0; i < rest.npoly; i++)
            if (rest.polys[i].node == P->group && rest.polys[i].mat == P->mat &&
                rest.polys[i].shp >= 0 && (m->shps[rest.polys[i].shp].flag & 2))
                P->has_col = 1;
    }

    gl g;
    memset(&g, 0, sizeof g);
    mk_buf *j = &g.j;
    buf_printf(j, "{\"asset\":{\"version\":\"2.0\",\"generator\":\"modelkit\"}");
    buf_printf(j, ",\"extensionsUsed\":[\"KHR_texture_transform\",\"KHR_materials_unlit\","
                  "\"KHR_animation_pointer\",\"KHR_node_visibility\"]");

    /* nodes: 0 = model root, 1..nn = G3D nodes, then one mesh node per group */
    /* the model root is not a G3D node: named apart from them (tools such
     * as Blender make every joint name unique, and a G3D root often shares
     * the model's name), the model's own name kept in extras */
    buf_printf(j, ",\"nodes\":[{\"name\":");
    {
        char rn[64];
        snprintf(rn, sizeof rn, "%s (model)", m->name.s);
        jsonstr(j, rn);
    }
    buf_printf(j, ",\"children\":[");
    int first = 1;
    for (int i = 0; i < nn; i++)
        if (parent[i] < 0) {
            buf_printf(j, "%s%d", first ? "" : ",", i + 1);
            first = 0;
        }
    int *groups = mk_alloc(sizeof(int) * (size_t)(npr + 1));
    int ngroups = 0;
    for (int k = 0; k < npr; k++) {
        int seen = 0;
        for (int q = 0; q < ngroups; q++)
            if (groups[q] == pr[k].group)
                seen = 1;
        if (!seen)
            groups[ngroups++] = pr[k].group;
    }
    int ncomp0 = 0;
    for (int i = 0; i < nn; i++)
        ncomp0 += ssc[i] != 0;
    /* carrier joints: clips glTF tools do not keep (visibility, texture SRT,
     * material colour, texture pattern) ride on small animated joints of
     * their own, which any tool that keeps bones keeps */
    typedef struct { int kind, target; } carrier;
    carrier *car = NULL;
    int ncar = 0;
    for (int a = 0; a < o->nanim; a++) {
        const mk_anim *an = o->anims[a];
        if (an->kind == MK_ANM_JNT)
            continue;
        int cnt = an->kind == MK_ANM_VIS ? ngroups : m->numMat;
        for (int t = 0; t < cnt; t++) {
            if (an->kind == MK_ANM_VIS) {
                if (groups[t] < 0 || groups[t] >= an->numNode)
                    continue;
            } else if (mk_dict_find(&an->dict, m->mats[t].name.s) < 0)
                continue;
            int have = 0;
            for (int c = 0; c < ncar; c++)
                have |= car[c].kind == an->kind && car[c].target == t;
            if (!have) {
                car = mk_grow(car, sizeof(carrier) * (size_t)(ncar + 1));
                car[ncar].kind = an->kind;
                car[ncar].target = t;
                ncar++;
            }
        }
    }
    int carBase = nn + 1 + ngroups + ncomp0;
    for (int c = 0; c < ncar; c++)
        buf_printf(j, "%s%d", first ? "" : ",", carBase + c), first = 0;
    buf_printf(j, "],\"extras\":{\"nitro\":{\"scalingRule\":%d,\"texMtxMode\":%d,\"posScale\":%.9g,"
                  "\"model\":", m->scalingRule, m->texMtxMode, m->posScale);
    jsonstr(j, m->name.s);
    if (o->nanim) {
        /* every clip's kinds, frame counts and flags, where tools that drop
         * animation extras (Blender does) still keep them: name -> kind ->
         * [frames, flag] */
        buf_printf(j, ",\"clips\":{");
        int cf = 1;
        for (int a = 0; a < o->nanim; a++) {
            int dup = 0;
            for (int b = 0; b < a; b++)
                dup |= !strcmp(o->anims[b]->name.s, o->anims[a]->name.s);
            if (dup)
                continue;
            buf_printf(j, "%s", cf ? "" : ",");
            cf = 0;
            jsonstr(j, o->anims[a]->name.s);
            buf_printf(j, ":{");
            int kf = 1;
            for (int b = a; b < o->nanim; b++)
                if (!strcmp(o->anims[b]->name.s, o->anims[a]->name.s)) {
                    buf_printf(j, "%s\"%s\":[%d,%u]", kf ? "" : ",", mk_anm_kind_names[o->anims[b]->kind],
                               o->anims[b]->numFrame, o->anims[b]->flag);
                    kf = 0;
                }
            buf_u8(j, '}');
        }
        buf_u8(j, '}');
    }
    buf_printf(j, "}}}");
    /* Maya segment scale: a joint's matrix is T * S_parent^-1 * R * S, which
     * one TRS cannot hold when the parent scales unevenly. Such a joint gets
     * a compensation node above it (T and S_parent^-1) and keeps R and S. */
    int *compIdx = mk_alloc(sizeof(int) * (size_t)(nn + 1));
    int ncomp = 0;
    for (int i = 0; i < nn; i++)
        compIdx[i] = ssc[i] ? nn + 1 + ngroups + ncomp++ : -1;
#define CHILD_REF(c) (compIdx[c] >= 0 ? compIdx[c] : (c) + 1)
    for (int i = 0; i < nn; i++) {
        mat4 local = ssc[i] ? rest.sscRS[i] : rest.local[i];
        float t[3], q[4], s[3];
        m4_to_trs(&local, t, q, s);
        buf_printf(j, ",{\"name\":");
        jsonstr(j, m->nodes[i].name.s);
        buf_printf(j, ",\"translation\":[%.9g,%.9g,%.9g],\"rotation\":[%.9g,%.9g,%.9g,%.9g],"
                      "\"scale\":[%.9g,%.9g,%.9g]",
                   t[0], t[1], t[2], q[0], q[1], q[2], q[3], s[0], s[1], s[2]);
        first = 1;
        for (int c = 0; c < nn; c++)
            if (parent[c] == i) {
                buf_printf(j, "%s%d", first ? ",\"children\":[" : ",", CHILD_REF(c));
                first = 0;
            }
        if (!first)
            buf_u8(j, ']');
        const mk_node *nd = &m->nodes[i];
        buf_printf(j, ",\"extras\":{\"nitro\":{\"flag\":%u,\"visible\":%d", nd->flag,
                   rest.visible[i]);
        if (bbmode[i])
            buf_printf(j, ",\"billboard\":%d", bbmode[i]);
        if (bbinh[i])
            buf_printf(j, ",\"inheritBillboard\":1");
        if (nd->has_evp) {
            buf_printf(j, ",\"invBind\":[");
            for (int k = 0; k < 16; k++)
                buf_printf(j, "%s%.9g", k ? "," : "", nd->invM.m[k]);
            buf_u8(j, ']');
        }
        buf_printf(j, "}}}");
    }
    for (int q = 0; q < ngroups; q++) {
        int gidx = groups[q];
        buf_printf(j, ",{\"name\":");
        char nm[64];
        snprintf(nm, sizeof nm, "%s_mesh", gidx >= 0 && gidx < nn ? m->nodes[gidx].name.s : "model");
        jsonstr(j, nm);
        buf_printf(j, ",\"mesh\":%d", q);
        if (skinned)
            buf_printf(j, ",\"skin\":0");
        buf_printf(j, ",\"extensions\":{\"KHR_node_visibility\":{\"visible\":%s}}",
                   gidx >= 0 && gidx < nn && !rest.visible[gidx] ? "false" : "true");
        /* the draw group by index and by name: tools that reorder nodes
         * (Blender does) keep the name */
        buf_printf(j, ",\"extras\":{\"nitro\":{\"node\":%d,\"nodeName\":", gidx);
        jsonstr(j, gidx >= 0 && gidx < nn ? m->nodes[gidx].name.s : "");
        buf_printf(j, "}}}");
    }
    for (int i = 0; i < nn; i++) {
        if (compIdx[i] < 0)
            continue;
        float t[3], q[4], s[3];
        m4_to_trs(&rest.sscTC[i], t, q, s);
        char nm[64];
        snprintf(nm, sizeof nm, "%s_ssc", m->nodes[i].name.s);
        buf_printf(j, ",{\"name\":");
        jsonstr(j, nm);
        buf_printf(j, ",\"translation\":[%.9g,%.9g,%.9g],\"scale\":[%.9g,%.9g,%.9g],\"children\":[%d],"
                      "\"extras\":{\"nitro\":{\"segmentScaleFor\":%d}}}",
                   t[0], t[1], t[2], s[0], s[1], s[2], i + 1, i);
    }
    for (int c = 0; c < ncar; c++) {
        const char *tn = car[c].kind == MK_ANM_VIS ? m->nodes[groups[car[c].target]].name.s
                                                   : m->mats[car[c].target].name.s;
        char nm[64];
        snprintf(nm, sizeof nm, "%s_%s", tn, mk_anm_kind_names[car[c].kind]);
        buf_printf(j, ",{\"name\":");
        jsonstr(j, nm);
        buf_printf(j, ",\"extras\":{\"nitro\":{\"carrier\":\"%s\",\"target\":",
                   mk_anm_kind_names[car[c].kind]);
        jsonstr(j, tn);
        if (car[c].kind == MK_ANM_PAT && ts) {
            /* the clip stores indices into these */
            buf_printf(j, ",\"textures\":[");
            for (int k = 0; k < ts->ntex; k++) {
                buf_printf(j, "%s", k ? "," : "");
                jsonstr(j, ts->tex[k].name.s);
            }
            buf_printf(j, "],\"palettes\":[");
            for (int k = 0; k < ts->npal; k++) {
                buf_printf(j, "%s", k ? "," : "");
                jsonstr(j, ts->pal[k].name.s);
            }
            buf_u8(j, ']');
        }
        buf_printf(j, "}}}");
    }
    buf_u8(j, ']');
    /* skinned mesh nodes sit at the scene root (their parents would not move them) */
    buf_printf(j, ",\"scene\":0,\"scenes\":[{\"nodes\":[0");
    for (int q = 0; q < ngroups; q++)
        buf_printf(j, ",%d", nn + 1 + q);
    buf_printf(j, "]}]");

    /* skin */
    if (skinned) {
        float *ib = mk_alloc(sizeof(float) * 16 * (size_t)(nn + 1 + ncar));
        for (int i = 0; i <= nn; i++)
            memcpy(ib + 16 * i, ibm[i].m, sizeof(float) * 16);
        for (int c = 0; c < ncar; c++) {
            mat4 id;
            m4_identity(&id);
            memcpy(ib + 16 * (nn + 1 + c), id.m, sizeof(float) * 16);
        }
        int acc = add_acc(&g, ib, nn + 1 + ncar, 16, 5126, 0, 0, 0);
        free(ib);
        buf_printf(j, ",\"skins\":[{\"inverseBindMatrices\":%d,\"skeleton\":0,\"joints\":[", acc);
        for (int i = 0; i < nn; i++)
            buf_printf(j, "%d,", i + 1);
        buf_printf(j, "0");
        for (int c = 0; c < ncar; c++)
            buf_printf(j, ",%d", carBase + c);
        buf_printf(j, "]}]");
    }

    /* textures: one image per (texture, palette) pair a material draws */
    for (int i = 0; i < m->numMat; i++) {
        const mk_mat *mt = &rest.matState[i];
        if (mt->tex < 0 || !ts)
            continue;
        int have = 0;
        for (int k = 0; k < ntu; k++)
            if (tu[k].tex == mt->tex && tu[k].pal == mt->pal)
                have = 1;
        if (!have) {
            tu = mk_grow(tu, sizeof(texuse) * (size_t)(ntu + 1));
            tu[ntu].tex = mt->tex;
            tu[ntu].pal = mt->pal;
            u32 tp = mt->texImageParam;
            tu[ntu].wrapS = !(tp & 0x10000) ? 33071 : (tp & 0x40000) ? 33648 : 10497;
            tu[ntu].wrapT = !(tp & 0x20000) ? 33071 : (tp & 0x80000) ? 33648 : 10497;
            ntu++;
        }
    }
    /* texture-pattern frames name further textures: carry them too */
    for (int a = 0; a < o->nanim; a++) {
        const mk_anim *an = o->anims[a];
        if (an->kind != MK_ANM_PAT || !ts)
            continue;
        int numTex = an->base[6];
        u16 ofsTexName = rd16(an->base + 8);
        int numPal = an->base[7];
        u16 ofsPalName = rd16(an->base + 10);
        for (int t = 0; t < numTex; t++) {
            if (ofsTexName + 16 * (size_t)(t + 1) > an->avail)
                break;
            mk_name tn;
            mk_name_read(&tn, an->base + ofsTexName + 16 * t);
            int ti = -1, pi = -1;
            for (int k = 0; k < ts->ntex; k++)
                if (!strcmp(ts->tex[k].name.s, tn.s))
                    ti = k;
            if (ti < 0)
                continue;
            if (numPal > 0 && (size_t)ofsPalName + 16 <= an->avail) {
                mk_name pn;
                mk_name_read(&pn, an->base + ofsPalName + 16 * (t < numPal ? t : 0));
                for (int k = 0; k < ts->npal; k++)
                    if (!strcmp(ts->pal[k].name.s, pn.s))
                        pi = k;
            }
            int have = 0;
            for (int k = 0; k < ntu; k++)
                if (tu[k].tex == ti && (tu[k].pal == pi || pi < 0))
                    have = 1;
            if (!have) {
                tu = mk_grow(tu, sizeof(texuse) * (size_t)(ntu + 1));
                tu[ntu].tex = ti;
                tu[ntu].pal = pi;
                tu[ntu].wrapS = tu[ntu].wrapT = 10497;
                ntu++;
            }
        }
    }
    if (ntu) {
        buf_printf(j, ",\"images\":[");
        for (int k = 0; k < ntu; k++) {
            const mk_tex *t = &ts->tex[tu[k].tex];
            u8 *px = mk_tex_decode(t, tu[k].pal >= 0 ? &ts->pal[tu[k].pal] : NULL);
            mk_buf png = {0};
            mk_png_encode(&png, px, t->w, t->h);
            free(px);
            int v = add_view(&g, png.p, png.n, 0);
            buf_free(&png);
            buf_printf(j, "%s{\"name\":", k ? "," : "");
            jsonstr(j, t->name.s);
            buf_printf(j, ",\"mimeType\":\"image/png\",\"bufferView\":%d,\"extras\":{\"nitro\":{"
                          "\"format\":\"%s\",\"color0\":%d,\"palette\":",
                       v, mk_texfmt_names[t->fmt], t->color0);
            jsonstr(j, tu[k].pal >= 0 ? ts->pal[tu[k].pal].name.s : "");
            buf_printf(j, ",\"param\":%u,\"extra\":%u}}}", t->param, t->extra);
        }
        buf_printf(j, "],\"samplers\":[");
        for (int k = 0; k < ntu; k++)
            buf_printf(j, "%s{\"magFilter\":9728,\"minFilter\":9728,\"wrapS\":%d,\"wrapT\":%d}",
                       k ? "," : "", tu[k].wrapS, tu[k].wrapT);
        buf_printf(j, "],\"textures\":[");
        for (int k = 0; k < ntu; k++)
            buf_printf(j, "%s{\"source\":%d,\"sampler\":%d}", k ? "," : "", k, k);
        buf_u8(j, ']');
    }

    /* materials */
    int *matTexInfo = mk_alloc(sizeof(int) * (size_t)(m->numMat + 1));
    buf_printf(j, ",\"materials\":[");
    for (int i = 0; i < m->numMat; i++) {
        const mk_mat *mt = &rest.matState[i];
        const mk_mat *base = &m->mats[i];
        float dif[3], emi[3];
        u16 d = (u16)(mt->diffAmb & 0x7FFF), e = (u16)((mt->specEmi >> 16) & 0x7FFF);
        dif[0] = (float)(d & 31) / 31; dif[1] = (float)((d >> 5) & 31) / 31; dif[2] = (float)((d >> 10) & 31) / 31;
        emi[0] = (float)(e & 31) / 31; emi[1] = (float)((e >> 5) & 31) / 31; emi[2] = (float)((e >> 10) & 31) / 31;
        int lit = (mt->polyAttr & 15) != 0;
        int alpha = (int)((mt->polyAttr >> 16) & 31);
        if (!(mt->polyAttrMask & 0x1F0000u))
            alpha = 31;
        int ti = -1;
        for (int k = 0; k < ntu; k++)
            if (tu[k].tex == mt->tex && tu[k].pal == mt->pal)
                ti = k;
        matTexInfo[i] = ti;
        int fmt = ti >= 0 ? ts->tex[mt->tex].fmt : 0;
        int blend = alpha < 31 || fmt == MK_TEXFMT_A3I5 || fmt == MK_TEXFMT_A5I3;
        int mask = !blend && ti >= 0 && (ts->tex[mt->tex].color0 || fmt == MK_TEXFMT_COMP4x4 ||
                                         fmt == MK_TEXFMT_DIRECT);
        buf_printf(j, "%s{\"name\":", i ? "," : "");
        jsonstr(j, mt->name.s);
        float bc[3];
        for (int k = 0; k < 3; k++)
            bc[k] = lit ? dif[k] : 1;
        buf_printf(j, ",\"pbrMetallicRoughness\":{\"baseColorFactor\":[%.6g,%.6g,%.6g,%.6g],"
                      "\"metallicFactor\":0,\"roughnessFactor\":1",
                   bc[0], bc[1], bc[2], alpha / 31.0);
        if (ti >= 0) {
            buf_printf(j, ",\"baseColorTexture\":{\"index\":%d", ti);
            float off[2], rot, scl[2];
            float tm[6];
            int has = 0;
            if (mt->flag & 1) {
                /* the matrix the rest-pose polygons carried */
                for (int p = 0; p < rest.npoly; p++)
                    if (rest.polys[p].mat == i) {
                        memcpy(tm, rest.polys[p].texMtx, sizeof tm);
                        has = texmtx_to_khr(tm, (float)ts->tex[mt->tex].w, (float)ts->tex[mt->tex].h,
                                            off, &rot, scl);
                        break;
                    }
            }
            int animated = 0;
            for (int a = 0; a < o->nanim; a++)
                if (o->anims[a]->kind == MK_ANM_SRT && mk_dict_find(&o->anims[a]->dict, mt->name.s) >= 0)
                    animated = 1;
            if (has || animated) {
                if (!has) {
                    off[0] = off[1] = 0;
                    rot = 0;
                    scl[0] = scl[1] = 1;
                }
                buf_printf(j, ",\"extensions\":{\"KHR_texture_transform\":{\"offset\":[%.9g,%.9g],"
                              "\"rotation\":%.9g,\"scale\":[%.9g,%.9g]}}",
                           off[0], off[1], rot, scl[0], scl[1]);
            }
            buf_u8(j, '}');
        }
        buf_u8(j, '}');
        if (lit && (emi[0] > 0 || emi[1] > 0 || emi[2] > 0))
            buf_printf(j, ",\"emissiveFactor\":[%.6g,%.6g,%.6g]", emi[0], emi[1], emi[2]);
        if (blend)
            buf_printf(j, ",\"alphaMode\":\"BLEND\"");
        else if (mask)
            buf_printf(j, ",\"alphaMode\":\"MASK\",\"alphaCutoff\":0.5");
        if ((mt->polyAttr & 0xC0) == 0xC0)
            buf_printf(j, ",\"doubleSided\":true");
        if (!lit)
            buf_printf(j, ",\"extensions\":{\"KHR_materials_unlit\":{}}");
        buf_printf(j, ",\"extras\":{\"nitro\":{\"diffAmb\":%u,\"specEmi\":%u,\"polyAttr\":%u,"
                      "\"polyAttrMask\":%u,\"texImageParam\":%u,\"texImageParamMask\":%u,"
                      "\"texPlttBase\":%u,\"flag\":%u,\"origW\":%u,\"origH\":%u,"
                      "\"magW\":%.9g,\"magH\":%.9g,\"scaleS\":%.9g,\"scaleT\":%.9g,"
                      "\"sinR\":%.9g,\"cosR\":%.9g,\"transS\":%.9g,\"transT\":%.9g,\"texture\":",
                   base->diffAmb, base->specEmi, base->polyAttr, base->polyAttrMask,
                   base->texImageParam, base->texImageParamMask, base->texPlttBase, base->flag,
                   base->origW, base->origH, base->magW, base->magH, base->scaleS, base->scaleT,
                   base->sinR, base->cosR, base->transS, base->transT);
        jsonstr(j, base->texName.s);
        buf_printf(j, ",\"palette\":");
        jsonstr(j, base->palName.s);
        buf_printf(j, "}}}");
    }
    buf_u8(j, ']');

    /* meshes: one per vis group */
    buf_printf(j, ",\"meshes\":[");
    for (int q = 0; q < ngroups; q++) {
        buf_printf(j, "%s{\"name\":", q ? "," : "");
        int gi = groups[q];
        jsonstr(j, gi >= 0 && gi < nn ? m->nodes[gi].name.s : "model");
        buf_printf(j, ",\"primitives\":[");
        int pf = 1;
        for (int k = 0; k < npr; k++) {
            prim *P = &pr[k];
            if (P->group != gi)
                continue;
            float *pos = mk_alloc(sizeof(float) * 3 * (size_t)P->nv);
            float *nrm = mk_alloc(sizeof(float) * 3 * (size_t)P->nv);
            float *uv = mk_alloc(sizeof(float) * 2 * (size_t)P->nv);
            float *col = mk_alloc(sizeof(float) * 4 * (size_t)P->nv);
            u16 *jt = mk_alloc(sizeof(u16) * 4 * (size_t)P->nv);
            float *wt = mk_alloc(sizeof(float) * 4 * (size_t)P->nv);
            for (int v = 0; v < P->nv; v++) {
                memcpy(pos + 3 * v, P->v[v].p, 12);
                memcpy(nrm + 3 * v, P->v[v].n, 12);
                if (P->has_nrm && nrm[3 * v] == 0 && nrm[3 * v + 1] == 0 && nrm[3 * v + 2] == 0)
                    nrm[3 * v + 1] = 1;
                memcpy(uv + 2 * v, P->v[v].uv, 8);
                memcpy(col + 4 * v, P->v[v].c, 16);
                memcpy(jt + 4 * v, P->v[v].j, 8);
                memcpy(wt + 4 * v, P->v[v].w, 16);
            }
            buf_printf(j, "%s{\"attributes\":{\"POSITION\":%d", pf ? "" : ",",
                       add_acc(&g, pos, P->nv, 3, 5126, 34962, 1, 0));
            pf = 0;
            if (P->has_nrm)
                buf_printf(j, ",\"NORMAL\":%d", add_acc(&g, nrm, P->nv, 3, 5126, 34962, 0, 0));
            if (P->has_uv)
                buf_printf(j, ",\"TEXCOORD_0\":%d", add_acc(&g, uv, P->nv, 2, 5126, 34962, 0, 0));
            if (P->has_col)
                buf_printf(j, ",\"COLOR_0\":%d", add_acc(&g, col, P->nv, 4, 5126, 34962, 0, 0));
            int anyZn = 0;
            for (int v = 0; v < P->nv; v++)
                anyZn |= P->v[v].zn > 0;
            if (anyZn && P->has_nrm) {
                float *zn = mk_alloc(sizeof(float) * (size_t)P->nv);
                for (int v = 0; v < P->nv; v++)
                    zn[v] = P->v[v].zn;
                buf_printf(j, ",\"_ZERONORMAL\":%d", add_acc(&g, zn, P->nv, 1, 5126, 34962, 0, 0));
                free(zn);
            }
            if (skinned) {
                buf_printf(j, ",\"JOINTS_0\":%d", add_acc(&g, jt, P->nv, 4, 5123, 34962, 0, 0));
                buf_printf(j, ",\"WEIGHTS_0\":%d", add_acc(&g, wt, P->nv, 4, 5126, 34962, 0, 0));
            }
            buf_printf(j, "},\"indices\":%d,\"material\":%d",
                       add_acc(&g, P->idx, P->ni, 1, 5125, 34963, 0, 0), P->mat);
            /* the DS keeps whichever of NORMAL/COLOR came last */
            int cal = P->has_col && P->ncolLast * 2 > P->ni;
            if (cal || P->zeroN)
                buf_printf(j, ",\"extras\":{\"nitro\":{\"colorAfterNormal\":%d,\"zeroNormal\":%d}}",
                           cal, P->zeroN);
            buf_u8(j, '}');
            free(pos); free(nrm); free(uv); free(col); free(jt); free(wt);
        }
        buf_printf(j, "]}");
    }
    buf_u8(j, ']');

    /* animations */
    if (o->nanim) {
        buf_printf(j, ",\"animations\":[");
        int emitted = 0;
        for (int a = 0; a < o->nanim; a++) {
            /* clips sharing a name are one clip of several kinds (a model's
             * joint and material clips usually do): one glTF animation */
            int dup = 0;
            for (int b = 0; b < a; b++)
                dup |= !strcmp(o->anims[b]->name.s, o->anims[a]->name.s);
            if (dup)
                continue;
            mk_buf ch = {0}, sm = {0}, kx = {0}, rx = {0};
            int nch = 0;
            for (int b = a; b < o->nanim; b++) {
            if (strcmp(o->anims[b]->name.s, o->anims[a]->name.s))
                continue;
            const mk_anim *an = o->anims[b];
            int nf = frame_count(an);
            float *times = mk_alloc(sizeof(float) * (size_t)nf);
            for (int f = 0; f < nf; f++)
                times[f] = (float)f / o->fps;
            int tacc = add_acc(&g, times, nf, 1, 5126, 0, 1, 0);
            /* evaluate every frame once */
            mk_drawlist *fr = mk_alloc(sizeof(mk_drawlist) * (size_t)nf);
            float *frTm = mk_alloc(sizeof(float) * 6 * (size_t)nf * (size_t)(m->numMat + 1));
            for (int f = 0; f < nf; f++) {
                mk_scene s2;
                mk_scene_init(&s2, m, ts);
                s2.drawHidden = 1;
                s2.anm[an->kind] = an;
                s2.frame[an->kind] = (float)f;
                mk_render_model(&s2, &fr[f]);
                /* keep only what the channels read: each material's texture
                 * matrix, then free the polygons and their matrix provenance
                 * -- a long clip of a big model would otherwise hold
                 * gigabytes */
                for (int i = 0; i < m->numMat; i++) {
                    float *t = frTm + ((size_t)f * (size_t)m->numMat + (size_t)i) * 6;
                    t[0] = 1; t[1] = 0; t[2] = 0; t[3] = 0; t[4] = 1; t[5] = 0;
                    for (int p = 0; p < fr[f].npoly; p++)
                        if (fr[f].polys[p].mat == i) {
                            memcpy(t, fr[f].polys[p].texMtx, sizeof(float) * 6);
                            break;
                        }
                }
                free(fr[f].polys);
                free(fr[f].provs);
                fr[f].polys = NULL;
                fr[f].provs = NULL;
                fr[f].npoly = fr[f].nprov = 0;
            }
            if (an->kind == MK_ANM_JNT) {
                float *T = mk_alloc(sizeof(float) * 3 * (size_t)nf);
                float *R = mk_alloc(sizeof(float) * 4 * (size_t)nf);
                float *S = mk_alloc(sizeof(float) * 3 * (size_t)nf);
                for (int n = 0; n < nn; n++)
                    for (int part = 0; part < (ssc[n] ? 2 : 1); part++) {
                    /* part 0: the joint node; part 1: its compensation node */
                    int target = part ? compIdx[n] : n + 1;
                    float pq[4] = {0, 0, 0, 1};
                    for (int f = 0; f < nf; f++) {
                        mat4 local = !ssc[n] ? fr[f].local[n] : part ? fr[f].sscTC[n] : fr[f].sscRS[n];
                        m4_to_trs(&local, T + 3 * f, R + 4 * f, S + 3 * f);
                        /* keep the quaternion on one hemisphere for slerp */
                        float dq = pq[0] * R[4 * f] + pq[1] * R[4 * f + 1] + pq[2] * R[4 * f + 2] + pq[3] * R[4 * f + 3];
                        if (dq < 0)
                            for (int k = 0; k < 4; k++)
                                R[4 * f + k] = -R[4 * f + k];
                        memcpy(pq, R + 4 * f, sizeof pq);
                    }
                    const char *path[3] = {"translation", "rotation", "scale"};
                    float *arr[3] = {T, R, S};
                    int comp[3] = {3, 4, 3};
                    for (int c = 0; c < 3; c++) {
                        int varies = 0;
                        for (int f = 1; f < nf && !varies; f++)
                            for (int k = 0; k < comp[c]; k++)
                                if (fabsf(arr[c][f * comp[c] + k] - arr[c][k]) > 1e-5f)
                                    varies = 1;
                        /* a node the track touches keeps its channel even when
                         * constant, so the clip states its pose */
                        int touched = 0;
                        for (int di = 0; di < an->numNode; di++)
                            if (mk_anim_jnt_node(an, di) == n)
                                touched = 1;
                        /* or one held away from rest by its parent (segment scale) */
                        float rt[3], rq[4], rs[3];
                        mat4 rl = !ssc[n] ? rest.local[n] : part ? rest.sscTC[n] : rest.sscRS[n];
                        m4_to_trs(&rl, rt, rq, rs);
                        const float *rv = c == 0 ? rt : c == 1 ? rq : rs;
                        int moved = 0;
                        for (int k = 0; k < comp[c]; k++)
                            if (fabsf(fabsf(arr[c][k]) - fabsf(rv[k])) > 1e-5f ||
                                (c != 1 && fabsf(arr[c][k] - rv[k]) > 1e-5f))
                                moved = 1;
                        if (!varies && !touched && !moved)
                            continue;
                        int va = add_acc(&g, arr[c], nf, comp[c], 5126, 0, 0, 0);
                        buf_printf(&sm, "%s{\"input\":%d,\"output\":%d,\"interpolation\":\"LINEAR\"}",
                                   nch ? "," : "", tacc, va);
                        buf_printf(&ch, "%s{\"sampler\":%d,\"target\":{\"node\":%d,\"path\":\"%s\"}}",
                                   nch ? "," : "", nch, target, path[c]);
                        nch++;
                    }
                }
                free(T); free(R); free(S);
            } else if (an->kind == MK_ANM_VIS) {
                for (int q = 0; q < ngroups; q++) {
                    int gi = groups[q];
                    if (gi < 0 || gi >= an->numNode)
                        continue;
                    float *v = mk_alloc(sizeof(float) * (size_t)nf);
                    for (int f = 0; f < nf; f++)
                        v[f] = (float)fr[f].visible[gi];
                    /* KHR_animation_pointer: booleans step */
                    int va = add_acc(&g, v, nf, 1, 5126, 0, 0, 0);
                    free(v);
                    buf_printf(&sm, "%s{\"input\":%d,\"output\":%d,\"interpolation\":\"STEP\"}",
                               nch ? "," : "", tacc, va);
                    buf_printf(&ch, "%s{\"sampler\":%d,\"target\":{\"path\":\"pointer\",\"extensions\":"
                                    "{\"KHR_animation_pointer\":{\"pointer\":\"/nodes/%d/extensions/"
                                    "KHR_node_visibility/visible\"}}}}",
                               nch ? "," : "", nch, nn + 1 + q);
                    nch++;
                }
            } else {
                for (int i = 0; i < m->numMat; i++) {
                    if (mk_dict_find(&an->dict, m->mats[i].name.s) < 0)
                        continue;
                    if (an->kind == MK_ANM_SRT && matTexInfo[i] >= 0) {
                        float *off = mk_alloc(sizeof(float) * 2 * (size_t)nf);
                        float *rot = mk_alloc(sizeof(float) * (size_t)nf);
                        float *scl = mk_alloc(sizeof(float) * 2 * (size_t)nf);
                        const mk_tex *tx = &ts->tex[fr[0].matState[i].tex >= 0 ? fr[0].matState[i].tex : 0];
                        for (int f = 0; f < nf; f++) {
                            float tm[6] = {1, 0, 0, 0, 1, 0};
                            memcpy(tm, frTm + ((size_t)f * (size_t)m->numMat + (size_t)i) * 6, sizeof tm);
                            if (!texmtx_to_khr(tm, (float)tx->w, (float)tx->h, off + 2 * f, rot + f, scl + 2 * f)) {
                                off[2 * f] = off[2 * f + 1] = 0;
                                rot[f] = 0;
                                scl[2 * f] = scl[2 * f + 1] = 1;
                            }
                        }
                        const char *prop[3] = {"offset", "rotation", "scale"};
                        float *arr[3] = {off, rot, scl};
                        int comp[3] = {2, 1, 2};
                        for (int c = 0; c < 3; c++) {
                            int va = add_acc(&g, arr[c], nf, comp[c], 5126, 0, 0, 0);
                            buf_printf(&sm, "%s{\"input\":%d,\"output\":%d,\"interpolation\":\"STEP\"}",
                                       nch ? "," : "", tacc, va);
                            buf_printf(&ch, "%s{\"sampler\":%d,\"target\":{\"path\":\"pointer\",\"extensions\":"
                                            "{\"KHR_animation_pointer\":{\"pointer\":\"/materials/%d/"
                                            "pbrMetallicRoughness/baseColorTexture/extensions/"
                                            "KHR_texture_transform/%s\"}}}}",
                                       nch ? "," : "", nch, i, prop[c]);
                            nch++;
                        }
                        free(off); free(rot); free(scl);
                    } else if (an->kind == MK_ANM_MAT) {
                        float *bc = mk_alloc(sizeof(float) * 4 * (size_t)nf);
                        float *em = mk_alloc(sizeof(float) * 3 * (size_t)nf);
                        for (int f = 0; f < nf; f++) {
                            const mk_mat *st = &fr[f].matState[i];
                            u16 d = (u16)(st->diffAmb & 0x7FFF), e = (u16)((st->specEmi >> 16) & 0x7FFF);
                            int lit = (st->polyAttr & 15) != 0;
                            for (int k = 0; k < 3; k++) {
                                bc[4 * f + k] = lit ? (float)((d >> (5 * k)) & 31) / 31 : 1;
                                em[3 * f + k] = lit ? (float)((e >> (5 * k)) & 31) / 31 : 0;
                            }
                            bc[4 * f + 3] = (float)((st->polyAttr >> 16) & 31) / 31;
                        }
                        int va = add_acc(&g, bc, nf, 4, 5126, 0, 0, 0);
                        buf_printf(&sm, "%s{\"input\":%d,\"output\":%d,\"interpolation\":\"STEP\"}",
                                   nch ? "," : "", tacc, va);
                        buf_printf(&ch, "%s{\"sampler\":%d,\"target\":{\"path\":\"pointer\",\"extensions\":"
                                        "{\"KHR_animation_pointer\":{\"pointer\":\"/materials/%d/"
                                        "pbrMetallicRoughness/baseColorFactor\"}}}}",
                                   nch ? "," : "", nch, i);
                        nch++;
                        va = add_acc(&g, em, nf, 3, 5126, 0, 0, 0);
                        buf_printf(&sm, ",{\"input\":%d,\"output\":%d,\"interpolation\":\"STEP\"}", tacc, va);
                        buf_printf(&ch, ",{\"sampler\":%d,\"target\":{\"path\":\"pointer\",\"extensions\":"
                                        "{\"KHR_animation_pointer\":{\"pointer\":\"/materials/%d/"
                                        "emissiveFactor\"}}}}",
                                   nch, i);
                        nch++;
                        free(bc);
                        free(em);
                    }
                }
            }
            /* carrier channels: the clip's exact values, stepped per frame */
            for (int c = 0; c < ncar; c++) {
                if (car[c].kind != an->kind)
                    continue;
                float *T = mk_alloc(sizeof(float) * 3 * (size_t)nf), *Q = mk_alloc(sizeof(float) * 4 * (size_t)nf);
                float *Sx = mk_alloc(sizeof(float) * 3 * (size_t)nf);
                int any = 0;
                for (int f = 0; f < nf; f++) {
                    float *t = T + 3 * f, *q = Q + 4 * f, *s = Sx + 3 * f;
                    t[0] = t[1] = t[2] = 0;
                    q[0] = q[1] = q[2] = 0;
                    q[3] = 1;
                    s[0] = s[1] = s[2] = 1;
                    if (an->kind == MK_ANM_VIS) {
                        int v = 1;
                        if (mk_anim_vis(an, groups[car[c].target], f, &v))
                            any = 1;
                        s[0] = s[1] = s[2] = (float)v;
                        continue;
                    }
                    mk_mat_result r;
                    memset(&r, 0, sizeof r);
                    if (!mk_anim_mat(an, m->mats[car[c].target].name.s, f, &r))
                        continue;
                    any = 1;
                    if (an->kind == MK_ANM_SRT) {
                        t[0] = r.transS;
                        t[1] = r.transT;
                        float ang = atan2f(r.sinR, r.cosR) / 2;
                        q[2] = sinf(ang);
                        q[3] = cosf(ang);
                        s[0] = r.scaleS;
                        s[1] = r.scaleT;
                    } else if (an->kind == MK_ANM_MAT) {
                        t[0] = r.diff;
                        t[1] = r.amb;
                        t[2] = r.spec;
                        s[0] = r.emi;
                        s[1] = r.alpha;
                    } else if (an->kind == MK_ANM_PAT && ts) {
                        t[0] = t[1] = -1;
                        for (int k = 0; k < ts->ntex; k++)
                            if (!strcmp(ts->tex[k].name.s, r.texName.s))
                                t[0] = (float)k;
                        for (int k = 0; r.pat_has_pal && k < ts->npal; k++)
                            if (!strcmp(ts->pal[k].name.s, r.palName.s))
                                t[1] = (float)k;
                    }
                }
                if (any) {
                    float *arrs[3] = {T, Q, Sx};
                    static const char *const pth[3] = {"translation", "rotation", "scale"};
                    for (int k = 0; k < 3; k++) {
                        if (an->kind == MK_ANM_VIS && k != 2)
                            continue;
                        int va = add_acc(&g, arrs[k], nf, k == 1 ? 4 : 3, 5126, 0, 0, 0);
                        buf_printf(&sm, "%s{\"input\":%d,\"output\":%d,\"interpolation\":\"STEP\"}",
                                   nch ? "," : "", tacc, va);
                        buf_printf(&ch, "%s{\"sampler\":%d,\"target\":{\"node\":%d,\"path\":\"%s\"}}",
                                   nch ? "," : "", nch, carBase + c, pth[k]);
                        nch++;
                    }
                }
                free(T);
                free(Q);
                free(Sx);
            }
            buf_printf(&kx, "%s\"%s\":{\"frames\":%d,\"flag\":%u,\"fps\":%.6g", kx.n ? "," : "",
                       mk_anm_kind_names[an->kind], an->numFrame, an->flag, o->fps);
            if (an->kind == MK_ANM_SRT)
                buf_printf(&kx, ",\"texMtxMode\":%d", an->texMtxMode);
            buf_u8(&kx, '}');
            if (an->kind == MK_ANM_PAT) {
                /* per material: frame -> texture/palette name */
                buf_printf(&rx, ",\"pattern\":{");
                int pfirst = 1;
                for (int i = 0; i < m->numMat; i++) {
                    if (mk_dict_find(&an->dict, m->mats[i].name.s) < 0)
                        continue;
                    buf_printf(&rx, "%s", pfirst ? "" : ",");
                    pfirst = 0;
                    jsonstr(&rx, m->mats[i].name.s);
                    buf_printf(&rx, ":[");
                    for (int f = 0; f < nf; f++) {
                        mk_mat_result r;
                        memset(&r, 0, sizeof r);
                        mk_anim_mat(an, m->mats[i].name.s, f, &r);
                        buf_printf(&rx, "%s[", f ? "," : "");
                        jsonstr(&rx, r.texName.s);
                        buf_u8(&rx, ',');
                        jsonstr(&rx, r.pat_has_pal ? r.palName.s : "");
                        buf_u8(&rx, ']');
                    }
                    buf_u8(&rx, ']');
                }
                buf_u8(&rx, '}');
            }
            if (an->kind == MK_ANM_SRT || an->kind == MK_ANM_MAT) {
                /* the exact Nitro values per frame, for `import` */
                buf_printf(&rx, ",\"%s\":{", an->kind == MK_ANM_SRT ? "srt" : "matcolor");
                int pfirst = 1;
                for (int i = 0; i < m->numMat; i++) {
                    if (mk_dict_find(&an->dict, m->mats[i].name.s) < 0)
                        continue;
                    buf_printf(&rx, "%s", pfirst ? "" : ",");
                    pfirst = 0;
                    jsonstr(&rx, m->mats[i].name.s);
                    buf_printf(&rx, ":[");
                    for (int f = 0; f < nf; f++) {
                        mk_mat_result r;
                        memset(&r, 0, sizeof r);
                        mk_anim_mat(an, m->mats[i].name.s, f, &r);
                        if (an->kind == MK_ANM_SRT)
                            buf_printf(&rx, "%s[%.9g,%.9g,%.9g,%.9g,%.9g,%.9g]", f ? "," : "", r.scaleS,
                                       r.scaleT, r.sinR, r.cosR, r.transS, r.transT);
                        else
                            buf_printf(&rx, "%s[%u,%u,%u,%u,%u]", f ? "," : "", r.diff, r.amb, r.spec,
                                       r.emi, r.alpha);
                    }
                    buf_u8(&rx, ']');
                }
                buf_u8(&rx, '}');
            }
            if (an->kind == MK_ANM_VIS) {
                buf_printf(&rx, ",\"visibility\":[");
                for (int n = 0; n < an->numNode; n++) {
                    buf_printf(&rx, "%s[", n ? "," : "");
                    for (int f = 0; f < nf; f++) {
                        int v = 1;
                        mk_anim_vis(an, n, f, &v);
                        buf_printf(&rx, "%s%d", f ? "," : "", v);
                    }
                    buf_u8(&rx, ']');
                }
                buf_u8(&rx, ']');
            }
            for (int f = 0; f < nf; f++)
                mk_drawlist_free(&fr[f]);
            free(fr);
            free(frTm);
            free(times);
            }
            buf_printf(j, "%s{\"name\":", emitted++ ? "," : "");
            jsonstr(j, o->anims[a]->name.s);
            buf_printf(j, ",\"channels\":[");
            buf_put(j, ch.p, ch.n);
            buf_printf(j, "],\"samplers\":[");
            buf_put(j, sm.p, sm.n);
            buf_printf(j, "],\"extras\":{\"nitro\":{\"kinds\":{");
            buf_put(j, kx.p, kx.n);
            buf_u8(j, '}');
            buf_put(j, rx.p, rx.n);
            buf_printf(j, "}}}");
            buf_free(&ch);
            buf_free(&sm);
            buf_free(&kx);
            buf_free(&rx);
        }
        buf_u8(j, ']');
    }

    /* buffers */
    buf_align(&g.bin, 4);
    size_t pl = strlen(path);
    char binpath[1100], binname[1100];
    snprintf(binpath, sizeof binpath, "%.*s.bin", (int)(pl > 5 ? pl - 5 : pl), path);
    const char *slash = strrchr(binpath, '/');
    snprintf(binname, sizeof binname, "%s", slash ? slash + 1 : binpath);
    if (o->binary)
        buf_printf(j, ",\"buffers\":[{\"byteLength\":%lu}]", (unsigned long)g.bin.n);
    else {
        buf_printf(j, ",\"buffers\":[{\"byteLength\":%lu,\"uri\":", (unsigned long)g.bin.n);
        jsonstr(j, binname);
        buf_printf(j, "}]");
    }
    buf_printf(j, ",\"bufferViews\":[");
    buf_put(j, g.views.p, g.views.n);
    buf_printf(j, "],\"accessors\":[");
    buf_put(j, g.accs.p, g.accs.n);
    buf_printf(j, "]}");

    if (o->binary) {
        while (j->n % 4)
            buf_u8(j, ' ');
        mk_buf f = {0};
        buf_put(&f, "glTF", 4);
        buf_u32(&f, 2);
        buf_u32(&f, (u32)(12 + 8 + j->n + 8 + g.bin.n));
        buf_u32(&f, (u32)j->n);
        buf_put(&f, "JSON", 4);
        buf_put(&f, j->p, j->n);
        buf_u32(&f, (u32)g.bin.n);
        buf_put(&f, "BIN\0", 4);
        buf_put(&f, g.bin.p, g.bin.n);
        mk_write_file(path, f.p, f.n);
        buf_free(&f);
    } else {
        mk_write_file(path, j->p, j->n);
        mk_write_file(binpath, g.bin.p, g.bin.n);
    }

    for (int k = 0; k < npr; k++) {
        free(pr[k].v);
        free(pr[k].idx);
    }
    free(pr);
    free(tu);
    free(groups);
    free(matTexInfo);
    free(parent);
    free(bbmode);
    free(bbinh);
    free(ssc);
    free(compIdx);
    free(car);
    free(evpUsed);
    free(ibm);
    free(ibmInv);
    buf_free(&g.j);
    buf_free(&g.bin);
    buf_free(&g.views);
    buf_free(&g.accs);
    mk_drawlist_free(&rest);
    return 0;
}
