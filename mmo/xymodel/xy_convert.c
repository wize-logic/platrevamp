/*
 * xy_convert.c -- one X/Y species into the battle model a Gen 4 battle draws:
 * the C half of mmo/tools/portxymodel.py, step for step.
 *
 *   geometry    parts merged per mesh group and material, simplified to the
 *               triangle budget by quadric half-edge collapse (a vertex only
 *               ever moves onto a neighbour, so every kept vertex keeps its
 *               own UV, normal and weights); parts of KEEP_WHOLE triangles or
 *               fewer are kept whole; the largest part takes what is left.
 *   textures    each material's base colour only, the largest share halved
 *               until the set fits the texel budget.
 *   skeleton    joints that carry no kept vertex, with none under them, go
 *               (NitroSystem draws 64).
 *   clips       every battle clip: joint tracks (translations scaled), the
 *               unit-0 UV translation as a texture-transform offset, mesh
 *               group visibility.
 *
 * The result goes through a glTF written beside the output and modelkit's own
 * importer (mk_import_gltf), and is then laid out the way
 * mmo/mods/platrevamp/src/platrevamp_battle3d.c reads it: battle3d/<dex>.nsbmd with
 * its idle pose's box, <dex>.fit, and one NSBCA per battle role and variant.
 */

#include "xy.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "../modelkit/mk.h"

#ifdef _WIN32
#include <direct.h>
#define xy_mkdir(p) _mkdir(p)
#define xy_rmdir(p) _rmdir(p)
#else
#include <unistd.h>
#define xy_mkdir(p) mkdir((p), 0755)
#define xy_rmdir(p) rmdir(p)
#endif

#define XY_PI 3.14159265358979323846

#define TILE 16.0
#define CM_TO_UNITS (TILE / 100.0)
#define KEEP_WHOLE 48
#define DS_POLYS 2048
#define NNS_MAX 64

/* The turn and tilt platrevamp_battle3d.c draws a battler with, in the DS's
 * 65536ths of a turn (B3D_YAW_FRONT/BACK, B3D_PITCH). */
#define B3D_YAW_FRONT (-0x1400)
#define B3D_YAW_BACK (0x8000 - 0x1400)
#define B3D_PITCH 0x0B00

/* Battle roles and the X clips that play them, variants in order (the
 * client's B3D_ROLE_*): the first file is <dex>.<role>.nsbca (the idle's is
 * <dex>.nsbca), a second <dex>.<role>.2.nsbca (the idle's <dex>.idle.2.nsbca),
 * and so on, in clip-name order. */
static const struct {
    const char *role, *prefix;
} sRoles[] = {
    {"", "ba10_wait"},
    {"land", "ba01_land"},
    {"physical", "ba20_buturi"},
    {"special", "ba21_tokusyu"},
    {"hit", "ba30_damage"},
    {"faint", "ba41_down"},
};
#define NROLES ((int)(sizeof sRoles / sizeof sRoles[0]))

#define ERR(...) do { snprintf(err, ec, __VA_ARGS__); goto fail; } while (0)

static void *xmalloc(size_t n)
{
    void *p = calloc(1, n ? n : 1);
    if (p == NULL) {
        fprintf(stderr, "xy: out of memory\n");
        exit(1);
    }
    return p;
}

static void *xrealloc(void *p, size_t n)
{
    p = realloc(p, n ? n : 1);
    if (p == NULL) {
        fprintf(stderr, "xy: out of memory\n");
        exit(1);
    }
    return p;
}

/* ------------------------------------------------------------------ math */
static void xm4_identity(double m[16])
{
    memset(m, 0, sizeof(double) * 16);
    m[0] = m[5] = m[10] = m[15] = 1;
}

/* column-major: m[col*4+row] */
static void xm4_mul(const double a[16], const double b[16], double o[16])
{
    double t[16];
    for (int c = 0; c < 4; c++)
        for (int r = 0; r < 4; r++) {
            double s = 0;
            for (int k = 0; k < 4; k++)
                s += a[k * 4 + r] * b[c * 4 + k];
            t[c * 4 + r] = s;
        }
    memcpy(o, t, sizeof t);
}

static void xm4_trs(const double t[3], const double q[4], const double s[3], double m[16])
{
    double x = q[0], y = q[1], z = q[2], w = q[3];
    double r[9] = {1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w),
                   2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w),
                   2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y)};
    xm4_identity(m);
    for (int c = 0; c < 3; c++)
        for (int rr = 0; rr < 3; rr++)
            m[c * 4 + rr] = r[c * 3 + rr] * s[c];
    m[12] = t[0];
    m[13] = t[1];
    m[14] = t[2];
}

static int xm4_invert(const double m[16], double o[16])
{
    double inv[16], det;
    inv[0] = m[5] * m[10] * m[15] - m[5] * m[11] * m[14] - m[9] * m[6] * m[15] + m[9] * m[7] * m[14] + m[13] * m[6] * m[11] - m[13] * m[7] * m[10];
    inv[4] = -m[4] * m[10] * m[15] + m[4] * m[11] * m[14] + m[8] * m[6] * m[15] - m[8] * m[7] * m[14] - m[12] * m[6] * m[11] + m[12] * m[7] * m[10];
    inv[8] = m[4] * m[9] * m[15] - m[4] * m[11] * m[13] - m[8] * m[5] * m[15] + m[8] * m[7] * m[13] + m[12] * m[5] * m[11] - m[12] * m[7] * m[9];
    inv[12] = -m[4] * m[9] * m[14] + m[4] * m[10] * m[13] + m[8] * m[5] * m[14] - m[8] * m[6] * m[13] - m[12] * m[5] * m[10] + m[12] * m[6] * m[9];
    inv[1] = -m[1] * m[10] * m[15] + m[1] * m[11] * m[14] + m[9] * m[2] * m[15] - m[9] * m[3] * m[14] - m[13] * m[2] * m[11] + m[13] * m[3] * m[10];
    inv[5] = m[0] * m[10] * m[15] - m[0] * m[11] * m[14] - m[8] * m[2] * m[15] + m[8] * m[3] * m[14] + m[12] * m[2] * m[11] - m[12] * m[3] * m[10];
    inv[9] = -m[0] * m[9] * m[15] + m[0] * m[11] * m[13] + m[8] * m[1] * m[15] - m[8] * m[3] * m[13] - m[12] * m[1] * m[11] + m[12] * m[3] * m[9];
    inv[13] = m[0] * m[9] * m[14] - m[0] * m[10] * m[13] - m[8] * m[1] * m[14] + m[8] * m[2] * m[13] + m[12] * m[1] * m[10] - m[12] * m[2] * m[9];
    inv[2] = m[1] * m[6] * m[15] - m[1] * m[7] * m[14] - m[5] * m[2] * m[15] + m[5] * m[3] * m[14] + m[13] * m[2] * m[7] - m[13] * m[3] * m[6];
    inv[6] = -m[0] * m[6] * m[15] + m[0] * m[7] * m[14] + m[4] * m[2] * m[15] - m[4] * m[3] * m[14] - m[12] * m[2] * m[7] + m[12] * m[3] * m[6];
    inv[10] = m[0] * m[5] * m[15] - m[0] * m[7] * m[13] - m[4] * m[1] * m[15] + m[4] * m[3] * m[13] + m[12] * m[1] * m[7] - m[12] * m[3] * m[5];
    inv[14] = -m[0] * m[5] * m[14] + m[0] * m[6] * m[13] + m[4] * m[1] * m[14] - m[4] * m[2] * m[13] - m[12] * m[1] * m[6] + m[12] * m[2] * m[5];
    inv[3] = -m[1] * m[6] * m[11] + m[1] * m[7] * m[10] + m[5] * m[2] * m[11] - m[5] * m[3] * m[10] - m[9] * m[2] * m[7] + m[9] * m[3] * m[6];
    inv[7] = m[0] * m[6] * m[11] - m[0] * m[7] * m[10] - m[4] * m[2] * m[11] + m[4] * m[3] * m[10] + m[8] * m[2] * m[7] - m[8] * m[3] * m[6];
    inv[11] = -m[0] * m[5] * m[11] + m[0] * m[7] * m[9] + m[4] * m[1] * m[11] - m[4] * m[3] * m[9] - m[8] * m[1] * m[7] + m[8] * m[3] * m[5];
    inv[15] = m[0] * m[5] * m[10] - m[0] * m[6] * m[9] - m[4] * m[1] * m[10] + m[4] * m[2] * m[9] + m[8] * m[1] * m[6] - m[8] * m[2] * m[5];
    det = m[0] * inv[0] + m[1] * inv[4] + m[2] * inv[8] + m[3] * inv[12];
    if (fabs(det) < 1e-20) {
        xm4_identity(o);
        return -1;
    }
    for (int i = 0; i < 16; i++)
        o[i] = inv[i] / det;
    return 0;
}

/* ----------------------------------------------------------- merged part */
typedef struct {
    int group;          /* scene node index, -1 none */
    int material;
    int nv, ni;
    double *pos;        /* nv*3 (game units) */
    float *nrm, *uv0;   /* nv*3, nv*2 (NULL when the parts have none) */
    uint16_t *joints;   /* nv*4 */
    float *weights;     /* nv*4 */
    int *idx;           /* ni */
} mpart;

static void mpart_free(mpart *p)
{
    free(p->pos);
    free(p->nrm);
    free(p->uv0);
    free(p->joints);
    free(p->weights);
    free(p->idx);
}

/* ------------------------------------------------------------ simplifier */
/* The attribute row of vertex i, as the Python dedupe sees it. */
static int vtx_cols(const mpart *p)
{
    return 3 + (p->nrm ? 3 : 0) + (p->uv0 ? 2 : 0) + 4 + 4;
}

static void vtx_row(const mpart *p, int i, double *r)
{
    int k = 0;
    for (int a = 0; a < 3; a++) r[k++] = p->pos[i * 3 + a];
    if (p->nrm) for (int a = 0; a < 3; a++) r[k++] = p->nrm[i * 3 + a];
    if (p->uv0) for (int a = 0; a < 2; a++) r[k++] = p->uv0[i * 2 + a];
    for (int a = 0; a < 4; a++) r[k++] = p->joints[i * 4 + a];
    for (int a = 0; a < 4; a++) r[k++] = p->weights[i * 4 + a];
}

static const double *sRows;
static int sCols;
static int row_cmp(const void *a, const void *b)
{
    int x = *(const int *)a, y = *(const int *)b;
    const double *rx = sRows + (size_t)x * sCols, *ry = sRows + (size_t)y * sCols;
    for (int k = 0; k < sCols; k++)
        if (rx[k] != ry[k])
            return rx[k] < ry[k] ? -1 : 1;
    return x - y;
}

/* Unique rows (rounded to `dec` places) of an nv x cols table: the id of each
 * row, numbered in sorted order; returns the count. */
static int unique_rows(double *rows, int nv, int cols, int dec, int *id, int *first)
{
    double f = pow(10, dec);
    for (size_t i = 0; i < (size_t)nv * cols; i++)
        rows[i] = nearbyint(rows[i] * f) / f;
    int *ord = xmalloc(sizeof(int) * (size_t)(nv + 1));
    for (int i = 0; i < nv; i++)
        ord[i] = i;
    sRows = rows;
    sCols = cols;
    qsort(ord, (size_t)nv, sizeof(int), row_cmp);
    int n = 0;
    for (int i = 0; i < nv; i++) {
        if (i == 0 || memcmp(rows + (size_t)ord[i] * cols, rows + (size_t)ord[i - 1] * cols, sizeof(double) * (size_t)cols)) {
            if (first)
                first[n] = ord[i];
            n++;
        }
        id[ord[i]] = n - 1;
    }
    free(ord);
    return n;
}

/* Vertices identical in every attribute become one. */
static void dedupe(mpart *p)
{
    int cols = vtx_cols(p);
    double *rows = xmalloc(sizeof(double) * (size_t)p->nv * (size_t)cols);
    for (int i = 0; i < p->nv; i++)
        vtx_row(p, i, rows + (size_t)i * cols);
    int *id = xmalloc(sizeof(int) * (size_t)(p->nv + 1)), *first = xmalloc(sizeof(int) * (size_t)(p->nv + 1));
    int n = unique_rows(rows, p->nv, cols, 6, id, first);
    mpart q = *p;
    q.nv = n;
    q.pos = xmalloc(sizeof(double) * (size_t)n * 3);
    q.nrm = p->nrm ? xmalloc(sizeof(float) * (size_t)n * 3) : NULL;
    q.uv0 = p->uv0 ? xmalloc(sizeof(float) * (size_t)n * 2) : NULL;
    q.joints = xmalloc(sizeof(uint16_t) * (size_t)n * 4);
    q.weights = xmalloc(sizeof(float) * (size_t)n * 4);
    for (int i = 0; i < n; i++) {
        int s = first[i];
        memcpy(q.pos + i * 3, p->pos + s * 3, sizeof(double) * 3);
        if (q.nrm) memcpy(q.nrm + i * 3, p->nrm + s * 3, sizeof(float) * 3);
        if (q.uv0) memcpy(q.uv0 + i * 2, p->uv0 + s * 2, sizeof(float) * 2);
        memcpy(q.joints + i * 4, p->joints + s * 4, sizeof(uint16_t) * 4);
        memcpy(q.weights + i * 4, p->weights + s * 4, sizeof(float) * 4);
    }
    q.idx = xmalloc(sizeof(int) * (size_t)p->ni);
    for (int i = 0; i < p->ni; i++)
        q.idx[i] = id[p->idx[i]];
    free(rows);
    free(id);
    free(first);
    mpart_free(p);
    *p = q;
}

typedef struct {
    int *v;
    int n, cap;
} iset;

static void iset_add(iset *s, int x)
{
    for (int i = 0; i < s->n; i++)
        if (s->v[i] == x)
            return;
    if (s->n == s->cap) {
        s->cap = s->cap ? s->cap * 2 : 8;
        s->v = xrealloc(s->v, sizeof(int) * (size_t)s->cap);
    }
    s->v[s->n++] = x;
}

static void iset_del(iset *s, int x)
{
    for (int i = 0; i < s->n; i++)
        if (s->v[i] == x) {
            s->v[i] = s->v[--s->n];
            return;
        }
}

static int iset_has(const iset *s, int x)
{
    for (int i = 0; i < s->n; i++)
        if (s->v[i] == x)
            return 1;
    return 0;
}

typedef struct {
    double c;
    int a, b;
    int va, vb;
} hent;

static int hless(const hent *x, const hent *y)
{
    if (x->c != y->c) return x->c < y->c;
    if (x->a != y->a) return x->a < y->a;
    if (x->b != y->b) return x->b < y->b;
    if (x->va != y->va) return x->va < y->va;
    return x->vb < y->vb;
}

typedef struct {
    hent *h;
    int n, cap;
} heap;

static void heap_push(heap *q, hent e)
{
    if (q->n == q->cap) {
        q->cap = q->cap ? q->cap * 2 : 1024;
        q->h = xrealloc(q->h, sizeof(hent) * (size_t)q->cap);
    }
    int i = q->n++;
    q->h[i] = e;
    while (i > 0) {
        int p = (i - 1) / 2;
        if (!hless(&q->h[i], &q->h[p]))
            break;
        hent t = q->h[i];
        q->h[i] = q->h[p];
        q->h[p] = t;
        i = p;
    }
}

static hent heap_pop(heap *q)
{
    hent top = q->h[0];
    q->h[0] = q->h[--q->n];
    int i = 0;
    for (;;) {
        int l = 2 * i + 1, r = l + 1, m = i;
        if (l < q->n && hless(&q->h[l], &q->h[m])) m = l;
        if (r < q->n && hless(&q->h[r], &q->h[m])) m = r;
        if (m == i)
            break;
        hent t = q->h[i];
        q->h[i] = q->h[m];
        q->h[m] = t;
        i = m;
    }
    return top;
}

typedef struct {
    mpart *p;
    int ntri, *tris;      /* wedge triples */
    unsigned char *alive;
    int *pid, npid;
    double *pos;          /* npid*3 */
    double *Q;            /* npid*16 */
    double *W;            /* npid*njoints */
    int njoints;
    iset *T;              /* npid: triangles touching */
    unsigned char *border;
    int *ver;
    double scale;
    int live;
    heap hp;
} simp;

static void tpids(const simp *S, int t, int o[3])
{
    for (int k = 0; k < 3; k++)
        o[k] = S->pid[S->tris[t * 3 + k]];
}

static void nbrs(const simp *S, int a, iset *out)
{
    out->n = 0;
    for (int i = 0; i < S->T[a].n; i++) {
        int tp[3];
        tpids(S, S->T[a].v[i], tp);
        for (int k = 0; k < 3; k++)
            if (tp[k] != a)
                iset_add(out, tp[k]);
    }
}

/* An edge with one triangle on it: the mesh's open border. */
static int border_edge(const simp *S, int a, int b)
{
    int n = 0;
    for (int i = 0; i < S->T[a].n; i++) {
        int q[3];
        tpids(S, S->T[a].v[i], q);
        n += q[0] == b || q[1] == b || q[2] == b;
    }
    return n == 1;
}

/* A border vertex moves only along its border: the border's own planes in
 * the quadric keep the outline, and a model made of many open pieces (a
 * magnet's plates, a Groudon's) would otherwise keep every one of them. */
static int cost(const simp *S, int a, int b, double *c)
{
    if (S->border[a] && !(S->border[b] && border_edge(S, a, b)))
        return 0;
    double v[4] = {S->pos[b * 3], S->pos[b * 3 + 1], S->pos[b * 3 + 2], 1}, q = 0;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            q += v[i] * (S->Q[a * 16 + i * 4 + j] + S->Q[b * 16 + i * 4 + j]) * v[j];
    double dd = 0, ee = 0;
    for (int k = 0; k < S->njoints; k++) {
        double d = S->W[(size_t)a * S->njoints + k] - S->W[(size_t)b * S->njoints + k];
        dd += d * d;
    }
    for (int k = 0; k < 3; k++) {
        double e = S->pos[a * 3 + k] - S->pos[b * 3 + k];
        ee += e * e;
    }
    *c = q + 0.5 * dd * ee + 1e-9 * ee / S->scale;
    return 1;
}

static void push(simp *S, int a, iset *tmp)
{
    nbrs(S, a, tmp);
    for (int i = 0; i < tmp->n; i++) {
        double c;
        int b = tmp->v[i];
        if (cost(S, a, b, &c)) {
            hent e = {c, a, b, S->ver[a], S->ver[b]};
            heap_push(&S->hp, e);
        }
    }
}

static void cross3(const double *a, const double *b, double *o)
{
    o[0] = a[1] * b[2] - a[2] * b[1];
    o[1] = a[2] * b[0] - a[0] * b[2];
    o[2] = a[0] * b[1] - a[1] * b[0];
}

static int try_collapse(simp *S, int a, int b, iset *na, iset *nb)
{
    int shared[64], ns = 0;
    for (int i = 0; i < S->T[a].n; i++) {
        int tp[3], t = S->T[a].v[i];
        tpids(S, t, tp);
        if ((tp[0] == b || tp[1] == b || tp[2] == b) && ns < 64)
            shared[ns++] = t;
    }
    if (!ns)
        return 0;
    nbrs(S, a, na);
    nbrs(S, b, nb);
    int common = 0;
    for (int i = 0; i < na->n; i++)
        common += iset_has(nb, na->v[i]);
    /* the link condition counts the edge's opposite vertices, not its
     * triangles: a double-sided surface carries each triangle twice, front
     * and back on the same positions, and is one manifold all the same */
    int third[64], nthird = 0;
    for (int i = 0; i < ns; i++) {
        int tp[3], x;
        tpids(S, shared[i], tp);
        x = tp[0] != a && tp[0] != b ? tp[0] : tp[1] != a && tp[1] != b ? tp[1] : tp[2];
        int seen = 0;
        for (int j = 0; j < nthird; j++)
            seen |= third[j] == x;
        if (!seen)
            third[nthird++] = x;
    }
    if (common != nthird)
        return 0;
    /* each wedge of a maps to b's wedge in a triangle they share */
    int wa[64], wb[64], nm = 0;
    for (int i = 0; i < ns; i++) {
        int *t = &S->tris[shared[i] * 3], x = -1, y = -1;
        for (int k = 0; k < 3; k++) {
            if (S->pid[t[k]] == a) x = t[k];
            if (S->pid[t[k]] == b) y = t[k];
        }
        int j;
        for (j = 0; j < nm; j++)
            if (wa[j] == x)
                break;
        if (j < nm) {
            if (wb[j] != y)
                return 0;
        } else {
            wa[nm] = x;
            wb[nm++] = y;
        }
    }
    /* a wedge of a in no shared triangle goes to b's wedge with the same
     * UV: they differ in the normal alone, a hard edge (a flat-shaded ribbon
     * is nothing but), not a texture seam, which keeps its own UVs apart */
    for (int i = 0; i < S->T[a].n; i++) {
        int *t = &S->tris[S->T[a].v[i] * 3];
        for (int k = 0; k < 3; k++)
            if (S->pid[t[k]] == a) {
                int j;
                for (j = 0; j < nm; j++)
                    if (wa[j] == t[k])
                        break;
                if (j < nm)
                    continue;
                if (nm >= 64 || !S->p->uv0)
                    return 0;
                int best = -1;
                for (int q = 0; q < S->T[b].n && best < 0; q++) {
                    int *u = &S->tris[S->T[b].v[q] * 3];
                    for (int k2 = 0; k2 < 3; k2++)
                        if (S->pid[u[k2]] == b &&
                            fabsf(S->p->uv0[u[k2] * 2] - S->p->uv0[t[k] * 2]) < 1e-4f &&
                            fabsf(S->p->uv0[u[k2] * 2 + 1] - S->p->uv0[t[k] * 2 + 1]) < 1e-4f) {
                            best = u[k2];
                            break;
                        }
                }
                if (best < 0)
                    return 0;
                wa[nm] = t[k];
                wb[nm++] = best;
            }
    }
    /* no fold-over or sliver */
    for (int i = 0; i < S->T[a].n; i++) {
        int t = S->T[a].v[i], tp[3], sh = 0;
        for (int j = 0; j < ns; j++)
            sh |= shared[j] == t;
        if (sh)
            continue;
        tpids(S, t, tp);
        double p[3][3], q[3][3], e1[3], e2[3], n0[3], n1[3];
        for (int k = 0; k < 3; k++)
            for (int c = 0; c < 3; c++) {
                p[k][c] = S->pos[tp[k] * 3 + c];
                q[k][c] = tp[k] == a ? S->pos[b * 3 + c] : p[k][c];
            }
        for (int c = 0; c < 3; c++) { e1[c] = p[1][c] - p[0][c]; e2[c] = p[2][c] - p[0][c]; }
        cross3(e1, e2, n0);
        for (int c = 0; c < 3; c++) { e1[c] = q[1][c] - q[0][c]; e2[c] = q[2][c] - q[0][c]; }
        cross3(e1, e2, n1);
        double l0 = sqrt(n0[0] * n0[0] + n0[1] * n0[1] + n0[2] * n0[2]);
        double l1 = sqrt(n1[0] * n1[0] + n1[1] * n1[1] + n1[2] * n1[2]);
        double d = n0[0] * n1[0] + n0[1] * n1[1] + n0[2] * n1[2];
        if (l1 < 1e-12 || (l0 > 1e-12 && d < 0.3 * l0 * l1))
            return 0;
    }
    /* apply */
    int *ta = xmalloc(sizeof(int) * (size_t)(S->T[a].n + 1)), nta = S->T[a].n;
    memcpy(ta, S->T[a].v, sizeof(int) * (size_t)nta);
    for (int i = 0; i < nta; i++) {
        int t = ta[i], sh = 0;
        for (int j = 0; j < ns; j++)
            sh |= shared[j] == t;
        if (sh) {
            int tp[3];
            S->alive[t] = 0;
            S->live--;
            tpids(S, t, tp);
            for (int k = 0; k < 3; k++)
                iset_del(&S->T[tp[k]], t);
        } else {
            int *w = &S->tris[t * 3];
            for (int k = 0; k < 3; k++)
                if (S->pid[w[k]] == a)
                    for (int j = 0; j < nm; j++)
                        if (wa[j] == w[k]) {
                            w[k] = wb[j];
                            break;
                        }
            iset_add(&S->T[b], t);
        }
    }
    free(ta);
    S->T[a].n = 0;
    for (int i = 0; i < 16; i++)
        S->Q[b * 16 + i] += S->Q[a * 16 + i];
    return 1;
}

/* Down to `target` triangles, or as far as seams and borders allow. */
static void simplify(mpart *p, int target, int njoints)
{
    dedupe(p);
    simp S;
    memset(&S, 0, sizeof S);
    S.p = p;
    S.njoints = njoints;
    S.ntri = p->ni / 3;
    S.tris = p->idx;
    S.alive = xmalloc((size_t)S.ntri + 1);
    memset(S.alive, 1, (size_t)S.ntri);
    S.live = S.ntri;
    /* wedge -> position id */
    double *rows = xmalloc(sizeof(double) * (size_t)p->nv * 3);
    memcpy(rows, p->pos, sizeof(double) * (size_t)p->nv * 3);
    S.pid = xmalloc(sizeof(int) * (size_t)(p->nv + 1));
    S.npid = unique_rows(rows, p->nv, 3, 5, S.pid, NULL);
    free(rows);
    S.pos = xmalloc(sizeof(double) * (size_t)S.npid * 3);
    for (int w = 0; w < p->nv; w++)
        memcpy(S.pos + S.pid[w] * 3, p->pos + w * 3, sizeof(double) * 3);
    S.W = xmalloc(sizeof(double) * (size_t)S.npid * (size_t)njoints);
    int *share = xmalloc(sizeof(int) * (size_t)(S.npid + 1));
    for (int w = 0; w < p->nv; w++)
        share[S.pid[w]]++;
    for (int w = 0; w < p->nv; w++)
        for (int k = 0; k < 4; k++)
            if (p->joints[w * 4 + k] < njoints)
                S.W[(size_t)S.pid[w] * njoints + p->joints[w * 4 + k]] += p->weights[w * 4 + k] / share[S.pid[w]];
    free(share);
    S.T = xmalloc(sizeof(iset) * (size_t)S.npid);
    for (int t = 0; t < S.ntri; t++)
        for (int k = 0; k < 3; k++)
            iset_add(&S.T[S.pid[S.tris[t * 3 + k]]], t);
    /* quadrics */
    S.Q = xmalloc(sizeof(double) * 16 * (size_t)S.npid);
    for (int t = 0; t < S.ntri; t++) {
        int tp[3];
        tpids(&S, t, tp);
        double *A = &S.pos[tp[0] * 3], *B = &S.pos[tp[1] * 3], *C = &S.pos[tp[2] * 3];
        double e1[3] = {B[0] - A[0], B[1] - A[1], B[2] - A[2]}, e2[3] = {C[0] - A[0], C[1] - A[1], C[2] - A[2]}, n[3];
        cross3(e1, e2, n);
        double ar = sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (ar < 1e-12)
            continue;
        for (int c = 0; c < 3; c++) n[c] /= ar;
        double pl[4] = {n[0], n[1], n[2], -(n[0] * A[0] + n[1] * A[1] + n[2] * A[2])};
        for (int k = 0; k < 3; k++)
            for (int i = 0; i < 4; i++)
                for (int j = 0; j < 4; j++)
                    S.Q[tp[k] * 16 + i * 4 + j] += pl[i] * pl[j] * ar;
    }
    /* open borders: a plane along each border edge, weighted heavily */
    S.border = xmalloc((size_t)S.npid + 1);
    for (int t = 0; t < S.ntri; t++) {
        int tp[3];
        tpids(&S, t, tp);
        for (int k = 0; k < 3; k++) {
            int a = tp[k], b = tp[(k + 1) % 3], cnt = 0;
            for (int i = 0; i < S.T[a].n; i++) {
                int q[3];
                tpids(&S, S.T[a].v[i], q);
                cnt += q[0] == b || q[1] == b || q[2] == b;
            }
            if (cnt != 1)
                continue;
            S.border[a] = S.border[b] = 1;
            double *P0 = &S.pos[tp[0] * 3], *P1 = &S.pos[tp[1] * 3], *P2 = &S.pos[tp[2] * 3];
            double e1[3] = {P1[0] - P0[0], P1[1] - P0[1], P1[2] - P0[2]}, e2[3] = {P2[0] - P0[0], P2[1] - P0[1], P2[2] - P0[2]};
            double n[3], e[3] = {S.pos[b * 3] - S.pos[a * 3], S.pos[b * 3 + 1] - S.pos[a * 3 + 1], S.pos[b * 3 + 2] - S.pos[a * 3 + 2]}, m[3];
            cross3(e1, e2, n);
            cross3(e, n, m);
            double ln = sqrt(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]);
            if (ln < 1e-12)
                continue;
            for (int c = 0; c < 3; c++) m[c] /= ln;
            double pl[4] = {m[0], m[1], m[2], -(m[0] * S.pos[a * 3] + m[1] * S.pos[a * 3 + 1] + m[2] * S.pos[a * 3 + 2])};
            double wgt = 1e3 * (e[0] * e[0] + e[1] * e[1] + e[2] * e[2]);
            /* each border edge is seen once, from its one triangle; the
             * Python walks edges once too */
            for (int i = 0; i < 4; i++)
                for (int j = 0; j < 4; j++) {
                    S.Q[a * 16 + i * 4 + j] += pl[i] * pl[j] * wgt;
                    S.Q[b * 16 + i * 4 + j] += pl[i] * pl[j] * wgt;
                }
        }
    }
    double lo[3] = {1e30, 1e30, 1e30}, hi[3] = {-1e30, -1e30, -1e30};
    for (int i = 0; i < S.npid; i++)
        for (int c = 0; c < 3; c++) {
            if (S.pos[i * 3 + c] < lo[c]) lo[c] = S.pos[i * 3 + c];
            if (S.pos[i * 3 + c] > hi[c]) hi[c] = S.pos[i * 3 + c];
        }
    S.scale = 0;
    for (int c = 0; c < 3; c++)
        if (hi[c] - lo[c] > S.scale)
            S.scale = hi[c] - lo[c];
    if (S.scale <= 0)
        S.scale = 1;
    S.ver = xmalloc(sizeof(int) * (size_t)(S.npid + 1));
    iset tmp = {0}, na = {0}, nb = {0};
    for (int a = 0; a < S.npid; a++)
        push(&S, a, &tmp);
    while (S.live > target && S.hp.n) {
        hent e = heap_pop(&S.hp);
        int a = e.a, b = e.b;
        if (e.va != S.ver[a] || e.vb != S.ver[b] || !S.T[a].n || !S.T[b].n)
            continue;
        if (!try_collapse(&S, a, b, &na, &nb))
            continue;
        S.ver[a]++;
        nbrs(&S, b, &tmp);
        iset_add(&tmp, b);
        int nt = tmp.n, *touched = xmalloc(sizeof(int) * (size_t)(nt + 1));
        memcpy(touched, tmp.v, sizeof(int) * (size_t)nt);
        for (int i = 0; i < nt; i++)
            S.ver[touched[i]]++;
        for (int i = 0; i < nt; i++)
            push(&S, touched[i], &tmp);
        free(touched);
    }
    /* keep the live triangles; renumber the vertices they use, in order */
    int nkeep = 0;
    int *used = xmalloc(sizeof(int) * (size_t)(p->nv + 1));
    for (int i = 0; i < p->nv; i++)
        used[i] = -1;
    for (int t = 0; t < S.ntri; t++)
        if (S.alive[t])
            for (int k = 0; k < 3; k++)
                used[S.tris[t * 3 + k]] = 1;
    int nv = 0;
    for (int i = 0; i < p->nv; i++)
        if (used[i] >= 0)
            used[i] = nv++;
    mpart q = *p;
    q.nv = nv;
    q.pos = xmalloc(sizeof(double) * (size_t)nv * 3);
    q.nrm = p->nrm ? xmalloc(sizeof(float) * (size_t)nv * 3) : NULL;
    q.uv0 = p->uv0 ? xmalloc(sizeof(float) * (size_t)nv * 2) : NULL;
    q.joints = xmalloc(sizeof(uint16_t) * (size_t)nv * 4);
    q.weights = xmalloc(sizeof(float) * (size_t)nv * 4);
    for (int i = 0; i < p->nv; i++) {
        int d = used[i];
        if (d < 0)
            continue;
        memcpy(q.pos + d * 3, p->pos + i * 3, sizeof(double) * 3);
        if (q.nrm) memcpy(q.nrm + d * 3, p->nrm + i * 3, sizeof(float) * 3);
        if (q.uv0) memcpy(q.uv0 + d * 2, p->uv0 + i * 2, sizeof(float) * 2);
        memcpy(q.joints + d * 4, p->joints + i * 4, sizeof(uint16_t) * 4);
        memcpy(q.weights + d * 4, p->weights + i * 4, sizeof(float) * 4);
    }
    q.idx = xmalloc(sizeof(int) * (size_t)(S.live * 3 + 1));
    for (int t = 0; t < S.ntri; t++)
        if (S.alive[t])
            for (int k = 0; k < 3; k++)
                q.idx[nkeep++] = used[S.tris[t * 3 + k]];
    q.ni = nkeep;
    free(used);
    for (int i = 0; i < S.npid; i++)
        free(S.T[i].v);
    free(S.T);
    free(S.alive);
    free(S.pid);
    free(S.pos);
    free(S.Q);
    free(S.W);
    free(S.border);
    free(S.ver);
    free(S.hp.h);
    free(tmp.v);
    free(na.v);
    free(nb.v);
    mpart_free(p);
    *p = q;
}

/* ------------------------------------------------------------- textures */
typedef struct {
    int src;            /* scene texture index */
    int w, h;
    uint8_t *rgba;
    int glow;           /* alpha taken from brightness (fire_material) */
} otex;

/* X draws a flame (the Fire* materials of the fire starters and their kin) as
 * a texture on black, added to what is behind it by the 3DS's combiner and a
 * stencil texture, tinted by its constant colours. The DS adds nothing, so
 * the flame takes its brightness as alpha -- the black clear, the core opaque
 * -- and a flame's colour ramp from it. */
static int fire_material(const xy_material *m)
{
    return !strncmp(m->name, "Fire", 4);
}

/* An overlay drawn with the white dummy texture (Golett's and Golurk's glow
 * lines, BodyInc/EyeInc) has no DS stage to glow with and would whiten the
 * body under it, so it is left out. */
static int dummy_material(const xy_material *m)
{
    return !strcmp(m->tex[0], "DummyTex");
}

/* Halve an image along the axes asked, averaging each 2x2 (or 2x1) box. */
static void halve(otex *t, int ax, int ay)
{
    int w = ax ? t->w / 2 : t->w, h = ay ? t->h / 2 : t->h;
    uint8_t *o = xmalloc((size_t)w * (size_t)h * 4);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            for (int c = 0; c < 4; c++) {
                int s = 0, n = 0;
                for (int dy = 0; dy <= ay; dy++)
                    for (int dx = 0; dx <= ax; dx++) {
                        s += t->rgba[(((size_t)(y * (ay + 1) + dy)) * (size_t)t->w + (size_t)(x * (ax + 1) + dx)) * 4 + (size_t)c];
                        n++;
                    }
                o[((size_t)y * (size_t)w + (size_t)x) * 4 + (size_t)c] = (uint8_t)((s + n / 2) / n);
            }
    free(t->rgba);
    t->rgba = o;
    t->w = w;
    t->h = h;
}

/* Halve the image that has kept the most of its texels (the largest on a
 * tie) until the set fits: texel density stays even across the model. */
static void fit_textures(otex *t, int n, int budget, const int *full)
{
    for (;;) {
        long tot = 0;
        for (int i = 0; i < n; i++)
            tot += (long)t[i].w * t[i].h;
        if (tot <= budget)
            return;
        int k = -1;
        double best = -1;
        long barea = -1;
        for (int i = 0; i < n; i++) {
            double kept = (double)t[i].w * t[i].h / full[i];
            long area = (long)t[i].w * t[i].h;
            if (kept > best || (kept == best && area > barea)) {
                best = kept;
                barea = area;
                k = i;
            }
        }
        if (k < 0 || (t[k].w <= 8 && t[k].h <= 8))
            return;
        if (t[k].w >= t[k].h)
            halve(&t[k], t[k].w > 8, 0);
        else
            halve(&t[k], 0, t[k].h > 8);
    }
}

/* ----------------------------------------------------------- glTF writer */
typedef struct {
    mk_buf bin, views, accs;
    int nviews, naccs;
} gw;

static int gw_blob(gw *g, const void *d, size_t n)
{
    buf_align(&g->bin, 4);
    /* %lu, not %zu: the Windows build's msvcrt has no z */
    buf_printf(&g->views, "%s{\"buffer\":0,\"byteOffset\":%lu,\"byteLength\":%lu}", g->nviews ? "," : "",
               (unsigned long)g->bin.n, (unsigned long)n);
    buf_put(&g->bin, d, n);
    return g->nviews++;
}

/* type: SCALAR VEC2 VEC3 VEC4 MAT4; ct: 5126 float, 5123 u16, 5125 u32 */
static int gw_acc(gw *g, const void *d, int count, int comps, int ct, int minmax)
{
    static const char *const tn[] = {"", "SCALAR", "VEC2", "VEC3", "VEC4"};
    size_t es = ct == 5126 || ct == 5125 ? 4 : 2;
    int v = gw_blob(g, d, (size_t)count * (size_t)comps * es);
    buf_printf(&g->accs, "%s{\"bufferView\":%d,\"componentType\":%d,\"count\":%d,\"type\":\"%s\"", g->naccs ? "," : "",
               v, ct, count, comps == 16 ? "MAT4" : tn[comps]);
    if (minmax && ct == 5126) {
        const float *f = d;
        for (int pass = 0; pass < 2; pass++) {
            buf_printf(&g->accs, ",\"%s\":[", pass ? "max" : "min");
            for (int c = 0; c < comps; c++) {
                float m = f[c];
                for (int i = 1; i < count; i++)
                    m = pass ? fmaxf(m, f[i * comps + c]) : fminf(m, f[i * comps + c]);
                buf_printf(&g->accs, "%s%.9g", c ? "," : "", m);
            }
            buf_printf(&g->accs, "]");
        }
    }
    buf_printf(&g->accs, "}");
    return g->naccs++;
}

static void json_str(mk_buf *b, const char *s, int cut)
{
    buf_u8(b, '"');
    for (int i = 0; s[i] && (cut <= 0 || i < cut); i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == '"' || c == '\\')
            buf_printf(b, "\\%c", c);
        else if (c < 0x20)
            buf_printf(b, "\\u%04x", c);
        else
            buf_u8(b, c);
    }
    buf_u8(b, '"');
}

/* pkmodel's KHR_texture_transform offset for an H3D Maya coordinate with
 * translation t (gltf.texture_transform, rotation 0). */
static void offset_of(const xy_coord *c, const float t[2], float o[2])
{
    o[0] = -c->scale[0] * t[0];
    o[1] = 1.0f - c->scale[1] + c->scale[1] * t[1];
}

/* ------------------------------------------------------------ nsbmd box */
static int mdl_info_at(const uint8_t *b, size_t n, size_t *info)
{
    if (n < 16 || memcmp(b, "BMD0", 4))
        return -1;
    int nblk = b[14] | b[15] << 8;
    for (int i = 0; i < nblk; i++) {
        size_t blk = (size_t)(b[16 + 4 * i] | b[17 + 4 * i] << 8 | b[18 + 4 * i] << 16 | (uint32_t)b[19 + 4 * i] << 24);
        if (blk + 16 > n || memcmp(b + blk, "MDL0", 4))
            continue;
        size_t d = blk + 8;
        size_t oe = (size_t)(b[d + 6] | b[d + 7] << 8);
        size_t mo = (size_t)(b[d + oe + 4] | b[d + oe + 5] << 8 | b[d + oe + 6] << 16 | (uint32_t)b[d + oe + 7] << 24);
        *info = blk + mo + 20;
        return *info + 64 <= n ? 0 : -1;
    }
    return -1;
}

static int write_file(const char *path, const void *d, size_t n)
{
    FILE *f = fopen(path, "wb");
    if (!f)
        return -1;
    int ok = fwrite(d, 1, n, f) == n;
    return fclose(f) == 0 && ok ? 0 : -1;
}

static uint8_t *read_file(const char *path, size_t *n)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    long l = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *p = l > 0 ? xmalloc((size_t)l) : NULL;
    if (p && fread(p, 1, (size_t)l, f) != (size_t)l) {
        free(p);
        p = NULL;
    }
    fclose(f);
    if (n)
        *n = p ? (size_t)l : 0;
    return p;
}

static void rot_nitro(int yaw, int pitch, double r[9])
{
    double a = yaw * 2 * XY_PI / 65536, b = pitch * 2 * XY_PI / 65536;
    double ry[9] = {cos(a), 0, -sin(a), 0, 1, 0, sin(a), 0, cos(a)};
    double rx[9] = {1, 0, 0, 0, cos(b), sin(b), 0, -sin(b), cos(b)};
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            double s = 0;
            for (int k = 0; k < 3; k++)
                s += ry[i * 3 + k] * rx[k * 3 + j];
            r[i * 3 + j] = s;
        }
}

/* ---------------------------------------------------------------- convert */
int xy_convert_battle(const xy_scene *sc, int dex, int form, const xy_budget *bud, const char *dir, char *err, size_t ec)
{
    int rc = -1, nb = sc->nbones, nm = 0, nt = 0;
    mpart *parts = NULL;
    otex *tex = NULL;
    int *texFull = NULL, *matOut = NULL, *texOf = NULL, *groupNode = NULL, *keep = NULL, *remap = NULL;
    int *jointRemap = NULL, *shown = NULL;
    double *world = NULL;
    gw g;
    mk_buf js = {0}, glb = {0};
    char work[1024], path[1200], name[32];
    memset(&g, 0, sizeof g);
    /* the files' stem: the species, and a form other than the first */
    if (form > 0)
        snprintf(name, sizeof name, "%d-%d", dex, form);
    else
        snprintf(name, sizeof name, "%d", dex);

    if (nb <= 0 || sc->nparts <= 0)
        ERR("species %d: no skinned model", dex);
    if (nb + sc->nnodes + 2 > 256)
        ERR("species %d: %d bones", dex, nb);

    /* ---- scale: centimetres, one metre a tile */
    double ylo = 0, yhi = -1e30;
    for (int i = 0; i < sc->nparts; i++)
        for (int v = 0; v < sc->parts[i].nv; v++) {
            double y = sc->parts[i].pos[v * 3 + 1];
            if (y < ylo) ylo = y;
            if (y > yhi) yhi = y;
        }
    double restH = yhi - ylo, k = bud->height > 0 && restH > 0 ? bud->height / restH : CM_TO_UNITS;

    /* ---- battle clips, and the groups anything shows */
    int nnode = sc->nnodes;
    shown = xmalloc(sizeof(int) * (size_t)(nnode + 1));
    for (int i = 0; i < nnode; i++)
        shown[i] = sc->nodeVisible[i];
    for (int a = 0; a < sc->nanims; a++) {
        const xy_anim *an = &sc->anims[a];
        if (strcmp(an->kind, "battle") || !an->visible)
            continue;
        for (int i = 0; i < nnode; i++)
            if (an->visible[i])
                for (int f = 0; f <= an->frames; f++)
                    shown[i] |= an->visible[i][f];
    }

    /* ---- merge per (group, material) */
    for (int i = 0; i < sc->nparts; i++) {
        const xy_part *sp = &sc->parts[i];
        int grp = -1;
        for (int q = 0; q < nnode; q++)
            if (!strcmp(sc->nodes[q], sp->node))
                grp = q;
        if (nnode && grp >= 0 && !shown[grp])
            continue;
        if (dummy_material(&sc->mats[sp->material]))
            continue;
        int m;
        for (m = 0; m < nm; m++)
            if (parts[m].group == grp && parts[m].material == sp->material)
                break;
        if (m == nm) {
            parts = xrealloc(parts, sizeof(mpart) * (size_t)(nm + 1));
            memset(&parts[nm], 0, sizeof(mpart));
            parts[nm].group = grp;
            parts[nm].material = sp->material;
            parts[nm].nrm = sp->nrm ? (float *)xmalloc(1) : NULL;
            parts[nm].uv0 = sp->uv0 ? (float *)xmalloc(1) : NULL;
            nm++;
        }
        mpart *p = &parts[m];
        if (!!p->nrm != !!sp->nrm || !!p->uv0 != !!sp->uv0)
            ERR("species %d: sub-meshes of %s differ in attributes", dex, sc->mats[sp->material].name);
        int base = p->nv, n = p->nv + sp->nv;
        p->pos = xrealloc(p->pos, sizeof(double) * (size_t)n * 3);
        for (int v = 0; v < sp->nv * 3; v++)
            p->pos[base * 3 + v] = sp->pos[v] * k;
        if (p->nrm) {
            p->nrm = xrealloc(p->nrm, sizeof(float) * (size_t)n * 3);
            memcpy(p->nrm + base * 3, sp->nrm, sizeof(float) * (size_t)sp->nv * 3);
        }
        if (p->uv0) {
            p->uv0 = xrealloc(p->uv0, sizeof(float) * (size_t)n * 2);
            memcpy(p->uv0 + base * 2, sp->uv0, sizeof(float) * (size_t)sp->nv * 2);
        }
        p->joints = xrealloc(p->joints, sizeof(uint16_t) * (size_t)n * 4);
        memcpy(p->joints + base * 4, sp->joints, sizeof(uint16_t) * (size_t)sp->nv * 4);
        p->weights = xrealloc(p->weights, sizeof(float) * (size_t)n * 4);
        memcpy(p->weights + base * 4, sp->weights, sizeof(float) * (size_t)sp->nv * 4);
        p->idx = xrealloc(p->idx, sizeof(int) * (size_t)(p->ni + sp->ni));
        for (int q = 0; q < sp->ni; q++)
            p->idx[p->ni + q] = (int)sp->idx[q] + base;
        p->ni += sp->ni;
        p->nv = n;
    }
    if (!nm)
        ERR("species %d: nothing drawn", dex);

    /* ---- simplify: the ratio whose floored targets fill the budget, the
     * largest part last taking what the others left */
    {
        long small = 0;
        for (int i = 0; i < nm; i++)
            if (parts[i].ni / 3 <= KEEP_WHOLE)
                small += parts[i].ni / 3;
        double lo = 0, hi = 1;
        for (int it = 0; it < 40; it++) {
            double mid = (lo + hi) / 2;
            long sum = small;
            for (int i = 0; i < nm; i++) {
                int n3 = parts[i].ni / 3;
                if (n3 > KEEP_WHOLE) {
                    long t = lround(n3 * mid);
                    sum += t > KEEP_WHOLE ? t : KEEP_WHOLE;
                }
            }
            if (sum > bud->tris) hi = mid; else lo = mid;
        }
        int *order = xmalloc(sizeof(int) * (size_t)nm);
        for (int i = 0; i < nm; i++)
            order[i] = i;
        for (int i = 0; i < nm; i++)          /* by size, stable */
            for (int j = i + 1; j < nm; j++)
                if (parts[order[j]].ni < parts[order[i]].ni) {
                    int t = order[i];
                    order[i] = order[j];
                    order[j] = t;
                }
        long done = 0;
        for (int oi = 0; oi < nm; oi++) {
            mpart *p = &parts[order[oi]];
            int n3 = p->ni / 3, tgt = n3;
            if (n3 > KEEP_WHOLE) {
                long t = lround(n3 * lo);
                tgt = t > KEEP_WHOLE ? (int)t : KEEP_WHOLE;
                if (oi == nm - 1) {
                    /* what the others did not use, but never less than its
                     * own share: one that stalled is not this one's debt */
                    long rest = bud->tris - done;
                    if (rest < tgt)
                        rest = tgt;
                    tgt = rest > KEEP_WHOLE ? (int)rest : KEEP_WHOLE;
                }
            }
            simplify(p, tgt, nb);
            done += p->ni / 3;
        }
        free(order);
    }

    /* ---- skeleton, past NitroSystem's 64 nodes (a nine-tailed skeleton
     * weights more than that): the lightest joint with no weighted joint
     * under it gives its vertices to its parent, until the rest fits beside
     * the mesh-group nodes. Its own motion is what is lost -- a tail tip's
     * last sway -- and nothing that is drawn at rest moves. */
    {
        int budget = NNS_MAX - 2;
        for (int q2 = 0; q2 < nnode; q2++)
            budget -= shown[q2] != 0;
        double *wsum = xmalloc(sizeof(double) * (size_t)(nb + 1));
        unsigned char *gone = xmalloc((size_t)nb + 1);
        for (;;) {
            int nweighted = 0, best = -1;
            memset(wsum, 0, sizeof(double) * (size_t)nb);
            for (int i = 0; i < nm; i++)
                for (int v = 0; v < parts[i].nv * 4; v++)
                    if (parts[i].weights[v] > 0 && parts[i].joints[v] < nb)
                        wsum[parts[i].joints[v]] += parts[i].weights[v];
            /* what pruning below will keep: weighted joints and their
             * ancestors */
            unsigned char *need = xmalloc((size_t)nb + 1);
            for (int b = 0; b < nb; b++)
                if (wsum[b] > 0)
                    for (int x = b; x >= 0 && !need[x]; x = sc->bones[x].parent)
                        need[x] = 1;
            for (int b = 0; b < nb; b++)
                nweighted += need[b];
            if (nweighted <= budget) {
                free(need);
                break;
            }
            for (int b = 0; b < nb; b++) {
                if (wsum[b] <= 0 || sc->bones[b].parent < 0)
                    continue;
                int leaf = 1;
                for (int c = 0; c < nb && leaf; c++)
                    if (sc->bones[c].parent == b && need[c])
                        leaf = 0;
                if (leaf && (best < 0 || wsum[b] < wsum[best]))
                    best = b;
            }
            free(need);
            if (best < 0)
                break;
            int par = sc->bones[best].parent;
            for (int i = 0; i < nm; i++)
                for (int v = 0; v < parts[i].nv; v++) {
                    uint16_t *J = &parts[i].joints[v * 4];
                    float *W = &parts[i].weights[v * 4];
                    int from = -1, to = -1;
                    for (int c = 0; c < 4; c++) {
                        if (W[c] > 0 && J[c] == best) from = c;
                        if (W[c] > 0 && J[c] == par) to = c;
                    }
                    if (from < 0)
                        continue;
                    if (to >= 0) {
                        W[to] += W[from];
                        W[from] = 0;
                        J[from] = 0;
                    } else {
                        J[from] = (uint16_t)par;
                    }
                }
            gone[best] = 1;
        }
        free(wsum);
        free(gone);
    }

    /* ---- weights the DS can share: at most three joints a vertex, in
     * sixteenths. X weights every vertex its own blend, and each distinct
     * blend is a NODEMIX the stack must hold while its shape draws, so
     * without this a long blended body (a snake) splits into a hundred
     * shapes. The largest remainders keep each vertex's sum at one. */
    for (int i = 0; i < nm; i++)
        for (int v = 0; v < parts[i].nv; v++) {
            uint16_t *J = &parts[i].joints[v * 4];
            float *W = &parts[i].weights[v * 4];
            int ord4[4] = {0, 1, 2, 3}, q[4] = {0, 0, 0, 0}, tot = 0;
            double sum = 0, rem[4] = {0, 0, 0, 0};
            for (int a2 = 0; a2 < 4; a2++)
                for (int b2 = a2 + 1; b2 < 4; b2++)
                    if (W[ord4[b2]] > W[ord4[a2]]) {
                        int t = ord4[a2];
                        ord4[a2] = ord4[b2];
                        ord4[b2] = t;
                    }
            for (int c = 0; c < 3; c++)
                sum += W[ord4[c]] > 0 ? W[ord4[c]] : 0;
            if (sum <= 0)
                continue;
            for (int c = 0; c < 3; c++) {
                double x = (W[ord4[c]] > 0 ? W[ord4[c]] : 0) / sum * 16;
                q[c] = (int)x;
                rem[c] = x - q[c];
                tot += q[c];
            }
            while (tot < 16) {
                int m = 0;
                for (int c = 1; c < 3; c++)
                    if (rem[c] > rem[m])
                        m = c;
                q[m]++;
                rem[m] = -1;
                tot++;
            }
            float nw[4] = {0, 0, 0, 0};
            uint16_t nj[4] = {0, 0, 0, 0};
            for (int c = 0, o = 0; c < 3; c++)
                if (q[c] > 0) {
                    nw[o] = q[c] / 16.0f;
                    nj[o] = J[ord4[c]];
                    o++;
                }
            memcpy(W, nw, sizeof nw);
            memcpy(J, nj, sizeof nj);
        }

    /* ---- triangles in the order of the joints they hang on: modelkit fills
     * a shape triangle by triangle until its matrix slots run out, so
     * neighbours that share their envelopes make few shapes and a mesh that
     * wanders between them makes a hundred (NitroSystem draws 64) */
    for (int i = 0; i < nm; i++) {
        mpart *p = &parts[i];
        int nt3 = p->ni / 3;
        double *key = xmalloc(sizeof(double) * (size_t)(nt3 + 1));
        int *ord = xmalloc(sizeof(int) * (size_t)(nt3 + 1)), *nidx = xmalloc(sizeof(int) * (size_t)(p->ni + 1));
        for (int t = 0; t < nt3; t++) {
            /* the heaviest joint of the triangle first, then the next */
            double w[2] = {0, 0};
            int j[2] = {0, 0};
            for (int k2 = 0; k2 < 3; k2++)
                for (int c = 0; c < 4; c++) {
                    int v = p->idx[t * 3 + k2];
                    float wt = p->weights[v * 4 + c];
                    int jt = p->joints[v * 4 + c];
                    if (wt <= 0)
                        continue;
                    if (wt > w[0] && jt != j[0]) { w[1] = w[0]; j[1] = j[0]; w[0] = wt; j[0] = jt; }
                    else if (jt != j[0] && wt > w[1]) { w[1] = wt; j[1] = jt; }
                }
            key[t] = j[0] * 1024.0 + j[1];
            ord[t] = t;
        }
        for (int a2 = 1; a2 < nt3; a2++) {      /* insertion sort: stable */
            int x = ord[a2], b2 = a2 - 1;
            while (b2 >= 0 && key[ord[b2]] > key[x]) {
                ord[b2 + 1] = ord[b2];
                b2--;
            }
            ord[b2 + 1] = x;
        }
        for (int t = 0; t < nt3; t++)
            memcpy(&nidx[t * 3], &p->idx[ord[t] * 3], sizeof(int) * 3);
        free(p->idx);
        p->idx = nidx;
        free(key);
        free(ord);
    }

    /* ---- skeleton: a joint no kept vertex is weighted to, with no
     * weighted joint under it, goes */
    {
        unsigned char *need = xmalloc((size_t)nb + 1);
        for (int i = 0; i < nm; i++)
            for (int v = 0; v < parts[i].nv * 4; v++)
                if (parts[i].weights[v] > 0 && parts[i].joints[v] < nb)
                    for (int b = parts[i].joints[v]; b >= 0 && !need[b]; b = sc->bones[b].parent)
                        need[b] = 1;
        keep = xmalloc(sizeof(int) * (size_t)(nb + 1));
        remap = xmalloc(sizeof(int) * (size_t)(nb + 1));
        int nk = 0;
        for (int b = 0; b < nb; b++) {
            remap[b] = -1;
            if (need[b] || sc->bones[b].parent < 0)
                remap[b] = nk, keep[nk++] = b;
        }
        free(need);
        /* glTF joints index the skin's joint list, which is the kept bones */
        jointRemap = remap;
        for (int i = 0; i < nm; i++)
            for (int v = 0; v < parts[i].nv * 4; v++)
                parts[i].joints[v] = parts[i].weights[v] > 0 && remap[parts[i].joints[v]] >= 0
                                         ? (uint16_t)remap[parts[i].joints[v]] : 0;
        nb = nk;
    }

    /* ---- textures: base colour only */
    matOut = xmalloc(sizeof(int) * (size_t)(sc->nmats + 1));
    texOf = xmalloc(sizeof(int) * (size_t)(sc->nmats + 1));
    for (int i = 0; i < sc->nmats; i++)
        matOut[i] = -1, texOf[i] = -1;
    for (int i = 0; i < nm; i++) {
        const xy_material *M = &sc->mats[parts[i].material];
        if (!M->tex[0][0])
            continue;
        int ti = -1;
        for (int q = 0; q < sc->ntexs; q++)
            if (!strcmp(sc->texs[q].name, M->tex[0]))
                ti = q;
        if (ti < 0)
            continue;
        int o;
        for (o = 0; o < nt; o++)
            if (tex[o].src == ti)
                break;
        if (o == nt) {
            tex = xrealloc(tex, sizeof(otex) * (size_t)(nt + 1));
            texFull = xrealloc(texFull, sizeof(int) * (size_t)(nt + 1));
            tex[nt].src = ti;
            tex[nt].w = sc->texs[ti].w;
            tex[nt].h = sc->texs[ti].h;
            tex[nt].rgba = xmalloc((size_t)tex[nt].w * (size_t)tex[nt].h * 4);
            memcpy(tex[nt].rgba, sc->texs[ti].rgba, (size_t)tex[nt].w * (size_t)tex[nt].h * 4);
            texFull[nt] = tex[nt].w * tex[nt].h;
            tex[nt].glow = fire_material(M);
            if (tex[nt].glow)
                for (size_t q = 0; q < (size_t)tex[nt].w * (size_t)tex[nt].h; q++) {
                    uint8_t *px = &tex[nt].rgba[q * 4], mx = px[0];
                    if (px[1] > mx) mx = px[1];
                    if (px[2] > mx) mx = px[2];
                    /* X tints the grey flame in its combiner; here a flame's
                     * own ramp, orange at the edge to yellow at the core */
                    double v = mx / 255.0;
                    px[0] = 255;
                    px[1] = (uint8_t)(90 + 150 * v);
                    px[2] = (uint8_t)(20 + 120 * v * v);
                    px[3] = mx;
                }
            nt++;
        }
        texOf[parts[i].material] = o;
    }
    fit_textures(tex, nt, bud->texels, texFull);

    /* ---- the glTF */
    world = xmalloc(sizeof(double) * 16 * (size_t)(sc->nbones + 1));
    {
        float *wf = xmalloc(sizeof(float) * 16 * (size_t)(sc->nbones + 1));
        xy_scene_world(sc, wf);
        for (int i = 0; i < sc->nbones * 16; i++)
            world[i] = wf[i];
        free(wf);
    }
    groupNode = xmalloc(sizeof(int) * (size_t)(nnode + 1));
    buf_printf(&js, "{\"asset\":{\"version\":\"2.0\",\"generator\":\"xymodel\"},"
                    "\"extensionsUsed\":[\"KHR_texture_transform\",\"KHR_animation_pointer\",\"KHR_node_visibility\"],"
                    "\"scene\":0,\"nodes\":[");
    int nnodesOut = 0, rootNode = -1;
    /* bones */
    for (int i = 0; i < nb; i++) {
        const xy_bone *B = &sc->bones[keep[i]];
        float q[4];
        xy_euler_to_quat(B->r, q);
        buf_printf(&js, "%s{\"name\":", nnodesOut ? "," : "");
        json_str(&js, B->name, 0);
        buf_printf(&js, ",\"translation\":[%.9g,%.9g,%.9g],\"rotation\":[%.9g,%.9g,%.9g,%.9g],\"scale\":[%.9g,%.9g,%.9g]",
                   B->t[0] * k, B->t[1] * k, B->t[2] * k, q[0], q[1], q[2], q[3], B->s[0], B->s[1], B->s[2]);
        int first = 1;
        for (int c = 0; c < nb; c++)
            if (sc->bones[keep[c]].parent == keep[i]) {
                buf_printf(&js, "%s%d", first ? ",\"children\":[" : ",", c);
                first = 0;
            }
        /* mesh groups hang under the first root */
        if (B->parent < 0 && rootNode < 0) {
            rootNode = i;
            int gi = nb;
            for (int q2 = 0; q2 < nnode; q2++)
                if (shown[q2]) {
                    buf_printf(&js, "%s%d", first ? ",\"children\":[" : ",", gi++);
                    first = 0;
                }
        }
        if (!first)
            buf_printf(&js, "]");
        buf_printf(&js, "}");
        nnodesOut++;
    }
    for (int q2 = 0; q2 < nnode; q2++) {
        groupNode[q2] = -1;
        if (!shown[q2])
            continue;
        const char *gname = sc->nodes[q2];
        const char *u = strchr(gname, '_');
        if (u && strchr(u + 1, '_'))
            gname = strchr(u + 1, '_') + 1;
        buf_printf(&js, ",{\"name\":");
        json_str(&js, gname, 16);
        if (!sc->nodeVisible[q2])
            buf_printf(&js, ",\"extensions\":{\"KHR_node_visibility\":{\"visible\":false}}");
        buf_printf(&js, "}");
        groupNode[q2] = nnodesOut++;
    }
    /* mesh nodes */
    int meshNode0 = nnodesOut;
    for (int i = 0; i < nm; i++) {
        buf_printf(&js, ",{\"name\":\"m%d\",\"mesh\":%d,\"skin\":0", i, i);
        if (parts[i].group >= 0 && groupNode[parts[i].group] >= 0) {
            const char *gname = sc->nodes[parts[i].group];
            const char *u = strchr(gname, '_');
            if (u && strchr(u + 1, '_'))
                gname = strchr(u + 1, '_') + 1;
            buf_printf(&js, ",\"extras\":{\"nitro\":{\"nodeName\":");
            json_str(&js, gname, 16);
            buf_printf(&js, "}}");
        }
        buf_printf(&js, "}");
        nnodesOut++;
    }
    buf_printf(&js, "],\"scenes\":[{\"nodes\":[");
    {
        int first = 1;
        for (int i = 0; i < nb; i++)
            if (sc->bones[keep[i]].parent < 0) {
                buf_printf(&js, "%s%d", first ? "" : ",", i);
                first = 0;
            }
        for (int i = 0; i < nm; i++)
            buf_printf(&js, ",%d", meshNode0 + i);
    }
    buf_printf(&js, "]}]");
    /* skin */
    {
        float *ibm = xmalloc(sizeof(float) * 16 * (size_t)nb);
        for (int i = 0; i < nb; i++) {
            double inv[16];
            xm4_invert(&world[keep[i] * 16], inv);
            for (int c = 0; c < 16; c++)
                ibm[i * 16 + c] = (float)inv[c];
            ibm[i * 16 + 12] *= (float)k;
            ibm[i * 16 + 13] *= (float)k;
            ibm[i * 16 + 14] *= (float)k;
        }
        int a = gw_acc(&g, ibm, nb, 16, 5126, 0);
        free(ibm);
        buf_printf(&js, ",\"skins\":[{\"joints\":[");
        for (int i = 0; i < nb; i++)
            buf_printf(&js, "%s%d", i ? "," : "", i);
        buf_printf(&js, "],\"inverseBindMatrices\":%d", a);
        if (rootNode >= 0)
            buf_printf(&js, ",\"skeleton\":%d", rootNode);
        buf_printf(&js, "}]");
    }
    /* images, textures, samplers */
    buf_printf(&js, ",\"images\":[");
    for (int i = 0; i < nt; i++) {
        mk_buf png = {0};
        mk_png_encode(&png, tex[i].rgba, tex[i].w, tex[i].h);
        int v = gw_blob(&g, png.p, png.n);
        buf_free(&png);
        buf_printf(&js, "%s{\"name\":", i ? "," : "");
        json_str(&js, sc->texs[tex[i].src].name, 16);
        /* a flame's soft alpha is modelkit's to encode (A3I5/A5I3): a forced
         * palette format keeps only colour 0 clear */
        if (tex[i].glow)
            buf_printf(&js, ",\"mimeType\":\"image/png\",\"bufferView\":%d}", v);
        else
            buf_printf(&js, ",\"mimeType\":\"image/png\",\"bufferView\":%d,\"extras\":{\"nitro\":{\"format\":\"%s\"}}}", v,
                       bud->texfmt);
    }
    /* one texture and sampler per textured material, numbered in the order
     * the parts first use them */
    buf_printf(&js, "],\"samplers\":[");
    {
        int ns = 0, *order = xmalloc(sizeof(int) * (size_t)(nm + 1));
        for (int i = 0; i < nm; i++) {
            int m = parts[i].material;
            if (texOf[m] < 0 || matOut[m] >= 0)
                continue;
            matOut[m] = ns;   /* its texture index, until materials are numbered */
            order[ns] = m;
            buf_printf(&js, "%s{\"wrapS\":%d,\"wrapT\":%d,\"magFilter\":9729,\"minFilter\":9987}", ns ? "," : "",
                       sc->mats[m].wrap[0][0], sc->mats[m].wrap[0][1]);
            ns++;
        }
        buf_printf(&js, "],\"textures\":[");
        for (int i = 0; i < ns; i++)
            buf_printf(&js, "%s{\"source\":%d,\"sampler\":%d}", i ? "," : "", texOf[order[i]], i);
        free(order);
    }
    /* materials, in the order parts first use them */
    int *texIdx = xmalloc(sizeof(int) * (size_t)(sc->nmats + 1)), nmo = 0;
    for (int m = 0; m < sc->nmats; m++)
        texIdx[m] = matOut[m], matOut[m] = -1;
    buf_printf(&js, "],\"materials\":[");
    for (int i = 0; i < nm; i++) {
        int m = parts[i].material;
        if (matOut[m] >= 0)
            continue;
        const xy_material *M = &sc->mats[m];
        matOut[m] = nmo;
        buf_printf(&js, "%s{\"name\":", nmo ? "," : "");
        json_str(&js, M->name, 16);
        if (M->alphaMode == 2 || fire_material(M))
            buf_printf(&js, ",\"alphaMode\":\"BLEND\"");
        else if (M->alphaMode == 1)
            buf_printf(&js, ",\"alphaMode\":\"MASK\",\"alphaCutoff\":%.6g", M->alphaCutoff);
        if (M->doubleSided)
            buf_printf(&js, ",\"doubleSided\":true");
        buf_printf(&js, ",\"pbrMetallicRoughness\":{\"metallicFactor\":0,\"roughnessFactor\":1");
        if (texIdx[m] >= 0) {
            float off[2];
            offset_of(&M->coord[0], M->coord[0].translation, off);
            buf_printf(&js, ",\"baseColorTexture\":{\"index\":%d", texIdx[m]);
            if (off[0] != 0 || off[1] != 0 || M->coord[0].scale[0] != 1 || M->coord[0].scale[1] != 1)
                buf_printf(&js, ",\"extensions\":{\"KHR_texture_transform\":{\"offset\":[%.9g,%.9g],\"scale\":[%.9g,%.9g]}}",
                           off[0], off[1], M->coord[0].scale[0], M->coord[0].scale[1]);
            buf_printf(&js, "}");
        }
        buf_printf(&js, "}}");
        nmo++;
    }
    /* meshes */
    buf_printf(&js, "],\"meshes\":[");
    for (int i = 0; i < nm; i++) {
        mpart *p = &parts[i];
        float *pf = xmalloc(sizeof(float) * (size_t)p->nv * 3);
        for (int v = 0; v < p->nv * 3; v++)
            pf[v] = (float)p->pos[v];
        uint32_t *ix = xmalloc(sizeof(uint32_t) * (size_t)(p->ni + 1));
        for (int v = 0; v < p->ni; v++)
            ix[v] = (uint32_t)p->idx[v];
        int ai = gw_acc(&g, ix, p->ni, 1, 5125, 0);
        int ap = gw_acc(&g, pf, p->nv, 3, 5126, 1);
        int an = p->nrm ? gw_acc(&g, p->nrm, p->nv, 3, 5126, 0) : -1;
        int au = p->uv0 ? gw_acc(&g, p->uv0, p->nv, 2, 5126, 0) : -1;
        int aj = gw_acc(&g, p->joints, p->nv, 4, 5123, 0);
        int aw = gw_acc(&g, p->weights, p->nv, 4, 5126, 0);
        free(pf);
        free(ix);
        buf_printf(&js, "%s{\"name\":\"m%d\",\"primitives\":[{\"attributes\":{\"POSITION\":%d", i ? "," : "", i, ap);
        if (an >= 0) buf_printf(&js, ",\"NORMAL\":%d", an);
        if (au >= 0) buf_printf(&js, ",\"TEXCOORD_0\":%d", au);
        buf_printf(&js, ",\"JOINTS_0\":%d,\"WEIGHTS_0\":%d},\"indices\":%d,\"material\":%d}]}", aj, aw, ai,
                   matOut[p->material]);
    }
    buf_printf(&js, "]");
    /* animations: every battle clip */
    {
        int nan = 0;
        buf_printf(&js, ",\"animations\":[");
        for (int a = 0; a < sc->nanims; a++) {
            const xy_anim *an = &sc->anims[a];
            if (strcmp(an->kind, "battle"))
                continue;
            int F = an->frames + 1, moving = 0;
            for (int b = 0; b < nb && !moving; b++) {
                const xy_track *t = &an->bones[keep[b]];
                if (!t->present)
                    continue;
                const float *arr[3] = {t->t, t->r, t->s};
                int comps[3] = {3, 4, 3};
                for (int c = 0; c < 3 && !moving; c++)
                    for (int e = 0; e < comps[c] && !moving; e++) {
                        float lo = arr[c][e], hi = lo;
                        for (int f = 1; f < F; f++) {
                            lo = fminf(lo, arr[c][f * comps[c] + e]);
                            hi = fmaxf(hi, arr[c][f * comps[c] + e]);
                        }
                        moving = hi - lo > 1e-5f;
                    }
            }
            mk_buf ch = {0}, sm = {0};
            int nch = 0;
            float *times = xmalloc(sizeof(float) * (size_t)F);
            for (int f = 0; f < F; f++)
                times[f] = (float)f / 30.0f;
            int ta = -1;
            if (moving)
                for (int b = 0; b < nb; b++) {
                    const xy_track *t = &an->bones[keep[b]];
                    if (!t->present)
                        continue;
                    if (ta < 0)
                        ta = gw_acc(&g, times, F, 1, 5126, 1);
                    float *tr = xmalloc(sizeof(float) * (size_t)F * 3);
                    for (int f = 0; f < F * 3; f++)
                        tr[f] = (float)(t->t[f] * k);
                    int outs[3] = {gw_acc(&g, tr, F, 3, 5126, 0), gw_acc(&g, t->r, F, 4, 5126, 0),
                                   gw_acc(&g, t->s, F, 3, 5126, 0)};
                    free(tr);
                    static const char *const paths[3] = {"translation", "rotation", "scale"};
                    for (int c = 0; c < 3; c++) {
                        buf_printf(&sm, "%s{\"input\":%d,\"output\":%d,\"interpolation\":\"LINEAR\"}", nch ? "," : "", ta, outs[c]);
                        buf_printf(&ch, "%s{\"sampler\":%d,\"target\":{\"node\":%d,\"path\":\"%s\"}}", nch ? "," : "", nch, b,
                                   paths[c]);
                        nch++;
                    }
                }
            /* unit-0 UV translation as the texture transform's offset */
            for (int m = 0; an->uv0 && m < sc->nmats; m++) {
                if (!an->uv0[m] || matOut[m] < 0 || texIdx[m] < 0 || sc->mats[m].coord[0].rotation != 0)
                    continue;
                const xy_coord *c = &sc->mats[m].coord[0];
                int varies = 0;
                for (int f = 0; f < F && !varies; f++)
                    varies = fabsf(an->uv0[m][f * 2] - an->uv0[m][0]) > 1e-6f ||
                             fabsf(an->uv0[m][f * 2 + 1] - an->uv0[m][1]) > 1e-6f;
                if (!varies && fabsf(an->uv0[m][0] - c->translation[0]) < 1e-6f &&
                    fabsf(an->uv0[m][1] - c->translation[1]) < 1e-6f)
                    continue;
                float *o = xmalloc(sizeof(float) * (size_t)F * 2);
                for (int f = 0; f < F; f++)
                    offset_of(c, &an->uv0[m][f * 2], &o[f * 2]);
                if (ta < 0)
                    ta = gw_acc(&g, times, F, 1, 5126, 1);
                int ao = gw_acc(&g, o, F, 2, 5126, 0);
                free(o);
                buf_printf(&sm, "%s{\"input\":%d,\"output\":%d,\"interpolation\":\"LINEAR\"}", nch ? "," : "", ta, ao);
                buf_printf(&ch, "%s{\"sampler\":%d,\"target\":{\"path\":\"pointer\",\"extensions\":{\"KHR_animation_pointer\":"
                                "{\"pointer\":\"/materials/%d/pbrMetallicRoughness/baseColorTexture/extensions/"
                                "KHR_texture_transform/offset\"}}}}",
                           nch ? "," : "", nch, matOut[m]);
                nch++;
            }
            /* mesh group visibility */
            for (int q2 = 0; an->visible && q2 < nnode; q2++) {
                if (!an->visible[q2] || groupNode[q2] < 0)
                    continue;
                int differs = 0;
                for (int f = 0; f < F; f++)
                    differs |= !!an->visible[q2][f] != !!sc->nodeVisible[q2];
                if (!differs)
                    continue;
                float *v = xmalloc(sizeof(float) * (size_t)F);
                for (int f = 0; f < F; f++)
                    v[f] = an->visible[q2][f] ? 1.0f : 0.0f;
                if (ta < 0)
                    ta = gw_acc(&g, times, F, 1, 5126, 1);
                int av = gw_acc(&g, v, F, 1, 5126, 0);
                free(v);
                buf_printf(&sm, "%s{\"input\":%d,\"output\":%d,\"interpolation\":\"LINEAR\"}", nch ? "," : "", ta, av);
                buf_printf(&ch, "%s{\"sampler\":%d,\"target\":{\"path\":\"pointer\",\"extensions\":{\"KHR_animation_pointer\":"
                                "{\"pointer\":\"/nodes/%d/extensions/KHR_node_visibility/visible\"}}}}",
                           nch ? "," : "", nch, groupNode[q2]);
                nch++;
            }
            free(times);
            if (nch) {
                buf_printf(&js, "%s{\"name\":", nan ? "," : "");
                json_str(&js, an->name, 16);
                buf_u8(&ch, 0);
                buf_u8(&sm, 0);
                buf_printf(&js, ",\"channels\":[%s],\"samplers\":[%s]}", (char *)ch.p, (char *)sm.p);
                nan++;
            }
            buf_free(&ch);
            buf_free(&sm);
        }
        buf_printf(&js, "]");
    }
    free(texIdx);
    buf_align(&g.bin, 4);
    buf_u8(&g.views, 0);
    buf_u8(&g.accs, 0);
    buf_printf(&js, ",\"bufferViews\":[%s],\"accessors\":[%s],\"buffers\":[{\"byteLength\":%lu}]}", (char *)g.views.p,
               (char *)g.accs.p, (unsigned long)g.bin.n);
    while (js.n % 4)
        buf_u8(&js, ' ');
    buf_u32(&glb, 0x46546C67);
    buf_u32(&glb, 2);
    buf_u32(&glb, (u32)(12 + 8 + js.n + 8 + g.bin.n));
    buf_u32(&glb, (u32)js.n);
    buf_u32(&glb, 0x4E4F534A);
    buf_put(&glb, js.p, js.n);
    buf_u32(&glb, (u32)g.bin.n);
    buf_u32(&glb, 0x004E4942);
    buf_put(&glb, g.bin.p, g.bin.n);

    /* ---- through modelkit */
    snprintf(work, sizeof work, "%s/battle3d", dir);
    xy_mkdir(dir);
    xy_mkdir(work);
    snprintf(work, sizeof work, "%s/battle3d/.work-%s", dir, name);
    xy_mkdir(work);
    snprintf(path, sizeof path, "%s/m.glb", work);
    if (write_file(path, glb.p, glb.n))
        ERR("cannot write %s", path);
    {
        char mdl[1200], anims[1200];
        mk_import_opts o;
        memset(&o, 0, sizeof o);
        snprintf(mdl, sizeof mdl, "%s/m.nsbmd", work);
        snprintf(anims, sizeof anims, "%s/anims", work);
        xy_mkdir(anims);
        o.gltfPath = path;
        o.outModel = mdl;
        o.outAnimDir = anims;
        o.modelName = name;
        o.fps = 30;
        o.quiet = 1;
        if (mk_import_gltf(&o, err, ec))
            goto fail;
        remove(path);

        /* hold the result to what the DS and NitroSystem draw */
        size_t n;
        uint8_t *m = read_file(mdl, &n), *b;
        size_t info;
        if (!m || mdl_info_at(m, n, &info))
            ERR("species %d: modelkit wrote no model", dex);
        b = m + info;
        int nodes = b[3], mats = b[4], shps = b[5], polys = b[18] | b[19] << 8;
        if (polys > DS_POLYS || nodes > NNS_MAX || mats > NNS_MAX || shps > NNS_MAX) {
            free(m);
            ERR("species %d: %d polygons, %d nodes, %d materials, %d shapes: past what the DS draws", dex, polys, nodes,
                mats, shps);
        }

        /* the idle pose: the box a battle fits by, and its picture from
         * each side */
        const xy_anim *idle = NULL;
        for (int a = 0; a < sc->nanims && !idle; a++)
            if (!strcmp(sc->anims[a].kind, "battle") && !strncmp(sc->anims[a].name, sRoles[0].prefix, strlen(sRoles[0].prefix)))
                idle = &sc->anims[a];
        double *wpose = xmalloc(sizeof(double) * 16 * (size_t)(sc->nbones + 1)), *mats4 = xmalloc(sizeof(double) * 16 * (size_t)(nb + 1));
        for (int i = 0; i < sc->nbones; i++) {
            const xy_bone *B = &sc->bones[i];
            double t[3] = {B->t[0] * k, B->t[1] * k, B->t[2] * k}, q[4], s[3] = {B->s[0], B->s[1], B->s[2]}, L[16];
            float qf[4];
            xy_euler_to_quat(B->r, qf);
            for (int c = 0; c < 4; c++) q[c] = qf[c];
            if (idle && idle->bones[i].present) {
                for (int c = 0; c < 3; c++) t[c] = idle->bones[i].t[c] * k, s[c] = idle->bones[i].s[c];
                for (int c = 0; c < 4; c++) q[c] = idle->bones[i].r[c];
            }
            xm4_trs(t, q, s, L);
            if (B->parent >= 0)
                xm4_mul(&wpose[B->parent * 16], L, &wpose[i * 16]);
            else
                memcpy(&wpose[i * 16], L, sizeof L);
        }
        for (int j = 0; j < nb; j++) {
            double inv[16], wk[16];
            memcpy(wk, &world[keep[j] * 16], sizeof wk);
            wk[12] *= k, wk[13] *= k, wk[14] *= k;
            xm4_invert(wk, inv);
            xm4_mul(&wpose[keep[j] * 16], inv, &mats4[j * 16]);
        }
        double lo3[3] = {1e30, 1e30, 1e30}, hi3[3] = {-1e30, -1e30, -1e30};
        double fit[2][4] = {{1e30, -1e30, 1e30, -1e30}, {1e30, -1e30, 1e30, -1e30}}, R[2][9];
        rot_nitro(B3D_YAW_FRONT, B3D_PITCH, R[0]);
        rot_nitro(B3D_YAW_BACK, B3D_PITCH, R[1]);
        for (int i = 0; i < nm; i++)
            for (int v = 0; v < parts[i].nv; v++) {
                double o[3] = {0, 0, 0};
                const double *p = &parts[i].pos[v * 3];
                for (int c = 0; c < 4; c++) {
                    double w = parts[i].weights[v * 4 + c];
                    if (w == 0)
                        continue;
                    const double *M = &mats4[parts[i].joints[v * 4 + c] * 16];
                    for (int r = 0; r < 3; r++)
                        o[r] += w * (M[r] * p[0] + M[4 + r] * p[1] + M[8 + r] * p[2] + M[12 + r]);
                }
                for (int c = 0; c < 3; c++) {
                    if (o[c] < lo3[c]) lo3[c] = o[c];
                    if (o[c] > hi3[c]) hi3[c] = o[c];
                }
                for (int side = 0; side < 2; side++) {
                    /* row vector o * R */
                    double sx = o[0] * R[side][0] + o[1] * R[side][3] + o[2] * R[side][6];
                    double sy = o[0] * R[side][1] + o[1] * R[side][4] + o[2] * R[side][7];
                    if (sx < fit[side][0]) fit[side][0] = sx;
                    if (sx > fit[side][1]) fit[side][1] = sx;
                    if (sy < fit[side][2]) fit[side][2] = sy;
                    if (sy > fit[side][3]) fit[side][3] = sy;
                }
            }
        free(wpose);
        free(mats4);
        {
            double ext = 0, bps = 1;
            for (int c = 0; c < 3; c++) {
                ext = fmax(ext, fabs(lo3[c]));
                ext = fmax(ext, hi3[c] - lo3[c]);
            }
            while (ext / bps >= 7.99) bps *= 2;
            while (bps > 1.0 / 64 && ext / (bps / 2) < 7.99) bps /= 2;
            double vals[6] = {lo3[0], lo3[1], lo3[2], hi3[0] - lo3[0], hi3[1] - lo3[1], hi3[2] - lo3[2]};
            for (int c = 0; c < 6; c++) {
                int v = (int)lround(vals[c] / bps * 4096);
                b[24 + c * 2] = (uint8_t)v;
                b[25 + c * 2] = (uint8_t)(v >> 8);
            }
            int ps = (int)lround(bps * 4096), ips = (int)lround(4096 / bps);
            for (int c = 0; c < 4; c++) {
                b[36 + c] = (uint8_t)(ps >> (8 * c));
                b[40 + c] = (uint8_t)(ips >> (8 * c));
            }
        }
        snprintf(path, sizeof path, "%s/battle3d/%s.nsbmd", dir, name);
        if (write_file(path, m, n)) {
            free(m);
            ERR("cannot write %s", path);
        }
        free(m);
        remove(mdl);
        {
            char fitText[256];
            snprintf(fitText, sizeof fitText, "front %.4f %.4f %.4f %.4f\nback %.4f %.4f %.4f %.4f\n", fit[0][0], fit[0][1],
                     fit[0][2], fit[0][3], fit[1][0], fit[1][1], fit[1][2], fit[1][3]);
            snprintf(path, sizeof path, "%s/battle3d/%s.fit", dir, name);
            if (write_file(path, fitText, strlen(fitText)))
                ERR("cannot write %s", path);
        }

        /* the roles: every battle clip whose name starts so, in name order */
        for (int r = 0; r < NROLES; r++) {
            int variant = 0;
            const char *last = "";
            for (;;) {
                const char *pick = NULL;
                for (int a = 0; a < sc->nanims; a++) {
                    const char *nmA = sc->anims[a].name;
                    if (strcmp(sc->anims[a].kind, "battle") || strncmp(nmA, sRoles[r].prefix, strlen(sRoles[r].prefix)))
                        continue;
                    if (strcmp(nmA, last) > 0 && (!pick || strcmp(nmA, pick) < 0))
                        pick = nmA;
                }
                if (!pick)
                    break;
                last = pick;
                char src[1300], cut[17];
                snprintf(cut, sizeof cut, "%.16s", pick);
                snprintf(src, sizeof src, "%s/%s.nsbca", anims, cut);
                size_t an;
                uint8_t *ad = read_file(src, &an);
                if (!ad)
                    continue;   /* a clip with no joint motion writes no NSBCA */
                variant++;
                if (variant == 1)
                    snprintf(path, sizeof path, "%s/battle3d/%s.%s%snsbca", dir, name, sRoles[r].role,
                             sRoles[r].role[0] ? "." : "");
                else
                    snprintf(path, sizeof path, "%s/battle3d/%s.%s.%d.nsbca", dir, name,
                             sRoles[r].role[0] ? sRoles[r].role : "idle", variant);
                int bad = write_file(path, ad, an);
                free(ad);
                if (bad)
                    ERR("cannot write %s", path);
            }
        }
        /* the work folder's leftovers */
        {
            char cmd[1300];
            for (int a = 0; a < sc->nanims; a++) {
                static const char *const ext[] = {"nsbca", "nsbta", "nsbma", "nsbva", "nsbtp"};
                for (int e = 0; e < 5; e++) {
                    char cut[17];
                    snprintf(cut, sizeof cut, "%.16s", sc->anims[a].name);
                    snprintf(cmd, sizeof cmd, "%s/%s.%s", anims, cut, ext[e]);
                    remove(cmd);
                }
            }
            xy_rmdir(anims);
            xy_rmdir(work);
        }
    }
    rc = 0;
fail:
    for (int i = 0; i < nm; i++)
        mpart_free(&parts[i]);
    free(parts);
    for (int i = 0; i < nt; i++)
        free(tex[i].rgba);
    free(tex);
    free(texFull);
    free(matOut);
    free(texOf);
    free(groupNode);
    free(keep);
    free(jointRemap);
    free(shown);
    free(world);
    buf_free(&g.bin);
    buf_free(&g.views);
    buf_free(&g.accs);
    buf_free(&js);
    buf_free(&glb);
    return rc;
}
