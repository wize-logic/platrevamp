/* xy_scene.c -- a Pokemon X/Y model as the scene pkmodel's glTF export writes.
 *
 * This is model.py's load() (scene_from_h3d, build_parts, build_material,
 * pack_anims) with gltf.py's export folded in, so every array here is the
 * one the .glb holds:
 *
 *   - parts are the H3D sub-meshes in mesh order, each with only the
 *     vertices its indices use (sorted by their index in the mesh buffer)
 *     and a triangle list (strips unrolled);
 *   - rigid and unskinned sub-meshes store vertices relative to their bone;
 *     they are moved to model space and bound fully to that bone;
 *   - TEXCOORD_0 has v flipped (1 - v), and a joint whose weight is 0 is
 *     written as joint 0;
 *   - rotation samples are kept in one hemisphere, frame to frame.
 *
 * Where numpy computes in float64 (bone matrices, the rigid transform,
 * normal lengths) this does too, and rounds to float where numpy's float32
 * arrays do. Face (PF) clips are not read.
 */

#include "xy_internal.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* archive slots (archive.py SLOTS) */
enum { SLOT_MODEL, SLOT_FACE, SLOT_TEXTURES, SLOT_SHINY, SLOT_EXTRA, SLOT_BATTLE, SLOT_AMIE };

#define T_TEXCOORD0_TRANS 21    /* the material animation target of unit 0's translation */
#define P_VEC2 2

static void seterr(char *err, size_t ec, const char *msg, const char *detail)
{
    if (err && ec)
        snprintf(err, ec, "%s%s%s", msg, detail && *detail ? ": " : "", detail ? detail : "");
}

static void cpyname(char dst[XY_NAME], const char *src)
{
    size_t i = 0;
    for (; src && src[i] && i + 1 < XY_NAME; i++)
        dst[i] = src[i];
    dst[i] = 0;
}

static int is_bch(const xy_blob *f)
{
    return f->n >= 4 && !memcmp(f->p, "BCH\0", 4);
}

/* ------------------------------------------------------------------ math */

/* R = Rz * Ry * Rx (model.euler_to_matrix), row-major */
static void euler_matrix(const float r[3], double m[3][3])
{
    double cx = cos(r[0]), sx = sin(r[0]), cy = cos(r[1]), sy = sin(r[1]);
    double cz = cos(r[2]), sz = sin(r[2]);
    double rx[3][3] = {{1, 0, 0}, {0, cx, -sx}, {0, sx, cx}};
    double ry[3][3] = {{cy, 0, sy}, {0, 1, 0}, {-sy, 0, cy}};
    double rz[3][3] = {{cz, -sz, 0}, {sz, cz, 0}, {0, 0, 1}};
    double zy[3][3];
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            zy[i][j] = 0;
            for (int k = 0; k < 3; k++)
                zy[i][j] += rz[i][k] * ry[k][j];
        }
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            m[i][j] = 0;
            for (int k = 0; k < 3; k++)
                m[i][j] += zy[i][k] * rx[k][j];
        }
}

/* trs_matrix, row-major 4x4 */
static void local_matrix(const xy_bone *b, double m[4][4])
{
    double r[3][3];
    euler_matrix(b->r, r);
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++)
            m[i][j] = r[i][j] * (double)b->s[j];
        m[i][3] = b->t[i];
        m[3][i] = 0;
    }
    m[3][3] = 1;
}

/* world_matrices: parents come before their children in the skeleton */
static void world_matrices(const xy_bone *bones, int n, double (*w)[4][4])
{
    for (int i = 0; i < n; i++) {
        double l[4][4];
        local_matrix(&bones[i], l);
        int p = bones[i].parent;
        if (p < 0 || p >= i) {
            memcpy(w[i], l, sizeof l);
            continue;
        }
        for (int r = 0; r < 4; r++)
            for (int c = 0; c < 4; c++) {
                double v = 0;
                for (int k = 0; k < 4; k++)
                    v += w[p][r][k] * l[k][c];
                w[i][r][c] = v;
            }
    }
}

void xy_euler_to_quat(const float r[3], float q[4])
{
    double hx = r[0] * 0.5, hy = r[1] * 0.5, hz = r[2] * 0.5;
    double cx = cos(hx), sx = sin(hx), cy = cos(hy), sy = sin(hy), cz = cos(hz), sz = sin(hz);
    q[3] = (float)(cz * cy * cx + sz * sy * sx);
    q[0] = (float)(cz * cy * sx - sz * sy * cx);
    q[1] = (float)(cz * sy * cx + sz * cy * sx);
    q[2] = (float)(sz * cy * cx - cz * sy * sx);
}

void xy_bone_local(const xy_bone *b, float m[16])
{
    double l[4][4];
    local_matrix(b, l);
    for (int c = 0; c < 4; c++)
        for (int r = 0; r < 4; r++)
            m[c * 4 + r] = (float)l[r][c];
}

void xy_scene_world(const xy_scene *s, float *world)
{
    double (*w)[4][4] = malloc(sizeof *w * (size_t)(s->nbones ? s->nbones : 1));
    if (!w) {
        /* no room for the double-precision pass: compose in float */
        for (int i = 0; i < s->nbones; i++) {
            float l[16];
            xy_bone_local(&s->bones[i], l);
            int p = s->bones[i].parent;
            if (p < 0 || p >= i) {
                memcpy(world + i * 16, l, sizeof l);
                continue;
            }
            for (int c = 0; c < 4; c++)
                for (int r = 0; r < 4; r++) {
                    float v = 0;
                    for (int k = 0; k < 4; k++)
                        v += world[p * 16 + k * 4 + r] * l[c * 4 + k];
                    world[i * 16 + c * 4 + r] = v;
                }
        }
        return;
    }
    world_matrices(s->bones, s->nbones, w);
    for (int i = 0; i < s->nbones; i++)
        for (int c = 0; c < 4; c++)
            for (int r = 0; r < 4; r++)
                world[i * 16 + c * 4 + r] = (float)w[i][r][c];
    free(w);
}

/* ------------------------------------------------------------------ free */

void xy_scene_free(xy_scene *s)
{
    if (!s)
        return;
    for (int i = 0; i < s->nparts; i++) {
        xy_part *p = &s->parts[i];
        free(p->pos);
        free(p->nrm);
        free(p->uv0);
        free(p->col);
        free(p->joints);
        free(p->weights);
        free(p->idx);
    }
    for (int i = 0; i < s->ntexs; i++)
        free(s->texs[i].rgba);
    for (int a = 0; a < s->nanims; a++) {
        xy_anim *A = &s->anims[a];
        for (int b = 0; A->bones && b < s->nbones; b++) {
            free(A->bones[b].t);
            free(A->bones[b].r);
            free(A->bones[b].s);
        }
        free(A->bones);
        for (int n = 0; A->visible && n < s->nnodes; n++)
            free(A->visible[n]);
        free(A->visible);
        for (int m = 0; A->uv0 && m < s->nmats; m++)
            free(A->uv0[m]);
        free(A->uv0);
    }
    free(s->anims);
    free(s->bones);
    free(s->parts);
    free(s->mats);
    free(s->texs);
    free(s->nodes);
    free(s->nodeVisible);
    free(s);
}

/* ----------------------------------------------------------------- parts */

static int add_part(xy_scene *s, int *cap)
{
    if (s->nparts == *cap) {
        int nc = *cap ? *cap * 2 : 16;
        xy_part *np = realloc(s->parts, sizeof *np * (size_t)nc);
        if (!np)
            return -1;
        s->parts = np;
        *cap = nc;
    }
    memset(&s->parts[s->nparts], 0, sizeof *s->parts);
    return s->nparts++;
}

/* One sub-mesh into a part (the body of build_parts' loop). */
static int build_part(xy_scene *s, const xy_bch *b, int mi, int si, const xy_h3d_mesh *mesh,
                      const xy_h3d_submesh *sm, float *va[XY_H3D_ATTRS], const int *ve,
                      const float *fixed[XY_H3D_ATTRS], int count, double (*world)[4][4],
                      int *cap)
{
    uint32_t *idx = malloc(sizeof *idx * (size_t)(sm->nidx * 3 + 1));
    uint32_t *remap = malloc(sizeof *remap * (size_t)count);
    int *used = malloc(sizeof *used * (size_t)count);
    if (!idx || !remap || !used)
        goto oom;
    int ni;
    if (sm->mode == 1)
        ni = xy_h3d_strip_to_list(sm->idx, sm->nidx, idx);
    else {
        memcpy(idx, sm->idx, sizeof *idx * (size_t)sm->nidx);
        ni = sm->nidx;
    }
    /* np.unique: the vertices the indices use, in index order */
    memset(remap, 0xFF, sizeof *remap * (size_t)count);
    for (int i = 0; i < ni; i++)
        remap[idx[i]] = 0;
    int n = 0;
    for (int v = 0; v < count; v++)
        if (remap[v] == 0) {
            remap[v] = (uint32_t)n;
            used[n++] = v;
        }
    size_t nz = n > 0 ? (size_t)n : 1;
    for (int i = 0; i < ni; i++)
        idx[i] = remap[idx[i]];
    free(remap);
    remap = NULL;

    int pi = add_part(s, cap);
    if (pi < 0)
        goto oom;
    xy_part *p = &s->parts[pi];
    const char *mname = mesh->material < b->nmats ? b->mats[mesh->material].name : "";
    char full[XY_NAME + 32];
    snprintf(full, sizeof full, "%s_%d_%d", mname, mi, si);
    cpyname(p->name, full);
    p->material = mesh->material;
    if (b->has_nodes && mesh->node < b->nnodes)
        cpyname(p->node, b->nodes[mesh->node]);
    p->nv = n;
    p->ni = ni;
    p->idx = idx;
    idx = NULL;
    p->pos = malloc(sizeof(float) * 3 * nz);
    p->joints = calloc(nz * 4, sizeof(uint16_t));
    p->weights = calloc(nz * 4, sizeof(float));
    if (!p->pos || !p->joints || !p->weights)
        goto oom;

    /* joints and weights */
    int k;
    long *bi;
    if (va[7]) {
        k = ve[7];
        bi = malloc(sizeof *bi * nz * k);
        if (!bi)
            goto oom;
        for (int v = 0; v < n; v++)
            for (int j = 0; j < k; j++)
                bi[v * k + j] = (long)va[7][(size_t)used[v] * k + j];
    } else {
        k = fixed[7] ? 3 : 1;
        bi = malloc(sizeof *bi * nz * k);
        if (!bi)
            goto oom;
        for (int v = 0; v < n; v++)
            for (int j = 0; j < k; j++)
                bi[v * k + j] = fixed[7] ? (long)fixed[7][j] : 0;
    }
    int bk = va[8] ? ve[8] : fixed[8] ? 3 : 0;
    int nb = sm->nbones;
    for (int v = 0; v < n; v++) {
        uint16_t *J = p->joints + v * 4;
        float *W = p->weights + v * 4;
        for (int j = 0; j < k && j < 4; j++) {
            long c = bi[v * k + j];
            long hi = nb > 0 ? nb - 1 : 0;
            c = c < 0 ? 0 : c > hi ? hi : c;
            J[j] = nb ? sm->bones[c] : 0;
        }
        if (sm->skinning == 1 && bk) {
            for (int j = 0; j < 4 && j < bk; j++)
                W[j] = va[8] ? va[8][(size_t)used[v] * bk + j] : fixed[8][j];
            for (int j = k; j < 4; j++)
                W[j] = 0;
        } else {
            W[0] = 1.0f;
            J[1] = J[2] = J[3] = 0;
        }
        float sum = W[0];
        sum += W[1];
        sum += W[2];
        sum += W[3];
        if (sum == 0)
            sum = 1;
        for (int j = 0; j < 4; j++)
            W[j] = W[j] / sum;
        float s2 = W[0];
        s2 += W[1];
        s2 += W[2];
        s2 += W[3];
        if (s2 == 0)
            W[0] = 1;
    }
    free(bi);

    /* positions and normals, rigid ones moved out of bone space */
    int rigid = sm->skinning != 1 && s->nbones > 0;
    int pe = ve[0];
    if (va[1]) {
        p->nrm = malloc(sizeof(float) * 3 * nz);
        if (!p->nrm)
            goto oom;
    }
    for (int v = 0; v < n; v++) {
        double P[3] = {0, 0, 0}, N[3] = {0, 0, 0};
        for (int e = 0; e < 3; e++) {
            P[e] = e < pe ? va[0][(size_t)used[v] * pe + e] : 0.0;
            if (va[1] && e < ve[1])
                N[e] = va[1][(size_t)used[v] * ve[1] + e];
        }
        if (rigid) {
            int bone = p->joints[v * 4];
            if (bone < s->nbones) {
                double (*m)[4] = world[bone];
                double Q[3], M[3];
                for (int r = 0; r < 3; r++) {
                    Q[r] = P[0] * m[r][0] + P[1] * m[r][1] + P[2] * m[r][2] + m[r][3];
                    M[r] = N[0] * m[r][0] + N[1] * m[r][1] + N[2] * m[r][2];
                }
                memcpy(P, Q, sizeof P);
                memcpy(N, M, sizeof N);
            }
        }
        for (int e = 0; e < 3; e++)
            p->pos[v * 3 + e] = (float)P[e];
        if (va[1]) {
            double ln = sqrt(N[0] * N[0] + N[1] * N[1] + N[2] * N[2]);
            if (ln == 0)
                ln = 1;
            for (int e = 0; e < 3; e++)
                p->nrm[v * 3 + e] = (float)(N[e] / ln);
        }
    }

    /* vertex colors, clipped to 0..1 */
    if (va[3] || fixed[3]) {
        p->col = malloc(sizeof(float) * 4 * nz);
        if (!p->col)
            goto oom;
        for (int v = 0; v < n; v++)
            for (int e = 0; e < 4; e++) {
                float c;
                if (va[3])
                    c = e < ve[3] ? va[3][(size_t)used[v] * ve[3] + e] : 1.0f;
                else
                    c = fixed[3][e];
                p->col[v * 4 + e] = c < 0 ? 0.0f : c > 1 ? 1.0f : c;
            }
    }

    /* texture coordinates 0, v flipped as the export writes them */
    if (va[4]) {
        p->uv0 = malloc(sizeof(float) * 2 * nz);
        if (!p->uv0)
            goto oom;
        for (int v = 0; v < n; v++) {
            p->uv0[v * 2] = va[4][(size_t)used[v] * ve[4]];
            float y = ve[4] > 1 ? va[4][(size_t)used[v] * ve[4] + 1] : 0.0f;
            p->uv0[v * 2 + 1] = 1.0f - y;
        }
    }

    /* the export writes a weightless joint as 0 */
    for (int v = 0; v < n * 4; v++)
        if (p->weights[v] == 0)
            p->joints[v] = 0;
    free(used);
    return 0;
oom:
    free(idx);
    free(remap);
    free(used);
    return -1;
}

static int build_parts(xy_scene *s, const xy_bch *b)
{
    int cap = 0;
    double (*world)[4][4] = malloc(sizeof *world * (size_t)(s->nbones ? s->nbones : 1));
    if (!world)
        return -1;
    world_matrices(s->bones, s->nbones, world);
    for (int mi = 0; mi < b->nmeshes; mi++) {
        const xy_h3d_mesh *mesh = &b->meshes[mi];
        uint32_t maxidx = 0;
        for (int si = 0; si < mesh->nsubs; si++)
            for (int i = 0; i < mesh->subs[si].nidx; i++)
                if (mesh->subs[si].idx[i] > maxidx)
                    maxidx = mesh->subs[si].idx[i];
        int count = (int)maxidx + 1;
        if (!mesh->vtx)
            continue;
        float *va[XY_H3D_ATTRS];
        int ve[XY_H3D_ATTRS];
        if (xy_h3d_vertex_arrays(mesh, count, va, ve)) {
            free(world);
            return -1;
        }
        /* fixed attributes by name, a later one replacing an earlier */
        const float *fixed[XY_H3D_ATTRS] = {0};
        for (int f = 0; f < mesh->nfixed; f++)
            if (mesh->fixed_name[f] < XY_H3D_ATTRS)
                fixed[mesh->fixed_name[f]] = mesh->fixed[f];
        int rc = 0;
        if (!va[0]) {
            /* a buffer without positions: build_parts would fail on it */
            for (int si = 0; si < mesh->nsubs && !rc; si++)
                if (mesh->subs[si].nidx)
                    rc = -2;
        }
        for (int si = 0; si < mesh->nsubs && !rc; si++)
            if (mesh->subs[si].nidx)
                rc = build_part(s, b, mi, si, mesh, &mesh->subs[si], va, ve, fixed, count, world,
                                &cap);
        for (int i = 0; i < XY_H3D_ATTRS; i++)
            free(va[i]);
        if (rc) {
            free(world);
            return rc;
        }
    }
    free(world);
    return 0;
}

/* -------------------------------------------------------------- materials */

static int wrap_gl(int w)
{
    switch (w) {
    case 0: case 1: return 33071;
    case 3: return 33648;
    default: return 10497;
    }
}

static void build_material(const xy_h3d_material *h, xy_material *m)
{
    memset(m, 0, sizeof *m);
    cpyname(m->name, h->name);
    for (int u = 0; u < 3; u++) {
        cpyname(m->tex[u], h->tex[u]);
        m->coord[u] = h->coord[u];
        m->wrap[u][0] = wrap_gl(h->wrap[u][0]);
        m->wrap[u][1] = wrap_gl(h->wrap[u][1]);
    }
    m->alphaCutoff = 0.5f;
    if (h->blend)
        m->alphaMode = 2;
    else if (h->alpha_test) {
        m->alphaMode = 1;
        double c = h->alpha_ref / 255.0;
        m->alphaCutoff = (float)(c > 0.01 ? c : 0.01);
    }
    m->doubleSided = h->cull == 0;
}

/* ------------------------------------------------------------- animations */

/* "pm0025_00_ba10_waitA01" -> "ba10_waitA01" (re.sub(r"^pm\d+_\d+_", "")) */
static const char *strip_pm(const char *s)
{
    const char *p = s;
    if (p[0] != 'p' || p[1] != 'm')
        return s;
    p += 2;
    if (*p < '0' || *p > '9')
        return s;
    while (*p >= '0' && *p <= '9')
        p++;
    if (*p++ != '_')
        return s;
    if (*p < '0' || *p > '9')
        return s;
    while (*p >= '0' && *p <= '9')
        p++;
    if (*p++ != '_')
        return s;
    return p;
}

/* Per-clip working state: each visibility and UV array keeps the length it
 * was sampled at (apply_bch_anim samples against the frame count of the
 * moment; a later BCH can lengthen the clip). */
typedef struct {
    int *vis_len, *uv_len;
} clip_lens;

static float curve_slot(const xy_h3d_elem *e, int i, int f)
{
    if (i >= e->n || e->slot[i] == 0)
        return 0.0f;
    if (e->slot[i] == 1)
        return (float)e->cval[i];
    return (float)xy_h3d_curve_value(&e->curve[i], (double)f);
}

/* apply_bch_anim: the visibility tracks and unit-0 UV translations of one
 * BCH, onto clip `a`. */
static int apply_bch_anim(const xy_scene *s, xy_anim *a, clip_lens *L, const xy_bch *h)
{
    int F = a->frames;
    for (int i = 0; i < h->nvis_anims; i++) {
        const xy_h3d_anim *an = &h->vis_anims[i];
        int fr = (int)nearbyint((double)an->frames);
        if (fr > F)
            F = fr;
        a->frames = F;
        for (int k = 0; k < an->nelems; k++) {
            const xy_h3d_elem *e = &an->elems[k];
            if (!e->is_bool || !e->nbool)
                continue;
            int start = (int)e->bool_start;
            for (int nd = 0; nd < s->nnodes; nd++) {
                if (strcmp(s->nodes[nd], e->name))
                    continue;
                if (!a->visible && !(a->visible = calloc((size_t)s->nnodes, sizeof *a->visible)))
                    return -1;
                uint8_t *v = malloc((size_t)F + 1);
                if (!v)
                    return -1;
                for (int f = 0; f <= F; f++) {
                    int j = f - start;
                    j = j < 0 ? 0 : j > e->nbool - 1 ? e->nbool - 1 : j;
                    v[f] = e->bools[j];
                }
                free(a->visible[nd]);
                a->visible[nd] = v;
                L->vis_len[nd] = F + 1;
            }
        }
    }
    for (int i = 0; i < h->nmat_anims; i++) {
        const xy_h3d_anim *an = &h->mat_anims[i];
        int fr = (int)nearbyint((double)an->frames);
        if (fr > F)
            F = fr;
        a->frames = F;
        for (int k = 0; k < an->nelems; k++) {
            const xy_h3d_elem *e = &an->elems[k];
            if (e->prim != P_VEC2 || e->target != T_TEXCOORD0_TRANS)
                continue;
            for (int m = 0; m < s->nmats; m++) {
                if (strcmp(s->mats[m].name, e->name))
                    continue;
                if (!a->uv0 && !(a->uv0 = calloc((size_t)s->nmats, sizeof *a->uv0)))
                    return -1;
                float *t = malloc(sizeof(float) * 2 * ((size_t)F + 1));
                if (!t)
                    return -1;
                for (int f = 0; f <= F; f++) {
                    t[f * 2] = curve_slot(e, 0, f);
                    t[f * 2 + 1] = curve_slot(e, 1, f);
                }
                free(a->uv0[m]);
                a->uv0[m] = t;
                L->uv_len[m] = F + 1;
            }
        }
    }
    return 0;
}

/* Stretches an array of `have` samples of `w` bytes to `want`, repeating the
 * last one. */
static int hold_last(void **arr, int have, int want, size_t w)
{
    if (have >= want || have <= 0)
        return 0;
    uint8_t *p = realloc(*arr, w * (size_t)want);
    if (!p)
        return -1;
    for (int f = have; f < want; f++)
        memcpy(p + w * f, p + w * (have - 1), w);
    *arr = p;
    return 0;
}

/* pack_anims for a PB (battle) or PK (amie) entry: appends its clips. */
static int pack_anims(xy_scene *s, xy_archive *ar, int model, int eslot, const char *kind,
                      char *err, size_t ec)
{
    size_t len = 0;
    uint8_t *data = xy_archive_entry(ar, model, eslot, &len);
    xy_pack pk;
    if (!data)
        return 0;
    if (xy_pack_parse(data, len, &pk)) {
        free(data);
        return 0;
    }
    int rc = 0;
    xy_motion_pack *mp = NULL;
    xy_anim_slot *slots = NULL;
    int *vis_len = NULL, *uv_len = NULL;
    if (pk.count == 0)
        goto done;
    if (pk.files[0].n) {
        mp = xy_motion_pack_parse(pk.files[0].p, pk.files[0].n, err, ec);
        if (!mp) {
            rc = -1;
            goto done;
        }
    }
    int nslots = xy_pack_anim_slots(&pk, kind, mp, &slots);
    if (nslots < 0) {
        seterr(err, ec, "out of memory", NULL);
        rc = -1;
        goto done;
    }
    vis_len = calloc((size_t)s->nnodes + 1, sizeof *vis_len);
    uv_len = calloc((size_t)s->nmats + 1, sizeof *uv_len);
    xy_anim *na = realloc(s->anims, sizeof *na * (size_t)(s->nanims + nslots + 1));
    if (!vis_len || !uv_len || !na) {
        if (na)
            s->anims = na;
        seterr(err, ec, "out of memory", NULL);
        rc = -1;
        goto done;
    }
    s->anims = na;
    for (int i = 0; i < nslots && !rc; i++) {
        const xy_anim_slot *sl = &slots[i];
        xy_bch *bchs[4] = {NULL, NULL, NULL, NULL};
        char label[XY_NAME];
        cpyname(label, NULL);
        int have_label = 0;
        for (int k = 0; k < sl->nbch && k < 4; k++) {
            bchs[k] = xy_bch_load(sl->bch[k].p, sl->bch[k].n, err, ec);
            if (!bchs[k]) {
                rc = -1;
                break;
            }
            /* the clip takes the name of the last visibility or material
             * animation in its BCHs */
            for (int j = 0; j < bchs[k]->nvis_anims; j++, have_label = 1)
                cpyname(label, strip_pm(bchs[k]->vis_anims[j].name));
            for (int j = 0; j < bchs[k]->nmat_anims; j++, have_label = 1)
                cpyname(label, strip_pm(bchs[k]->mat_anims[j].name));
        }
        if (!rc) {
            xy_anim *a = &s->anims[s->nanims];
            if (xy_motion_to_anim(s, mp, sl->slot, have_label ? label : sl->name, kind, a)) {
                seterr(err, ec, "out of memory", NULL);
                rc = -1;
            } else {
                s->nanims++;
                int tracks = a->frames + 1;
                clip_lens L = {vis_len, uv_len};
                memset(vis_len, 0, sizeof *vis_len * (size_t)s->nnodes);
                memset(uv_len, 0, sizeof *uv_len * (size_t)s->nmats);
                for (int k = 0; k < sl->nbch && k < 4 && !rc; k++)
                    if (apply_bch_anim(s, a, &L, bchs[k])) {
                        seterr(err, ec, "out of memory", NULL);
                        rc = -1;
                    }
                /* rotations in one hemisphere, as the export writes them;
                 * then every array to frames + 1 samples, holding the last
                 * (the motion's tracks keep the motion's length in pkmodel
                 * when a BCH lengthens the clip) */
                int want = a->frames + 1;
                for (int b = 0; !rc && a->bones && b < s->nbones; b++) {
                    xy_track *t = &a->bones[b];
                    if (!t->present)
                        continue;
                    xy_quat_hemisphere(t->r, tracks);
                    if (hold_last((void **)&t->t, tracks, want, 3 * sizeof(float)) ||
                        hold_last((void **)&t->r, tracks, want, 4 * sizeof(float)) ||
                        hold_last((void **)&t->s, tracks, want, 3 * sizeof(float)))
                        rc = -1;
                }
                for (int n = 0; !rc && a->visible && n < s->nnodes; n++)
                    if (a->visible[n] && hold_last((void **)&a->visible[n], vis_len[n], want, 1))
                        rc = -1;
                for (int m = 0; !rc && a->uv0 && m < s->nmats; m++)
                    if (a->uv0[m] &&
                        hold_last((void **)&a->uv0[m], uv_len[m], want, 2 * sizeof(float)))
                        rc = -1;
                if (rc)
                    seterr(err, ec, "out of memory", NULL);
            }
        }
        for (int k = 0; k < 4; k++)
            xy_bch_free(bchs[k]);
    }
done:
    free(vis_len);
    free(uv_len);
    free(slots);
    xy_motion_pack_free(mp);
    xy_pack_free(&pk);
    free(data);
    return rc;
}

/* ------------------------------------------------------------------ load */

/* The first BCH of a model's PC pack (malloc'd copy of the entry in *ent);
 * NULL when there is none. */
static const xy_blob *first_model_bch(xy_archive *a, int model, uint8_t **ent, xy_pack *pk)
{
    size_t len = 0;
    *ent = xy_archive_entry(a, model, SLOT_MODEL, &len);
    if (!*ent)
        return NULL;
    if (xy_pack_parse(*ent, len, pk)) {
        free(*ent);
        *ent = NULL;
        return NULL;
    }
    for (int i = 0; i < pk->count; i++)
        if (is_bch(&pk->files[i]))
            return &pk->files[i];
    xy_pack_free(pk);
    free(*ent);
    *ent = NULL;
    return NULL;
}

static int has_texture(const xy_scene *s, const char *name)
{
    for (int i = 0; i < s->ntexs; i++)
        if (!strcmp(s->texs[i].name, name))
            return 1;
    return 0;
}

static int add_textures(xy_scene *s, const xy_bch *b, int *cap)
{
    for (int i = 0; i < b->ntexs; i++) {
        const xy_h3d_texture *t = &b->texs[i];
        if (has_texture(s, t->name) || !t->data || !t->w || !t->h)
            continue;
        uint8_t *rgba = xy_texture_decode(t->data, t->len, t->w, t->h, t->format);
        if (!rgba)
            continue;
        if (s->ntexs == *cap) {
            int nc = *cap ? *cap * 2 : 8;
            xy_texture *nt = realloc(s->texs, sizeof *nt * (size_t)nc);
            if (!nt) {
                free(rgba);
                return -1;
            }
            s->texs = nt;
            *cap = nc;
        }
        xy_texture *o = &s->texs[s->ntexs++];
        cpyname(o->name, t->name);
        o->w = t->w;
        o->h = t->h;
        o->rgba = rgba;
    }
    return 0;
}

/* The texture BCHs of one pack slot, appended to `out`. */
static int texture_pack(xy_archive *a, int model, int eslot, xy_scene *s, int *cap,
                        char *err, size_t ec)
{
    size_t len = 0;
    uint8_t *data = xy_archive_entry(a, model, eslot, &len);
    xy_pack pk;
    if (!data)
        return 0;
    if (xy_pack_parse(data, len, &pk)) {
        free(data);
        return 0;
    }
    int rc = 0;
    for (int i = 0; i < pk.count && !rc; i++) {
        if (!is_bch(&pk.files[i]))
            continue;
        xy_bch *b = xy_bch_load(pk.files[i].p, pk.files[i].n, err, ec);
        if (!b) {
            rc = -1;
            break;
        }
        if (add_textures(s, b, cap)) {
            seterr(err, ec, "out of memory", NULL);
            rc = -1;
        }
        xy_bch_free(b);
    }
    xy_pack_free(&pk);
    free(data);
    return rc;
}

static xy_scene *load_model(xy_archive *a, int model, int shiny, int depth, char *err, size_t ec)
{
    const xy_model_info *info = xy_archive_info(a, model);
    if (!info) {
        seterr(err, ec, "no such model", NULL);
        return NULL;
    }
    uint8_t *ent = NULL;
    xy_pack pk;
    const xy_blob *first = first_model_bch(a, model, &ent, &pk);
    if (!first) {
        /* some forms (Pumpkaboo sizes) have no files; the game reuses
         * another form of the species */
        int n = xy_archive_models(a);
        for (int m = 0; m < n && depth == 0; m++) {
            const xy_model_info *o = xy_archive_info(a, m);
            if (m == model || !o || o->dex != info->dex)
                continue;
            uint8_t *e2 = NULL;
            xy_pack p2;
            if (!first_model_bch(a, m, &e2, &p2))
                continue;
            xy_pack_free(&p2);
            free(e2);
            xy_scene *s = load_model(a, m, shiny, depth + 1, err, ec);
            if (s) {
                s->dex = info->dex;
                s->form = info->form;
            }
            return s;
        }
        if (err && ec)
            snprintf(err, ec, "model %d has no model data", model);
        return NULL;
    }
    xy_bch *h = xy_bch_load(first->p, first->n, err, ec);
    xy_pack_free(&pk);
    free(ent);
    if (!h)
        return NULL;
    if (!h->has_model) {
        xy_bch_free(h);
        seterr(err, ec, "the model BCH holds no model", NULL);
        return NULL;
    }
    xy_scene *s = calloc(1, sizeof *s);
    if (!s)
        goto oom;
    cpyname(s->name, h->model_name);
    s->dex = info->dex;
    s->form = info->form;
    if (h->nbones) {
        s->bones = malloc(sizeof *s->bones * (size_t)h->nbones);
        if (!s->bones)
            goto oom;
        memcpy(s->bones, h->bones, sizeof *s->bones * (size_t)h->nbones);
        s->nbones = h->nbones;
    }
    if (h->nmats) {
        s->mats = calloc((size_t)h->nmats, sizeof *s->mats);
        if (!s->mats)
            goto oom;
        s->nmats = h->nmats;
        for (int i = 0; i < h->nmats; i++)
            build_material(&h->mats[i], &s->mats[i]);
    }
    if (h->has_nodes && h->nnodes) {
        s->nodes = malloc(XY_NAME * (size_t)h->nnodes);
        s->nodeVisible = malloc((size_t)h->nnodes);
        if (!s->nodes || !s->nodeVisible)
            goto oom;
        memcpy(s->nodes, h->nodes, XY_NAME * (size_t)h->nnodes);
        for (int i = 0; i < h->nnodes; i++)
            s->nodeVisible[i] = i < h->nvis ? h->node_vis[i] : 1;
        s->nnodes = h->nnodes;
    }
    int rc = build_parts(s, h);
    if (rc == -2) {
        seterr(err, ec, "a mesh has no positions", NULL);
        xy_bch_free(h);
        xy_scene_free(s);
        return NULL;
    }
    if (rc)
        goto oom;
    int tcap = 0;
    if (add_textures(s, h, &tcap))
        goto oom;
    xy_bch_free(h);
    h = NULL;
    static const int normal[] = {SLOT_TEXTURES, SLOT_EXTRA, -1};
    static const int shinies[] = {SLOT_SHINY, SLOT_TEXTURES, SLOT_EXTRA, -1};
    for (const int *sl = shiny ? shinies : normal; *sl >= 0; sl++)
        if (texture_pack(a, model, *sl, s, &tcap, err, ec)) {
            xy_scene_free(s);
            return NULL;
        }
    if (pack_anims(s, a, model, SLOT_BATTLE, "battle", err, ec) ||
        pack_anims(s, a, model, SLOT_AMIE, "amie", err, ec)) {
        xy_scene_free(s);
        return NULL;
    }
    return s;
oom:
    seterr(err, ec, "out of memory", NULL);
    xy_bch_free(h);
    xy_scene_free(s);
    return NULL;
}

xy_scene *xy_scene_load(xy_archive *a, int model, int shiny, char *err, size_t ec)
{
    if (!a || model < 0 || model >= xy_archive_models(a)) {
        seterr(err, ec, "no such model", NULL);
        return NULL;
    }
    return load_model(a, model, shiny, 0, err, ec);
}
