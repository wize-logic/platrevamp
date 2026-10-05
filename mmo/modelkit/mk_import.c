/* mk_import.c -- glTF 2.0 to NSBMD (+TEX0 or NSBTX) and the five animation
 * kinds.
 *
 * Nodes: every glTF node becomes a G3D node except the holders of skinned
 * meshes (glTF ignores their transform) and an identity model root that has a
 * single child. Several roots get a synthetic identity root, because an SBC
 * walk starts from one matrix.
 *
 * Vertices: a vertex bound to one joint (or a non-skinned mesh's node) is
 * written in that node's space and restored from the node's stack slot; a
 * vertex with several joints gets a NODEMIX slot whose envelope inverse binds
 * are the skin's inverse bind matrices, and keeps its rest coordinates. Each
 * matrix change in a display list is MTX_RESTORE followed by MTX_SCALE by the
 * model's position scale, so positions always fit the 1.3.12 VTX_16 range.
 *
 * Animations: joint channels are sampled per frame into NSBCA tracks
 * (constant/array per component, rotations as compressed matrices); texture
 * transforms, material colours, visibility and texture patterns come from
 * KHR_animation_pointer channels or, when the file came from `modelkit
 * export`, from the exact Nitro values it kept in extras.
 */

#include "mk.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct mk_texout {
    int fmt, w, h, color0;
    mk_buf texel, idx, pal;
} mk_texout;
int mk_tex_choose(const u8 *px, int w, int h);
void mk_tex_encode(const u8 *px, int w, int h, int fmt, int color0, mk_texout *o);
void mk_tex_repalette(const mk_texout *base, const u8 *px, mk_buf *pal);
void mk_texout_free(mk_texout *o);

#define ERR(...) do { snprintf(err, ec, __VA_ARGS__); goto fail; } while (0)

/* ------------------------------------------------------------ glTF access */
typedef struct {
    mk_json *j;
    mk_buf bin;           /* buffer 0 (GLB chunk or .bin) */
    mk_buf *bufs;
    int nbufs;
    char dir[1024];
} gltf;

static int load_uri(gltf *g, const char *uri, mk_buf *out)
{
    if (!strncmp(uri, "data:", 5)) {
        const char *c = strstr(uri, ";base64,");
        if (!c)
            return -1;
        return mk_unbase64(c + 8, strlen(c + 8), out);
    }
    char p[2048];
    /* percent-decoding: the common %20 only */
    char dec[1024];
    size_t k = 0;
    for (const char *s = uri; *s && k + 1 < sizeof dec; s++) {
        if (s[0] == '%' && s[1] && s[2]) {
            int v;
            sscanf(s + 1, "%2x", &v);
            dec[k++] = (char)v;
            s += 2;
        } else
            dec[k++] = *s;
    }
    dec[k] = 0;
    snprintf(p, sizeof p, "%s%s", g->dir, dec);
    size_t n;
    u8 *d = mk_read_file(p, &n);
    if (!d)
        return -1;
    buf_put(out, d, n);
    free(d);
    return 0;
}

static int gltf_open(const char *path, gltf *g, char *err, size_t ec)
{
    memset(g, 0, sizeof *g);
    const char *sl = strrchr(path, '/');
    const char *bs = strrchr(path, '\\');
    if (bs && (!sl || bs > sl))
        sl = bs;
    if (sl)
        snprintf(g->dir, sizeof g->dir, "%.*s/", (int)(sl - path), path);
    size_t n;
    u8 *d = mk_read_file(path, &n);
    if (!d) {
        snprintf(err, ec, "cannot read %s", path);
        return -1;
    }
    const char *js = (const char *)d;
    size_t jl = n;
    if (n >= 20 && !memcmp(d, "glTF", 4)) {
        jl = rd32(d + 12);
        js = (const char *)d + 20;
        if (20 + jl > n) {
            free(d);
            snprintf(err, ec, "truncated GLB");
            return -1;
        }
        size_t o = 20 + jl;
        if (o + 8 <= n) {
            u32 bl = rd32(d + o);
            if (o + 8 + bl <= n)
                buf_put(&g->bin, d + o + 8, bl);
        }
    }
    g->j = mk_json_parse(js, jl, err, ec);
    free(d);
    if (!g->j)
        return -1;
    mk_json *bufs = js_get(g->j, "buffers");
    g->nbufs = js_len(bufs);
    g->bufs = mk_alloc(sizeof(mk_buf) * (size_t)(g->nbufs + 1));
    for (int i = 0; i < g->nbufs; i++) {
        const char *uri = js_str(js_get(js_at(bufs, i), "uri"), NULL);
        if (!uri) {
            g->bufs[i] = g->bin;
            memset(&g->bin, 0, sizeof g->bin);
        } else if (load_uri(g, uri, &g->bufs[i])) {
            snprintf(err, ec, "cannot load buffer %s", uri);
            return -1;
        }
    }
    return 0;
}

static void gltf_close(gltf *g)
{
    for (int i = 0; i < g->nbufs; i++)
        buf_free(&g->bufs[i]);
    free(g->bufs);
    buf_free(&g->bin);
    mk_json_free(g->j);
}

static const u8 *view_ptr(gltf *g, int vi, size_t *len, int *stride)
{
    mk_json *v = js_at(js_get(g->j, "bufferViews"), vi);
    if (!v)
        return NULL;
    int b = js_int(js_get(v, "buffer"), 0);
    size_t off = (size_t)js_num(js_get(v, "byteOffset"), 0), bl = (size_t)js_num(js_get(v, "byteLength"), 0);
    if (b < 0 || b >= g->nbufs || off + bl > g->bufs[b].n)
        return NULL;
    if (stride)
        *stride = js_int(js_get(v, "byteStride"), 0);
    *len = bl;
    return g->bufs[b].p + off;
}

/* An accessor as floats (normalized integers scaled to 0..1 / -1..1). */
static float *acc_read(gltf *g, int ai, int *count, int *comp)
{
    mk_json *a = js_at(js_get(g->j, "accessors"), ai);
    if (!a)
        return NULL;
    static const char *const tn[] = {"SCALAR", "VEC2", "VEC3", "VEC4", "MAT2", "MAT3", "MAT4"};
    static const int tc[] = {1, 2, 3, 4, 4, 9, 16};
    const char *t = js_str(js_get(a, "type"), "SCALAR");
    int nc = 1;
    for (int i = 0; i < 7; i++)
        if (!strcmp(t, tn[i]))
            nc = tc[i];
    int ct = js_int(js_get(a, "componentType"), 5126), n = js_int(js_get(a, "count"), 0);
    int norm = js_get(a, "normalized") && js_get(a, "normalized")->type == JS_TRUE;
    int cs = ct == 5126 || ct == 5125 ? 4 : ct == 5122 || ct == 5123 ? 2 : 1;
    float *out = mk_alloc(sizeof(float) * (size_t)n * (size_t)nc + 4);
    *count = n;
    *comp = nc;
    mk_json *bv = js_get(a, "bufferView");
    if (!bv)
        return out;   /* all zeros (sparse-only accessors are not used by exporters we meet) */
    size_t len;
    int stride;
    const u8 *p = view_ptr(g, js_int(bv, 0), &len, &stride);
    if (!p) {
        free(out);
        return NULL;
    }
    size_t off = (size_t)js_num(js_get(a, "byteOffset"), 0);
    if (!stride)
        stride = cs * nc;
    for (int i = 0; i < n; i++)
        for (int k = 0; k < nc; k++) {
            size_t at = off + (size_t)i * (size_t)stride + (size_t)k * (size_t)cs;
            if (at + (size_t)cs > len) {
                free(out);
                return NULL;
            }
            const u8 *q = p + at;
            float v;
            switch (ct) {
            case 5120: v = (float)(int8_t)q[0]; if (norm) v = fmaxf(v / 127.0f, -1); break;
            case 5121: v = q[0]; if (norm) v /= 255.0f; break;
            case 5122: v = (float)rds16(q); if (norm) v = fmaxf(v / 32767.0f, -1); break;
            case 5123: v = rd16(q); if (norm) v /= 65535.0f; break;
            case 5125: v = (float)rd32(q); break;
            default: { u32 u = rd32(q); memcpy(&v, &u, 4); }
            }
            out[(size_t)i * (size_t)nc + (size_t)k] = v;
        }
    return out;
}

static void node_local(mk_json *n, mat4 *m)
{
    mk_json *mt = js_get(n, "matrix");
    if (js_len(mt) == 16) {
        for (int i = 0; i < 16; i++)
            m->m[i] = (float)js_num(js_at(mt, i), 0);
        return;
    }
    float t[3] = {0, 0, 0}, q[4] = {0, 0, 0, 1}, s[3] = {1, 1, 1};
    mk_json *a;
    if ((a = js_get(n, "translation")))
        for (int i = 0; i < 3; i++) t[i] = (float)js_num(js_at(a, i), 0);
    if ((a = js_get(n, "rotation")))
        for (int i = 0; i < 4; i++) q[i] = (float)js_num(js_at(a, i), 0);
    if ((a = js_get(n, "scale")))
        for (int i = 0; i < 3; i++) s[i] = (float)js_num(js_at(a, i), 1);
    m4_from_trs(m, t, q, s);
}

/* extras.nitro. Blender keeps it through an edit but writes a material's
 * back as the Python repr of the dict -- a string -- so parse that form
 * (single quotes, True/False/None) back into JSON, in place. */
static mk_json *nitro(mk_json *o)
{
    mk_json *ex = js_get(o, "extras");
    if (!ex || ex->type != JS_OBJ)
        return NULL;
    for (int i = 0; i < ex->n; i++) {
        if (strcmp(ex->keys[i], "nitro"))
            continue;
        mk_json *v = ex->kids[i];
        if (v->type == JS_STR && v->str && v->str[0] == '{') {
            mk_buf b = {0};
            for (const char *c = v->str; *c; c++) {
                if (*c == '\'')
                    buf_u8(&b, '"');
                else if (!strncmp(c, "True", 4) && !isalnum((unsigned char)c[4])) {
                    buf_put(&b, "true", 4);
                    c += 3;
                } else if (!strncmp(c, "False", 5) && !isalnum((unsigned char)c[5])) {
                    buf_put(&b, "false", 5);
                    c += 4;
                } else if (!strncmp(c, "None", 4) && !isalnum((unsigned char)c[4])) {
                    buf_put(&b, "null", 4);
                    c += 3;
                } else
                    buf_u8(&b, (u8)*c);
            }
            char err[64];
            mk_json *p = mk_json_parse((const char *)b.p, b.n, err, sizeof err);
            buf_free(&b);
            if (p) {
                mk_json_free(v);
                ex->kids[i] = p;
                v = p;
            }
        }
        return v;
    }
    return NULL;
}

/* ------------------------------------------------------------ IR */
typedef struct {
    char name[MK_NAME + 1];
    int gl;              /* glTF node, -1 synthetic */
    int parent;
    mat4 local, world;
    int slot;            /* stack slot when bound or restored, -1 */
    int perm;
    int visible;
    int has_evp;
    mat4 invM;
    int children;
    int billboard;       /* 1 BB, 2 BBY */
    int inherit;         /* drawn under its billboarded parent's matrix */
    int ssc;             /* Maya segment scale compensate: T * S_parent^-1 * R * S */
} inode;

typedef struct {
    float p[3], n[3], uv[2], c[3];
    int bind;            /* index into binds */
} ivtx;

typedef struct {
    int n;
    int node[4];
    u8 w[4];             /* /256; n==1 means rigid */
} ibind;

typedef struct {
    int group, mat;
    int nv, cap;
    ivtx *v;             /* 3 per triangle */
    int has_nrm, has_uv, has_col;
    int colLast;         /* send COLOR after NORMAL: the colour overrides lighting */
    int zeroN;           /* the source sent NORMAL (0,0,0): lit, but black */
} itris;

typedef struct {
    char name[MK_NAME + 1];
    int gl;              /* glTF material, -1 default */
    u32 diffAmb, specEmi, polyAttr, polyAttrMask, texImageParam;
    u16 flag, origW, origH;
    float magW, magH, scaleS, scaleT, sinR, cosR, transS, transT;
    int tex;             /* itex index or -1 */
    char texName[MK_NAME + 1], palName[MK_NAME + 1];
} imat;

typedef struct {
    char name[MK_NAME + 1], pal[MK_NAME + 1];
    int image;
    int fmt, color0;
    int w, h;
    u8 *px;              /* RGBA, at w x h */
    int base;            /* another itex whose indices this shares, -1 */
    mk_texout enc;
    int encoded;
} itex;

static void cpyname(char *d, const char *s)
{
    memset(d, 0, MK_NAME + 1);
    if (s)
        memcpy(d, s, strnlen(s, MK_NAME));   /* names are 16 bytes, cut longer ones */
}

static u16 c555(const float *c)
{
    int r = (int)(c[0] * 31 + 0.5f), g = (int)(c[1] * 31 + 0.5f), b = (int)(c[2] * 31 + 0.5f);
    r = r < 0 ? 0 : r > 31 ? 31 : r;
    g = g < 0 ? 0 : g > 31 ? 31 : g;
    b = b < 0 ? 0 : b > 31 ? 31 : b;
    return (u16)(r | g << 5 | b << 10);
}

static s32 fx(float v)
{
    double d = (double)v * 4096.0;
    d = d < 0 ? d - 0.5 : d + 0.5;
    if (d > 2147483647.0) d = 2147483647.0;
    if (d < -2147483648.0) d = -2147483648.0;
    return (s32)d;
}
static s16 fx16c(float v)
{
    s32 x = fx(v);
    return (s16)(x > 32767 ? 32767 : x < -32768 ? -32768 : x);
}

/* ------------------------------------------------------------ rotations */
static const u8 pivotUtil[9][4] = {{4, 5, 7, 8}, {3, 5, 6, 8}, {3, 4, 6, 7},
                                   {1, 2, 7, 8}, {0, 2, 6, 8}, {0, 1, 6, 7},
                                   {1, 2, 4, 5}, {0, 2, 3, 5}, {0, 1, 3, 4}};

/* NNS pivot form: one element +-1 with its row and column zero, the rest
 * [A B; +-B +-A]. Returns 0 and fills flags/A/B when r has that shape. */
static int pivot_form(const float *r, int *piv, int *minus, int *revc, int *revd, float *A, float *B)
{
    const float e = 1.0f / 4096;
    for (int p = 0; p < 9; p++) {
        if (fabsf(fabsf(r[p]) - 1) > e)
            continue;
        int row = p / 3, col = p % 3, ok = 1;
        for (int k = 0; k < 3 && ok; k++) {
            if (k != col && fabsf(r[row * 3 + k]) > e) ok = 0;
            if (k != row && fabsf(r[k * 3 + col]) > e) ok = 0;
        }
        if (!ok)
            continue;
        float a = r[pivotUtil[p][0]], b = r[pivotUtil[p][1]], c = r[pivotUtil[p][2]], d = r[pivotUtil[p][3]];
        if (fabsf(fabsf(c) - fabsf(b)) > e || fabsf(fabsf(d) - fabsf(a)) > e)
            continue;
        *piv = p;
        *minus = r[p] < 0;
        *revc = fabsf(b) > e ? (c * b < 0) : 0;
        *revd = fabsf(a) > e ? (d * a < 0) : 0;
        *A = a;
        *B = b;
        return 0;
    }
    return -1;
}

/* ------------------------------------------------------------ writers */
/* GX display lists pack four opcodes into a word, each followed in order by
 * its parameters */
static void dl_cmd(mk_buf *dl, int *nops, size_t *packAt, u8 op, const u32 *p, int n)
{
    if (*nops == 0) {
        *packAt = dl->n;
        buf_u32(dl, 0);
    }
    dl->p[*packAt + (size_t)*nops] = op;
    for (int i = 0; i < n; i++)
        buf_u32(dl, p[i]);
    if (++*nops == 4)
        *nops = 0;
}

typedef struct {
    mk_buf *dl;
    int nops;
    size_t packAt;
} dlw;
static void dl_op(dlw *w, u8 op, const u32 *p, int n)
{
    dl_cmd(w->dl, &w->nops, &w->packAt, op, p, n);
}

/* ------------------------------------------------------------ animation out */
static void g3d_file(mk_buf *out, const char *magic, u16 version, const char *blk, const char *name,
                     const mk_buf *anim)
{
    /* header + one block holding a one-entry dictionary + the struct */
    mk_buf b = {0};
    buf_put(&b, blk, 4);
    buf_u32(&b, 0);
    const char *names[1] = {name};
    mk_buf dict = {0};
    u8 data[4] = {0};
    mk_dict_write(&dict, 1, names, 4, data);
    size_t dictAt = b.n;
    buf_put(&b, dict.p, dict.n);
    buf_align(&b, 4);
    u32 animOff = (u32)b.n;
    buf_put(&b, anim->p, anim->n);
    buf_align(&b, 4);
    /* patch dict data slot: hdr at ofsEntry, data after 4-byte entry header */
    u16 ofsEntry = rd16(b.p + dictAt + 6);
    wr32(b.p + dictAt + ofsEntry + 4, animOff);
    wr32(b.p + 4, (u32)b.n);
    buf_put(out, magic, 4);
    buf_u16(out, 0xFEFF);
    buf_u16(out, version);
    buf_u32(out, (u32)(16 + 4 + b.n));
    buf_u16(out, 16);
    buf_u16(out, 1);
    buf_u32(out, 20);
    buf_put(out, b.p, b.n);
    buf_free(&b);
    buf_free(&dict);
}

/* rot5: two rows at 13 bits, row 1 col 2 split across the low bits */
static void rot5_pack(const float *r, s16 *d)
{
    s32 v[6];
    for (int i = 0; i < 6; i++) {
        s32 x = fx(r[i]);
        v[i] = x > 4095 ? 4095 : x < -4096 ? -4096 : x;
    }
    u32 u = (u32)v[5] & 0x1FFF;
    d[0] = (s16)((v[0] << 3) | (s32)((u >> 9) & 7));
    d[1] = (s16)((v[1] << 3) | (s32)((u >> 6) & 7));
    d[2] = (s16)((v[2] << 3) | (s32)((u >> 3) & 7));
    d[3] = (s16)((v[3] << 3) | (s32)(u & 7));
    d[4] = (s16)((v[4] << 3) | (s32)((u >> 12) & 7));
}

typedef struct {
    mk_buf rot3, rot5;
    int n3, n5;
} rotpool;

static u16 rot_index(rotpool *rp, const float *r)
{
    int piv, mi, rc, rd;
    float A, B;
    if (!pivot_form(r, &piv, &mi, &rc, &rd, &A, &B)) {
        s16 d[3] = {(s16)(piv | mi << 4 | rc << 5 | rd << 6), fx16c(A), fx16c(B)};
        for (int i = 0; i < rp->n3; i++)
            if (!memcmp(rp->rot3.p + 6 * i, d, 6))
                return (u16)(0x8000 | i);
        buf_put(&rp->rot3, d, 6);
        return (u16)(0x8000 | rp->n3++);
    }
    s16 d[5];
    rot5_pack(r, d);
    for (int i = 0; i < rp->n5; i++)
        if (!memcmp(rp->rot5.p + 10 * i, d, 10))
            return (u16)i;
    buf_put(&rp->rot5, d, 10);
    return (u16)rp->n5++;
}

/* ------------------------------------------------------------ sampling */
typedef struct {
    float *t, *v;
    int n, comp;
    int step;    /* STEP interpolation */
} track;

static void sample(const track *tr, float time, float *out)
{
    int k = 0;
    while (k + 1 < tr->n && tr->t[k + 1] <= time)
        k++;
    if (tr->step || k + 1 >= tr->n || time <= tr->t[0]) {
        if (time < tr->t[0])
            k = 0;
        memcpy(out, tr->v + (size_t)k * (size_t)tr->comp, sizeof(float) * (size_t)tr->comp);
        return;
    }
    float f = (time - tr->t[k]) / (tr->t[k + 1] - tr->t[k]);
    const float *a = tr->v + (size_t)k * (size_t)tr->comp, *b = a + tr->comp;
    if (tr->comp == 4) {
        float d = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
        float s = d < 0 ? -1.0f : 1.0f, l = 0;
        for (int i = 0; i < 4; i++) {
            out[i] = a[i] * (1 - f) + s * b[i] * f;
            l += out[i] * out[i];
        }
        l = sqrtf(l);
        for (int i = 0; i < 4; i++)
            out[i] /= l > 0 ? l : 1;
        return;
    }
    for (int i = 0; i < tr->comp; i++)
        out[i] = a[i] * (1 - f) + b[i] * f;
}

static int load_track(gltf *g, mk_json *sampler, track *tr)
{
    int n1, c1, n2, c2;
    tr->t = acc_read(g, js_int(js_get(sampler, "input"), -1), &n1, &c1);
    tr->v = acc_read(g, js_int(js_get(sampler, "output"), -1), &n2, &c2);
    if (!tr->t || !tr->v || n1 < 1) {
        free(tr->t);
        free(tr->v);
        return -1;
    }
    const char *ip = js_str(js_get(sampler, "interpolation"), "LINEAR");
    tr->step = !strcmp(ip, "STEP");
    tr->n = n1;
    tr->comp = c2;
    if (!strcmp(ip, "CUBICSPLINE")) {
        /* keep the values, drop the tangents */
        float *v = mk_alloc(sizeof(float) * (size_t)n1 * (size_t)c2);
        for (int i = 0; i < n1; i++)
            memcpy(v + (size_t)i * (size_t)c2, tr->v + ((size_t)i * 3 + 1) * (size_t)c2, sizeof(float) * (size_t)c2);
        free(tr->v);
        tr->v = v;
    }
    return 0;
}

/* ------------------------------------------------------------ importer */
typedef struct {
    gltf g;
    int nnode;
    inode *nodes;
    int *glToNode;       /* glTF node -> inode or -1 */
    int *sscComp;        /* glTF compensation node -> the joint inode it folds into */
    int nmat;
    imat *mats;
    int ntex;
    itex *texs;
    int nbind;
    ibind *binds;
    int ntris;
    itris *tris;
    float posScale;
    int forceBatched;    /* the plain layout made more shapes than draw */
} imp;

static int bind_add(imp *im, const ibind *b)
{
    for (int i = 0; i < im->nbind; i++)
        if (!memcmp(&im->binds[i], b, sizeof *b))
            return i;
    im->binds = mk_grow(im->binds, sizeof(ibind) * (size_t)(im->nbind + 1));
    im->binds[im->nbind] = *b;
    return im->nbind++;
}

static itris *tris_for(imp *im, int group, int mat, int zeroN)
{
    for (int i = 0; i < im->ntris; i++)
        if (im->tris[i].group == group && im->tris[i].mat == mat && im->tris[i].zeroN == zeroN)
            return &im->tris[i];
    im->tris = mk_grow(im->tris, sizeof(itris) * (size_t)(im->ntris + 1));
    itris *t = &im->tris[im->ntris++];
    memset(t, 0, sizeof *t);
    t->group = group;
    t->mat = mat;
    t->zeroN = zeroN;
    t->has_nrm = zeroN;
    return t;
}

static void tri_push(itris *t, const ivtx *v)
{
    if (t->nv == t->cap) {
        t->cap = t->cap ? t->cap * 2 : 96;
        t->v = mk_grow(t->v, sizeof(ivtx) * (size_t)t->cap);
    }
    t->v[t->nv++] = *v;
}

/* the texture a glTF texture index stands for, registered once per image */
static int tex_for(imp *im, int texIndex, char *err, size_t ec)
{
    mk_json *t = js_at(js_get(im->g.j, "textures"), texIndex);
    if (!t)
        return -1;
    int img = js_int(js_get(t, "source"), -1);
    for (int i = 0; i < im->ntex; i++)
        if (im->texs[i].image == img)
            return i;
    mk_json *ij = js_at(js_get(im->g.j, "images"), img);
    if (!ij)
        return -1;
    mk_buf data = {0};
    if (js_get(ij, "bufferView")) {
        size_t len;
        const u8 *p = view_ptr(&im->g, js_int(js_get(ij, "bufferView"), 0), &len, NULL);
        if (p)
            buf_put(&data, p, len);
    } else if (js_str(js_get(ij, "uri"), NULL))
        load_uri(&im->g, js_str(js_get(ij, "uri"), ""), &data);
    mk_image px;
    if (!data.n || mk_png_decode(data.p, data.n, &px)) {
        snprintf(err, ec, "image %d: only PNG images are supported", img);
        buf_free(&data);
        return -2;
    }
    buf_free(&data);
    im->texs = mk_grow(im->texs, sizeof(itex) * (size_t)(im->ntex + 1));
    itex *x = &im->texs[im->ntex];
    memset(x, 0, sizeof *x);
    x->image = img;
    x->base = -1;
    const char *nm = js_str(js_get(ij, "name"), NULL);
    char gen[32];
    if (!nm) {
        snprintf(gen, sizeof gen, "tex%d", img);
        nm = gen;
    }
    cpyname(x->name, nm);
    mk_json *nx = nitro(ij);
    const char *pal = js_str(js_get(nx, "palette"), NULL);
    char pn[MK_NAME + 8];
    snprintf(pn, sizeof pn, "%.13s_pl", x->name);
    cpyname(x->pal, pal && *pal ? pal : pn);
    /* a made-up name cut to 13 characters can meet another texture's (every
     * pmNNNN_FF_Body* texture of a 3DS export does); the palette writer keeps
     * one palette per name, so the second would draw with the first's */
    for (int n = 1, clash = 1; !(pal && *pal) && clash; n++) {
        clash = 0;
        for (int i = 0; i < im->ntex; i++)
            if (strcmp(im->texs[i].name, x->name) && !strcmp(im->texs[i].pal, x->pal))
                clash = 1;
        if (clash) {
            snprintf(pn, sizeof pn, "%.*s%d_pl", n < 10 ? 12 : 11, x->name, n);
            cpyname(x->pal, pn);
        }
    }
    x->fmt = 0;
    const char *f = js_str(js_get(nx, "format"), NULL);
    for (int k = 1; f && k < 8; k++)
        if (!strcmp(f, mk_texfmt_names[k]))
            x->fmt = k;
    x->color0 = js_int(js_get(nx, "color0"), 0);
    /* power-of-two sides, 8..1024: resample nearest when the art is not */
    int w = 8, h = 8;
    while (w < px.w && w < 1024) w <<= 1;
    while (h < px.h && h < 1024) h <<= 1;
    x->w = w;
    x->h = h;
    if (w == px.w && h == px.h)
        x->px = px.px;
    else {
        x->px = mk_alloc((size_t)w * (size_t)h * 4);
        for (int y = 0; y < h; y++)
            for (int xx = 0; xx < w; xx++)
                memcpy(x->px + ((size_t)y * (size_t)w + (size_t)xx) * 4,
                       px.px + ((size_t)(y * px.h / h) * (size_t)px.w + (size_t)(xx * px.w / w)) * 4, 4);
        free(px.px);
    }
    /* same texture name, other palette: share the first's indices */
    for (int i = 0; i < im->ntex; i++)
        if (!strcmp(im->texs[i].name, x->name) && im->texs[i].base < 0) {
            x->base = i;
            break;
        }
    return im->ntex++;
}

static void wrap_bits(imp *im, int texIndex, u32 *tip)
{
    mk_json *t = js_at(js_get(im->g.j, "textures"), texIndex);
    mk_json *s = js_at(js_get(im->g.j, "samplers"), js_int(js_get(t, "sampler"), -1));
    int ws = js_int(js_get(s, "wrapS"), 10497), wt = js_int(js_get(s, "wrapT"), 10497);
    if (ws != 33071) *tip |= 0x10000;
    if (wt != 33071) *tip |= 0x20000;
    if (ws == 33648) *tip |= 0x40000;
    if (wt == 33648) *tip |= 0x80000;
}

/* KHR_texture_transform -> Maya SRT (the inverse of texmtx() mode 0) */
static void khr_to_maya(float ox, float oy, float rot, float sx, float sy, imat *m)
{
    /* glTF matrix in UV space: [a b tx; c d ty] = T * R(rot) * S */
    float cr = cosf(rot), sr = sinf(rot);
    float a = cr * sx, b = sr * sy, c = -sr * sx, d = cr * sy;
    /* Maya: a = sS cos, b = sS sin, c = -sT sin, d = sT cos */
    float sS = sqrtf(a * a + b * b), ang = atan2f(b, a);
    float sn = sinf(ang), cs = cosf(ang);
    float sT = fabsf(cs) > fabsf(sn) ? d / cs : -c / sn;
    m->scaleS = sS;
    m->scaleT = sT;
    m->sinR = sn;
    m->cosR = cs;
    m->transS = sS != 0 ? ((sS - sS * sn - sS * cs) / 2 - ox) / sS : 0;
    m->transT = sT != 0 ? (oy - (sT * sn - sT * cs - sT + 2) / 2) / sT : 0;
}

static void mat_flags_from_srt(imat *m)
{
    m->flag &= ~(u16)0x000F;
    if (fabsf(m->scaleS - 1) > 1e-5f || fabsf(m->scaleT - 1) > 1e-5f || fabsf(m->sinR) > 1e-5f ||
        fabsf(m->cosR - 1) > 1e-5f || fabsf(m->transS) > 1e-5f || fabsf(m->transT) > 1e-5f) {
        m->flag |= 1;
        if (fabsf(m->scaleS - 1) <= 1e-5f && fabsf(m->scaleT - 1) <= 1e-5f) m->flag |= 2;
        if (fabsf(m->sinR) <= 1e-5f && fabsf(m->cosR - 1) <= 1e-5f) m->flag |= 4;
        if (fabsf(m->transS) <= 1e-5f && fabsf(m->transT) <= 1e-5f) m->flag |= 8;
        m->texImageParam = (m->texImageParam & ~0xC0000000u) | (1u << 30);
    } else
        m->flag |= 2 | 4 | 8;
}

static int build_material(imp *im, int gi, imat *m, char *err, size_t ec)
{
    memset(m, 0, sizeof *m);
    m->gl = gi;
    m->tex = -1;
    m->scaleS = m->scaleT = m->cosR = 1;
    m->magW = m->magH = 1;
    mk_json *mj = gi >= 0 ? js_at(js_get(im->g.j, "materials"), gi) : NULL;
    char gen[32];
    snprintf(gen, sizeof gen, "mat%d", gi < 0 ? 0 : gi);
    cpyname(m->name, js_str(js_get(mj, "name"), gen));
    mk_json *pbr = js_get(mj, "pbrMetallicRoughness");
    mk_json *bct = js_get(pbr, "baseColorTexture");
    if (bct) {
        m->tex = tex_for(im, js_int(js_get(bct, "index"), -1), err, ec);
        if (m->tex == -2)
            return -1;
    }
    mk_json *nx = nitro(mj);
    if (nx && js_get(nx, "polyAttr")) {
        /* exact Nitro material */
        m->diffAmb = (u32)js_num(js_get(nx, "diffAmb"), 0);
        m->specEmi = (u32)js_num(js_get(nx, "specEmi"), 0);
        m->polyAttr = (u32)js_num(js_get(nx, "polyAttr"), 0);
        m->polyAttrMask = (u32)js_num(js_get(nx, "polyAttrMask"), 0x3F1FF8FF);
        m->texImageParam = (u32)js_num(js_get(nx, "texImageParam"), 0);
        m->flag = (u16)js_int(js_get(nx, "flag"), 0x1FCE);
        m->origW = (u16)js_int(js_get(nx, "origW"), 0);
        m->origH = (u16)js_int(js_get(nx, "origH"), 0);
        m->magW = (float)js_num(js_get(nx, "magW"), 1);
        m->magH = (float)js_num(js_get(nx, "magH"), 1);
        m->scaleS = (float)js_num(js_get(nx, "scaleS"), 1);
        m->scaleT = (float)js_num(js_get(nx, "scaleT"), 1);
        m->sinR = (float)js_num(js_get(nx, "sinR"), 0);
        m->cosR = (float)js_num(js_get(nx, "cosR"), 1);
        m->transS = (float)js_num(js_get(nx, "transS"), 0);
        m->transT = (float)js_num(js_get(nx, "transT"), 0);
        cpyname(m->texName, js_str(js_get(nx, "texture"), ""));
        cpyname(m->palName, js_str(js_get(nx, "palette"), ""));
        if (m->tex >= 0 && !m->texName[0])
            cpyname(m->texName, im->texs[m->tex].name);
        return 0;
    }
    float bc[4] = {1, 1, 1, 1};
    mk_json *f = js_get(pbr, "baseColorFactor");
    for (int i = 0; i < 4 && f; i++)
        bc[i] = (float)js_num(js_at(f, i), 1);
    float em[3] = {0, 0, 0};
    f = js_get(mj, "emissiveFactor");
    for (int i = 0; i < 3 && f; i++)
        em[i] = (float)js_num(js_at(f, i), 0);
    int unlit = js_get(js_get(mj, "extensions"), "KHR_materials_unlit") != NULL;
    int dbl = js_get(mj, "doubleSided") && js_get(mj, "doubleSided")->type == JS_TRUE;
    float half[3] = {bc[0] / 2, bc[1] / 2, bc[2] / 2};
    m->diffAmb = c555(bc) | 0x8000u | (u32)c555(half) << 16;
    m->specEmi = (u32)c555(em) << 16;
    /* alpha 0 is a real value: the material draws nothing until animated */
    int alpha = (int)(bc[3] * 31 + 0.5f);
    m->polyAttr = (unlit ? 0 : 1) | (dbl ? 0xC0u : 0x80u) | (u32)alpha << 16;
    m->polyAttrMask = 0x3F1FF8FF;
    m->flag = 0x1FC0;
    m->texImageParam = 0;
    if (m->tex >= 0) {
        wrap_bits(im, js_int(js_get(bct, "index"), -1), &m->texImageParam);
        cpyname(m->texName, im->texs[m->tex].name);
        m->origW = (u16)im->texs[m->tex].w;
        m->origH = (u16)im->texs[m->tex].h;
        mk_json *kt = js_get(js_get(bct, "extensions"), "KHR_texture_transform");
        if (kt) {
            mk_json *o = js_get(kt, "offset"), *s = js_get(kt, "scale");
            khr_to_maya((float)js_num(js_at(o, 0), 0), (float)js_num(js_at(o, 1), 0),
                        (float)js_num(js_get(kt, "rotation"), 0), (float)js_num(js_at(s, 0), 1),
                        (float)js_num(js_at(s, 1), 1), m);
        }
    }
    mat_flags_from_srt(m);
    if (!(m->flag & 1))
        m->flag |= 0xE;
    return 0;
}

static int mat_index(imp *im, int gi, char *err, size_t ec)
{
    for (int i = 0; i < im->nmat; i++)
        if (im->mats[i].gl == gi)
            return i;
    im->mats = mk_grow(im->mats, sizeof(imat) * (size_t)(im->nmat + 1));
    if (build_material(im, gi, &im->mats[im->nmat], err, ec))
        return -1;
    return im->nmat++;
}

/* gather one primitive's triangles */
static int add_primitive(imp *im, int glnode, mk_json *prim, mk_json *skin, int group,
                         char *err, size_t ec)
{
    mk_json *attr = js_get(prim, "attributes");
    int mode = js_int(js_get(prim, "mode"), 4);
    if (mode < 4) {
        mk_warn("node %d: points/lines primitive skipped", glnode);
        return 0;
    }
    int np, cp, nn = 0, cn = 0, nt = 0, ctt = 0, nc = 0, cc = 0, nj = 0, cj = 0, nw = 0, cw = 0;
    float *P = acc_read(&im->g, js_int(js_get(attr, "POSITION"), -1), &np, &cp);
    if (!P || cp != 3) {
        free(P);
        snprintf(err, ec, "node %d: primitive without POSITION", glnode);
        return -1;
    }
    float *N = js_get(attr, "NORMAL") ? acc_read(&im->g, js_int(js_get(attr, "NORMAL"), -1), &nn, &cn) : NULL;
    int nz = 0, cz = 0;
    float *Z = js_get(attr, "_ZERONORMAL") ? acc_read(&im->g, js_int(js_get(attr, "_ZERONORMAL"), -1), &nz, &cz) : NULL;
    float *T = js_get(attr, "TEXCOORD_0") ? acc_read(&im->g, js_int(js_get(attr, "TEXCOORD_0"), -1), &nt, &ctt) : NULL;
    float *C = js_get(attr, "COLOR_0") ? acc_read(&im->g, js_int(js_get(attr, "COLOR_0"), -1), &nc, &cc) : NULL;
    float *J = skin && js_get(attr, "JOINTS_0") ? acc_read(&im->g, js_int(js_get(attr, "JOINTS_0"), -1), &nj, &cj) : NULL;
    float *W = skin && js_get(attr, "WEIGHTS_0") ? acc_read(&im->g, js_int(js_get(attr, "WEIGHTS_0"), -1), &nw, &cw) : NULL;
    int ni = np, ci;
    float *I = js_get(prim, "indices") ? acc_read(&im->g, js_int(js_get(prim, "indices"), -1), &ni, &ci) : NULL;
    int mi = mat_index(im, js_int(js_get(prim, "material"), -1), err, ec);
    if (mi < 0)
        goto bad;
    itris *t = tris_for(im, group, mi, js_int(js_get(nitro(prim), "zeroNormal"), 0));
    t->has_nrm |= N != NULL;
    t->has_uv |= T != NULL;
    t->has_col |= C != NULL;
    t->colLast |= js_int(js_get(nitro(prim), "colorAfterNormal"), 0);
    float W0 = 1, H0 = 1;
    if (im->mats[mi].tex >= 0) {
        W0 = (float)im->texs[im->mats[mi].tex].w;
        H0 = (float)im->texs[im->mats[mi].tex].h;
    } else if (im->mats[mi].origW && im->mats[mi].origH) {
        W0 = im->mats[mi].origW;   /* texture lives in an external set */
        H0 = im->mats[mi].origH;
    }
    /* skin data */
    mat4 *ibm = NULL;
    int *jmap = NULL, njoint = 0;
    if (skin) {
        mk_json *joints = js_get(skin, "joints");
        njoint = js_len(joints);
        jmap = mk_alloc(sizeof(int) * (size_t)(njoint + 1));
        ibm = mk_alloc(sizeof(mat4) * (size_t)(njoint + 1));
        int nb = 0, cb = 0;
        float *B = js_get(skin, "inverseBindMatrices") ?
                   acc_read(&im->g, js_int(js_get(skin, "inverseBindMatrices"), -1), &nb, &cb) : NULL;
        for (int k = 0; k < njoint; k++) {
            int gn = js_int(js_at(joints, k), -1);
            jmap[k] = gn >= 0 ? im->glToNode[gn] : -1;
            if (B && k < nb)
                memcpy(ibm[k].m, B + 16 * k, sizeof(float) * 16);
            else
                m4_identity(&ibm[k]);
        }
        free(B);
    }
    int ntri_idx = I ? ni : np;
    int nprim = mode == 4 ? ntri_idx / 3 : ntri_idx - 2;
    for (int tri = 0; tri < nprim; tri++) {
        int vi[3];
        for (int k = 0; k < 3; k++) {
            int s;
            if (mode == 4) s = tri * 3 + k;
            else if (mode == 5) s = (tri & 1) ? (k == 0 ? tri + 1 : k == 1 ? tri : tri + 2) : tri + k;
            else s = k == 0 ? 0 : tri + k;
            vi[k] = I ? (int)I[s] : s;
            if (vi[k] < 0 || vi[k] >= np) {
                snprintf(err, ec, "node %d: index out of range", glnode);
                goto bad2;
            }
        }
        for (int k = 0; k < 3; k++) {
            int v = vi[k];
            ivtx x;
            memset(&x, 0, sizeof x);
            float p[3] = {P[3 * v], P[3 * v + 1], P[3 * v + 2]};
            float n[3] = {0, 0, 0};
            if (N && v < nn)
                memcpy(n, N + 3 * v, sizeof n);
            if (Z && v < nz && Z[v] > 0.5f)
                n[0] = n[1] = n[2] = 0;   /* the source's zero normal: lit black */
            ibind b;
            memset(&b, 0, sizeof b);
            if (skin && J && W && v < nj && v < nw) {
                float ws[4];
                int js[4], cnt = 0;
                float tot = 0;
                for (int q = 0; q < 4 && q < cw; q++)
                    if (W[(size_t)v * (size_t)cw + (size_t)q] > 1e-4f) {
                        int jj = (int)J[(size_t)v * (size_t)cj + (size_t)q];
                        if (jj < 0 || jj >= njoint)
                            continue;
                        if (jmap[jj] < 0) {
                            snprintf(err, ec, "a vertex is weighted to joint %d, a node the model drops", jj);
                            goto bad2;
                        }
                        /* the same node twice: merge */
                        int dup = -1;
                        for (int z = 0; z < cnt; z++)
                            if (jmap[js[z]] == jmap[jj])
                                dup = z;
                        if (dup >= 0)
                            ws[dup] += W[(size_t)v * (size_t)cw + (size_t)q];
                        else {
                            js[cnt] = jj;
                            ws[cnt] = W[(size_t)v * (size_t)cw + (size_t)q];
                            cnt++;
                        }
                        tot += W[(size_t)v * (size_t)cw + (size_t)q];
                    }
                if (cnt == 0) {
                    js[0] = 0;
                    ws[0] = 1;
                    cnt = 1;
                    tot = 1;
                }
                /* quantize to /256; a lone survivor is a rigid binding */
                int q256[4] = {0}, sum = 0, big = 0;
                for (int z = 0; z < cnt; z++) {
                    q256[z] = (int)(ws[z] / tot * 256 + 0.5f);
                    sum += q256[z];
                    if (q256[z] > q256[big])
                        big = z;
                }
                q256[big] += 256 - sum;
                int keep = 0;
                for (int z = 0; z < cnt; z++)
                    if (q256[z] > 0) {
                        js[keep] = js[z];
                        q256[keep] = q256[z];
                        keep++;
                    }
                cnt = keep;
                if (cnt == 1 || q256[0] >= 256) {
                    int jj = js[0];
                    b.n = 1;
                    b.node[0] = jmap[jj];
                    m4_xform(&ibm[jj], p, p);
                    m4_xform_dir(&ibm[jj], n, n);
                    inode *in = &im->nodes[jmap[jj]];
                    in->perm = 1;
                } else {
                    b.n = cnt;
                    for (int z = 0; z < cnt; z++) {
                        b.node[z] = jmap[js[z]];
                        b.w[z] = (u8)(q256[z] > 255 ? 255 : q256[z]);
                        inode *in = &im->nodes[jmap[js[z]]];
                        in->perm = 1;
                        if (!in->has_evp) {
                            in->has_evp = 1;
                            in->invM = ibm[js[z]];
                        }
                    }
                    /* keep pairs sorted so equal mixes share a slot */
                    for (int a = 0; a < cnt; a++)
                        for (int c = a + 1; c < cnt; c++)
                            if (b.node[c] < b.node[a]) {
                                int tn = b.node[a]; b.node[a] = b.node[c]; b.node[c] = tn;
                                u8 tw = b.w[a]; b.w[a] = b.w[c]; b.w[c] = tw;
                            }
                }
            } else {
                int nd = im->glToNode[glnode];
                b.n = 1;
                b.node[0] = nd;
                im->nodes[nd].perm = 1;
            }
            float l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            if (l > 0)
                for (int a = 0; a < 3; a++)
                    n[a] /= l;
            memcpy(x.p, p, sizeof p);
            memcpy(x.n, n, sizeof n);
            if (T && v < nt) {
                x.uv[0] = T[2 * v] * W0;
                x.uv[1] = T[2 * v + 1] * H0;
            }
            if (C && v < nc) {
                x.c[0] = C[(size_t)v * (size_t)cc];
                x.c[1] = C[(size_t)v * (size_t)cc + 1];
                x.c[2] = C[(size_t)v * (size_t)cc + 2];
            } else
                x.c[0] = x.c[1] = x.c[2] = 1;
            x.bind = bind_add(im, &b);
            tri_push(t, &x);
        }
    }
    free(P); free(N); free(T); free(C); free(J); free(W); free(I); free(ibm); free(jmap); free(Z);
    return 0;
bad2:
    free(ibm);
    free(jmap);
bad:
    free(P); free(N); free(T); free(C); free(J); free(W); free(I); free(Z);
    return -1;
}

/* A mesh node's draw group from its extras: by the G3D node's name when the
 * export recorded one (node order may have changed since), else by index. */
static int group_from_extras(imp *im, mk_json *nx, int ngn, int dflt)
{
    const char *nm = js_str(js_get(nx, "nodeName"), NULL);
    if (nm && *nm) {
        char cut[MK_NAME + 1];
        cpyname(cut, nm);
        for (int k = 0; k < im->nnode; k++)
            if (!strcmp(im->nodes[k].name, cut))
                return k;
    }
    if (js_get(nx, "node")) {
        int orig = js_int(js_get(nx, "node"), -1);
        /* export numbers G3D nodes from glTF node 1 */
        if (orig >= 0 && orig + 1 < ngn && im->glToNode[orig + 1] >= 0)
            return im->glToNode[orig + 1];
    }
    return dflt;
}

/* ------------------------------------------------------------ model writer */
typedef struct {
    int nslots;
    int mixSlot[256];    /* per bind: slot while its shape draws */
} slots;

static void write_node(mk_buf *b, const inode *n)
{
    float t[3], q[4], s[3], r[9];
    m4_to_trs(&n->local, t, q, s);
    quat_to_m3(q, r);
    u16 flag = 0;
    int tz = fabsf(t[0]) < 1e-7f && fabsf(t[1]) < 1e-7f && fabsf(t[2]) < 1e-7f;
    int rz = fabsf(r[0] - 1) < 1e-6f && fabsf(r[4] - 1) < 1e-6f && fabsf(r[8] - 1) < 1e-6f;
    int so = fabsf(s[0] - 1) < 1e-6f && fabsf(s[1] - 1) < 1e-6f && fabsf(s[2] - 1) < 1e-6f;
    if (tz) flag |= 1;
    if (rz) flag |= 2;
    if (so) flag |= 4;
    int piv = 0, mi = 0, rc = 0, rd = 0;
    float A = 0, B = 0;
    int pivot = !rz && !pivot_form(r, &piv, &mi, &rc, &rd, &A, &B);
    if (pivot)
        flag |= (u16)(8 | piv << 4 | mi << 8 | rc << 9 | rd << 10);
    buf_u16(b, flag);
    buf_u16(b, (u16)(!rz && !pivot ? fx16c(r[0]) : 0));
    if (!tz)
        for (int i = 0; i < 3; i++)
            buf_u32(b, (u32)fx(t[i]));
    if (!rz) {
        if (pivot) {
            buf_u16(b, (u16)fx16c(A));
            buf_u16(b, (u16)fx16c(B));
        } else
            for (int i = 1; i < 9; i++)
                buf_u16(b, (u16)fx16c(r[i]));
    }
    if (!so) {
        for (int i = 0; i < 3; i++)
            buf_u32(b, (u32)fx(s[i]));
        for (int i = 0; i < 3; i++)
            buf_u32(b, (u32)fx(s[i] != 0 ? 1 / s[i] : 0));
    }
}

static void dfs_order(imp *im, int n, int *order, int *k)
{
    order[(*k)++] = n;
    /* a child that inherits the billboard goes first: it must follow its
     * parent's BB with no restore in between */
    for (int pass = 0; pass < 2; pass++)
        for (int c = 0; c < im->nnode; c++)
            if (im->nodes[c].parent == n && c != n && im->nodes[c].inherit == !pass)
                dfs_order(im, c, order, k);
}

typedef struct {
    int tris;            /* itris index */
    int ntri, cap;
    int *tri;            /* triangle indices into that itris */
    int inl;             /* drawn inline after this node's NODEDESC, or -1 */
    int nmix;
    int mix[32];         /* bind indices needing NODEMIX */
    /* batched mode: the joints this shape re-evaluates and where they land */
    short *slotOf;       /* per node, -1 none */
    int mixBase;
} ishape;

/* --------------------------------------------------------- strips
 * One shape's triangles as runs of GX primitives: triangle strips where
 * neighbours share an edge with the winding a strip gives them, and the rest
 * as one triangle list. Vertices are the same vertex when every attribute
 * (position, normal, UV, colour, binding) is, so a strip changes only how
 * often a vertex is sent, never what is drawn. A run is {type, count, refs}
 * in out[], refs indexing T->v. Returns the number of ints written. */
static const ivtx *strip_v;
static int strip_cmp(const void *a, const void *b)
{
    int x = *(const int *)a, y = *(const int *)b;
    int c = memcmp(&strip_v[x], &strip_v[y], sizeof(ivtx));
    return c ? c : x - y;
}

static int stripify(const itris *T, const int *tri, int ntri, int *out)
{
    int nv = ntri * 3, n = 0;
    int *ord = mk_alloc(sizeof(int) * (size_t)nv), *id = mk_alloc(sizeof(int) * (size_t)nv);
    int *rep = mk_alloc(sizeof(int) * (size_t)nv);
    for (int i = 0; i < nv; i++)
        ord[i] = tri[i / 3] * 3 + i % 3;
    strip_v = T->v;
    qsort(ord, (size_t)nv, sizeof(int), strip_cmp);
    /* id per corner (corner i = triangle i/3, vertex i%3) */
    int *cornerOf = mk_alloc(sizeof(int) * (size_t)T->nv);
    for (int i = 0; i < nv; i++)
        cornerOf[ord[i]] = -1;
    for (int i = 0; i < nv; i++)
        cornerOf[tri[i / 3] * 3 + i % 3] = i;
    int nid = 0;
    for (int i = 0; i < nv; i++) {
        if (i == 0 || memcmp(&T->v[ord[i]], &T->v[ord[i - 1]], sizeof(ivtx)))
            rep[nid++] = ord[i];
        id[cornerOf[ord[i]]] = nid - 1;
    }
    free(cornerOf);
    /* triangles around each vertex */
    int *deg = mk_alloc(sizeof(int) * (size_t)(nid + 1)), *adj = mk_alloc(sizeof(int) * (size_t)nv);
    for (int i = 0; i < nv; i++)
        deg[id[i] + 1]++;
    for (int i = 0; i < nid; i++)
        deg[i + 1] += deg[i];
    int *fill = mk_alloc(sizeof(int) * (size_t)(nid + 1));
    memcpy(fill, deg, sizeof(int) * (size_t)(nid + 1));
    for (int i = 0; i < nv; i++)
        adj[fill[id[i]]++] = i / 3;
    free(fill);
    u8 *used = mk_alloc((size_t)ntri);
    int *seq = mk_alloc(sizeof(int) * (size_t)(ntri + 2)), *best = mk_alloc(sizeof(int) * (size_t)(ntri + 2));
    int *bestT = mk_alloc(sizeof(int) * (size_t)ntri), *seqT = mk_alloc(sizeof(int) * (size_t)ntri);
    int *single = mk_alloc(sizeof(int) * (size_t)ntri), nsingle = 0;
    for (int t0 = 0; t0 < ntri; t0++) {
        if (used[t0])
            continue;
        const int *c0 = &id[t0 * 3];
        if (c0[0] == c0[1] || c0[1] == c0[2] || c0[0] == c0[2]) {
            used[t0] = 1;
            single[nsingle++] = t0;
            continue;
        }
        int bl = 0;
        for (int r = 0; r < 3; r++) {
            int len = 3, nt = 1;
            seq[0] = c0[r];
            seq[1] = c0[(r + 1) % 3];
            seq[2] = c0[(r + 2) % 3];
            seqT[0] = t0;
            used[t0] = 2;
            for (;;) {
                /* triangle len-2 of the strip: (x, y, z) even, (y, x, z) odd */
                int x = seq[len - 2], y = seq[len - 1], odd = (len - 2) & 1, found = -1, z = -1;
                for (int a = deg[y]; a < deg[y + 1] && found < 0; a++) {
                    int t = adj[a];
                    if (used[t])
                        continue;
                    const int *c = &id[t * 3];
                    for (int q = 0; q < 3; q++) {
                        /* the triangle's winding, rotated to start at the
                         * strip's first vertex for this position */
                        int p0 = c[q], p1 = c[(q + 1) % 3], p2 = c[(q + 2) % 3];
                        if (!odd ? (p0 == x && p1 == y) : (p0 == y && p1 == x)) {
                            if (p2 != x && p2 != y) {
                                found = t;
                                z = p2;
                            }
                            break;
                        }
                    }
                }
                if (found < 0)
                    break;
                used[found] = 2;
                seqT[nt++] = found;
                seq[len++] = z;
            }
            for (int i = 0; i < nt; i++)
                used[seqT[i]] = 0;
            if (nt > bl - 2) {
                bl = nt + 2;
                memcpy(best, seq, sizeof(int) * (size_t)len);
                memcpy(bestT, seqT, sizeof(int) * (size_t)nt);
            }
        }
        int nt = bl - 2;
        for (int i = 0; i < nt; i++)
            used[bestT[i]] = 1;
        if (nt == 1) {
            single[nsingle++] = t0;
            continue;
        }
        out[n++] = 2;
        out[n++] = bl;
        for (int i = 0; i < bl; i++)
            out[n++] = rep[best[i]];
    }
    if (nsingle) {
        out[n++] = 0;
        out[n++] = nsingle * 3;
        for (int i = 0; i < nsingle; i++)
            for (int v = 0; v < 3; v++)
                out[n++] = tri[single[i]] * 3 + v;
    }
    free(ord);
    free(id);
    free(rep);
    free(deg);
    free(adj);
    free(used);
    free(seq);
    free(best);
    free(bestT);
    free(seqT);
    free(single);
    return n;
}

static void shape_add_tri(ishape *s, int k)
{
    if (s->ntri == s->cap) {
        s->cap = s->cap ? s->cap * 2 : 64;
        s->tri = mk_grow(s->tri, sizeof(int) * (size_t)s->cap);
    }
    s->tri[s->ntri++] = k;
}

/* Batched drawing, for skeletons whose bound joints outnumber the stack:
 * plan where one batch's joints go. need[] marks the joints the batch's
 * vertices restore or mix from; their ancestors are walked too (the root's
 * world waits in ROOT_SLOT). Fills slotOf for the needed joints and for the
 * branch points the walk must come back to, the DFS order of the walk, and
 * returns the first slot free for envelope mixes, or -1 past the stack. */
#define ROOT_SLOT 30
/* NitroSystem's render state holds this many shapes (NNS_G3D_SIZE_SHP_MAX) */
#define MK_SHAPES_DRAWN 64
/* fewer slots than this left beside the permanent joints: draw batched */
#define MIN_MIX_SLOTS 6
static int batch_plan(imp *im, const int *order, int no, const u8 *need, short *slotOf, int *walk,
                      int *nwalk)
{
    int nn = im->nnode;
    u8 *inU = mk_alloc((size_t)nn + 1);
    for (int i = 0; i < nn; i++)
        if (need[i])
            for (int a = i; a >= 0 && !inU[a]; a = im->nodes[a].parent)
                inU[a] = 1;
    int *kids = mk_alloc(sizeof(int) * (size_t)(nn + 1));
    for (int i = 0; i < nn; i++) {
        slotOf[i] = -1;
        if (inU[i] && im->nodes[i].parent >= 0)
            kids[im->nodes[i].parent]++;
    }
    int next = 0;
    *nwalk = 0;
    for (int k = 0; k < no; k++)
        if (inU[order[k]] && im->nodes[order[k]].parent >= 0)
            walk[(*nwalk)++] = order[k];
    for (int k = 0; k < *nwalk; k++)
        if (need[walk[k]])
            slotOf[walk[k]] = (short)next++;
    /* a bound root needs no walk: its world already waits in ROOT_SLOT */
    for (int i = 0; i < nn; i++)
        if (need[i] && im->nodes[i].parent < 0)
            slotOf[i] = ROOT_SLOT;
    int pool[32], npool = 0, top = next, ok = next <= ROOT_SLOT;
    for (int sl = ROOT_SLOT - 1; sl >= next; sl--)
        pool[npool++] = sl;
    int *stk = mk_alloc(sizeof(int) * (size_t)(nn + 1)), sp = 0;
    for (int k = 0; k < *nwalk && ok; k++) {
        int n = walk[k];
        while (sp > 0) {
            int t = stk[sp - 1], a = im->nodes[n].parent;
            while (a >= 0 && a != t)
                a = im->nodes[a].parent;
            if (a == t)
                break;
            if (!need[t] && slotOf[t] >= 0)
                pool[npool++] = slotOf[t];
            sp--;
        }
        if (!need[n] && kids[n] > 1) {
            if (!npool) {
                ok = 0;
                break;
            }
            slotOf[n] = (short)pool[--npool];
            if (slotOf[n] + 1 > top)
                top = slotOf[n] + 1;
        }
        stk[sp++] = n;
    }
    free(stk);
    free(kids);
    free(inU);
    return ok ? top : -1;
}

/* NODEDESC's Maya flags: 1 = this joint compensates its parent's scale,
 * 2 = this joint's inverse scale is cached for children that do */
static u8 ssc_flags(const imp *im, int n)
{
    u8 f = im->nodes[n].ssc ? 1 : 0;
    for (int c = 0; c < im->nnode; c++)
        if (im->nodes[c].parent == n && im->nodes[c].ssc)
            f |= 2;
    return f;
}

static int write_model(imp *im, const char *mdlName, mk_buf *mdl, char *err, size_t ec)
{
    int nn = im->nnode;
    /* --- stack slots: permanent for bound nodes, then temporaries for
     * nodes whose second child needs them restored */
    int *order = mk_alloc(sizeof(int) * (size_t)(nn + 1)), no = 0;
    for (int i = 0; i < nn; i++)
        if (im->nodes[i].parent < 0)
            dfs_order(im, i, order, &no);
    /* --- triangles bound rigidly to one (non-billboard) node draw inline,
     * right after that node's NODEDESC, from the current matrix; only the
     * rest restore stack slots */
    int **inl = mk_alloc(sizeof(int *) * (size_t)(im->ntris + 1));
    for (int i = 0; i < nn; i++) {
        im->nodes[i].perm = 0;
        im->nodes[i].children = 0;
    }
    for (int i = 0; i < nn; i++)
        if (im->nodes[i].parent >= 0)
            im->nodes[im->nodes[i].parent].children++;
    for (int t = 0; t < im->ntris; t++) {
        itris *T = &im->tris[t];
        inl[t] = mk_alloc(sizeof(int) * (size_t)(T->nv / 3 + 1));
        for (int k = 0; k < T->nv / 3; k++) {
            const ibind *b0 = &im->binds[T->v[k * 3].bind];
            int n = b0->n == 1 ? b0->node[0] : -1;
            for (int v = 1; v < 3 && n >= 0; v++) {
                const ibind *b = &im->binds[T->v[k * 3 + v].bind];
                if (b->n != 1 || b->node[0] != n)
                    n = -1;
            }
            if (n >= 0 && im->nodes[n].billboard && im->nodes[n].children)
                n = -1;   /* children must not inherit the camera-facing matrix */
            inl[t][k] = n;
            if (n < 0)
                for (int v = 0; v < 3; v++) {
                    const ibind *b = &im->binds[T->v[k * 3 + v].bind];
                    for (int z = 0; z < b->n; z++)
                        im->nodes[b->node[z]].perm = 1;
                }
        }
    }
    int nextSlot = 0, batched = im->forceBatched;
    for (int i = 0; i < nn; i++) {
        im->nodes[i].slot = -1;
        im->nodes[i].children = 0;
    }
    for (int i = 0; i < nn; i++)
        if (im->nodes[i].parent >= 0)
            im->nodes[im->nodes[i].parent].children++;
    /* permanent: nodes the display lists restore */
    for (int k = 0; k < no; k++)
        if (im->nodes[order[k]].perm)
            im->nodes[order[k]].slot = nextSlot++;
    /* temporary: branch points, only while their subtree is being walked;
     * the slot goes back to the pool when the walk leaves it */
    {
        int pool[32], npool = 0, maxSlot = nextSlot;
        for (int s = 30; s >= nextSlot; s--)
            pool[npool++] = s;
        int *stackN = mk_alloc(sizeof(int) * (size_t)(nn + 1)), sp = 0;
        for (int k = 0; k < no; k++) {
            int n = order[k];
            /* leaving subtrees: free temps of nodes that are not ancestors of n */
            while (sp > 0) {
                int top = stackN[sp - 1], a = im->nodes[n].parent;
                while (a >= 0 && a != top)
                    a = im->nodes[a].parent;
                if (a == top)
                    break;
                if (!im->nodes[top].perm && im->nodes[top].slot >= 0)
                    pool[npool++] = im->nodes[top].slot;
                sp--;
            }
            inode *in = &im->nodes[n];
            if (!in->perm && in->children > 1) {
                if (!npool) {
                    batched = 1;
                    break;
                }
                in->slot = pool[--npool];
                if (in->slot + 1 > maxSlot)
                    maxSlot = in->slot + 1;
            }
            stackN[sp++] = n;
        }
        free(stackN);
        (void)maxSlot;
    }
    if (nextSlot > 30)
        batched = 1;
    if (!batched) {
        /* will every restore shape's envelope mixes fit beside them? With
         * only a few slots left a shape holds a mix or two and a skinned
         * model falls into hundreds of shapes, past what the runtime draws
         * (NNS_G3D_SIZE_SHP_MAX); re-planning per shape packs them */
        int fs = 31 - nextSlot;
        if (fs < MIN_MIX_SLOTS)
            batched = 1;
        for (int t = 0; t < im->ntris && !batched; t++)
            for (int k = 0; k < im->tris[t].nv / 3 && !batched; k++) {
                int nm = 0;
                for (int v = 0; v < 3; v++)
                    nm += im->binds[im->tris[t].v[k * 3 + v].bind].n > 1;
                if (inl[t][k] < 0 && nm > fs)
                    batched = 1;
            }
    }
    if (batched) {
        /* the stack cannot hold every bound joint at once: the main walk
         * keeps only branch points (and the root, in ROOT_SLOT), and each
         * restore shape re-evaluates the joints it needs */
        nextSlot = 0;
        for (int i = 0; i < nn; i++)
            im->nodes[i].slot = -1;
        int pool[32], npool = 0;
        for (int sl = ROOT_SLOT - 1; sl >= 0; sl--)
            pool[npool++] = sl;
        int *stackN = mk_alloc(sizeof(int) * (size_t)(nn + 1)), sp = 0;
        for (int k = 0; k < no; k++) {
            int n = order[k];
            while (sp > 0) {
                int top = stackN[sp - 1], a = im->nodes[n].parent;
                while (a >= 0 && a != top)
                    a = im->nodes[a].parent;
                if (a == top)
                    break;
                if (im->nodes[top].slot >= 0 && im->nodes[top].parent >= 0)
                    pool[npool++] = im->nodes[top].slot;
                sp--;
            }
            inode *in = &im->nodes[n];
            if (in->parent < 0)
                in->slot = ROOT_SLOT;
            else if (in->children > 1) {
                if (!npool) {
                    snprintf(err, ec, "the skeleton branches deeper than the DS matrix stack can walk");
                    free(stackN);
                    free(order);
                    return -1;
                }
                in->slot = pool[--npool];
            }
            stackN[sp++] = n;
        }
        free(stackN);
        for (int i = 0; i < nn; i++)
            im->nodes[i].perm = 0;
    }
    int freeSlots = 31 - nextSlot;
    /* --- shapes: inline ones per (run, node); the rest split so each
     * shape's envelope mixes fit the free slots */
    ishape *sh = NULL;
    int nsh = 0;
    for (int t = 0; t < im->ntris; t++) {
        itris *T = &im->tris[t];
        int ntri = T->nv / 3;
        /* inline, grouped by node in first-seen order */
        for (int k = 0; k < ntri; k++) {
            if (inl[t][k] < 0)
                continue;
            int si = -1;
            for (int q = 0; q < nsh; q++)
                if (sh[q].tris == t && sh[q].inl == inl[t][k])
                    si = q;
            if (si < 0) {
                sh = mk_grow(sh, sizeof(ishape) * (size_t)(nsh + 1));
                memset(&sh[nsh], 0, sizeof(ishape));
                sh[nsh].tris = t;
                sh[nsh].inl = inl[t][k];
                si = nsh++;
            }
            shape_add_tri(&sh[si], k);
        }
        if (batched) {
            /* grow a shape triangle by triangle while its joints, their
             * walk's branch points and its mixes still fit the stack */
            u8 *need = mk_alloc((size_t)nn + 1), *trial = mk_alloc((size_t)nn + 1);
            short *slotOf = mk_alloc(sizeof(short) * (size_t)(nn + 1));
            int *walk = mk_alloc(sizeof(int) * (size_t)(nn + 1)), nwalk;
            ishape cur;
            memset(&cur, 0, sizeof cur);
            cur.tris = t;
            cur.inl = -1;
            for (int k = 0; k <= ntri; k++) {
                int flush = k == ntri;
                int nmix = cur.nmix, mixes[32];
                memcpy(mixes, cur.mix, sizeof mixes);
                if (!flush && inl[t][k] >= 0)
                    continue;
                if (!flush) {
                    memcpy(trial, need, (size_t)nn);
                    for (int v = 0; v < 3; v++) {
                        int bi = T->v[k * 3 + v].bind;
                        const ibind *b = &im->binds[bi];
                        for (int z = 0; z < b->n; z++)
                            trial[b->node[z]] = 1;
                        if (b->n > 1) {
                            int have = 0;
                            for (int q = 0; q < nmix; q++)
                                have |= mixes[q] == bi;
                            if (!have && nmix < 32)
                                mixes[nmix++] = bi;
                        }
                    }
                    int base = batch_plan(im, order, no, trial, slotOf, walk, &nwalk);
                    if (base >= 0 && base + nmix <= ROOT_SLOT) {
                        memcpy(need, trial, (size_t)nn);
                        cur.nmix = nmix;
                        memcpy(cur.mix, mixes, sizeof mixes);
                        shape_add_tri(&cur, k);
                        continue;
                    }
                    if (!cur.ntri) {
                        snprintf(err, ec, "one triangle needs more joints than the DS matrix stack holds");
                        free(order);
                        return -1;
                    }
                }
                if (cur.ntri) {
                    cur.slotOf = mk_alloc(sizeof(short) * (size_t)(nn + 1));
                    cur.mixBase = batch_plan(im, order, no, need, cur.slotOf, walk, &nwalk);
                    sh = mk_grow(sh, sizeof(ishape) * (size_t)(nsh + 1));
                    sh[nsh++] = cur;
                }
                memset(&cur, 0, sizeof cur);
                cur.tris = t;
                cur.inl = -1;
                memset(need, 0, (size_t)nn);
                if (!flush)
                    k--;   /* retry this triangle in a fresh shape */
            }
            free(need);
            free(trial);
            free(slotOf);
            free(walk);
            continue;
        }
        ishape cur;
        memset(&cur, 0, sizeof cur);
        cur.tris = t;
        cur.inl = -1;
        for (int k = 0; k < ntri; k++) {
            if (inl[t][k] >= 0)
                continue;
            int need[3], nneed = 0;
            for (int v = 0; v < 3; v++) {
                int bi = T->v[k * 3 + v].bind;
                if (im->binds[bi].n < 2)
                    continue;
                int have = 0;
                for (int q = 0; q < cur.nmix; q++)
                    if (cur.mix[q] == bi)
                        have = 1;
                for (int q = 0; q < nneed; q++)
                    if (need[q] == bi)
                        have = 1;
                if (!have)
                    need[nneed++] = bi;
            }
            if (cur.nmix + nneed > freeSlots || cur.nmix + nneed > 32) {
                if (!cur.ntri) {
                    snprintf(err, ec, "a triangle needs more envelope slots than the stack has");
                    free(order);
                    return -1;
                }
                sh = mk_grow(sh, sizeof(ishape) * (size_t)(nsh + 1));
                sh[nsh++] = cur;
                memset(&cur, 0, sizeof cur);
                cur.tris = t;
                cur.inl = -1;
                /* a mix the full shape already held is this one's to add */
                nneed = 0;
                for (int v = 0; v < 3; v++) {
                    int bi = T->v[k * 3 + v].bind, have = 0;
                    if (im->binds[bi].n < 2)
                        continue;
                    for (int q = 0; q < nneed; q++)
                        have |= need[q] == bi;
                    if (!have)
                        need[nneed++] = bi;
                }
                if (nneed > freeSlots) {
                    snprintf(err, ec, "a triangle needs more envelope slots than the stack has");
                    free(order);
                    return -1;
                }
            }
            for (int q = 0; q < nneed; q++)
                cur.mix[cur.nmix++] = need[q];
            shape_add_tri(&cur, k);
        }
        if (cur.ntri) {
            sh = mk_grow(sh, sizeof(ishape) * (size_t)(nsh + 1));
            sh[nsh++] = cur;
        }
    }
    for (int t = 0; t < im->ntris; t++)
        free(inl[t]);
    free(inl);
    /* A skeleton that leaves the plain layout a few mix slots packs a mix or
     * two a shape, and a long blended body becomes more shapes than
     * NitroSystem draws (NNS_G3D_SIZE_SHP_MAX, 64); planned per shape it
     * fits. So the plain layout is tried first, as before, and given up for
     * the batched one only when it has run over. */
    if (!batched && nsh > MK_SHAPES_DRAWN) {
        for (int q = 0; q < nsh; q++) {
            free(sh[q].tri);
            free(sh[q].slotOf);
        }
        free(sh);
        free(order);
        im->forceBatched = 1;
        return write_model(im, mdlName, mdl, err, ec);
    }
    /* billboard nodes: their skin inverse bind already put the vertices in
     * billboard space (see mk_gltf.c), so nothing moves here */
    for (int i = 0; i < nn; i++)
        if (im->nodes[i].billboard && im->nodes[i].slot < 0 && im->nodes[i].perm) {
            snprintf(err, ec, "internal: billboard node without a slot");
            free(order);
            free(sh);
            return -1;
        }

    /* --- position scale: smallest power of two that fits VTX_16 */
    float maxc = 0;
    for (int t = 0; t < im->ntris; t++)
        for (int v = 0; v < im->tris[t].nv; v++)
            for (int a = 0; a < 3; a++)
                maxc = fmaxf(maxc, fabsf(im->tris[t].v[v].p[a]));
    float ps = 1;
    while (maxc / ps >= 7.99f && ps < 65536)
        ps *= 2;
    while (ps > 1.0f / 64 && maxc / (ps / 2) < 7.99f && maxc > 0)
        ps /= 2;
    im->posScale = ps;

    /* --- display lists */
    mk_buf *dls = mk_alloc(sizeof(mk_buf) * (size_t)(nsh + 1));
    u32 *shflag = mk_alloc(sizeof(u32) * (size_t)(nsh + 1));
    int nVert = 0, nTri = 0;
    for (int s = 0; s < nsh; s++) {
        itris *T = &im->tris[sh[s].tris];
        imat *M = &im->mats[T->mat];
        int lit = (M->polyAttr & 15) != 0;
        dlw w = {&dls[s], 0, 0};
        int curSlot = -1, haveUv = 0, haveN = 0, haveC = 0;
        s32 lastUv = 0;
        u32 lastN = 0, lastC = 0;
        u32 flag = sh[s].inl >= 0 ? 0 : 8;
        int *runs = mk_alloc(sizeof(int) * (size_t)(5 * sh[s].ntri + 4));
        int nruns = stripify(T, sh[s].tri, sh[s].ntri, runs);
        for (int r = 0; r < nruns; r += 2 + runs[r + 1]) {
            u32 p1 = (u32)runs[r];
            dl_op(&w, 0x40, &p1, 1);
            nTri += runs[r] == 2 ? runs[r + 1] - 2 : runs[r + 1] / 3;
            for (int vi = 0; vi < runs[r + 1]; vi++) {
                const ivtx *x = &T->v[runs[r + 2 + vi]];
                const ibind *b = &im->binds[x->bind];
                int slot;
                if (b->n < 2)
                    slot = sh[s].slotOf ? sh[s].slotOf[b->node[0]] : im->nodes[b->node[0]].slot;
                else {
                    int q = 0;
                    while (sh[s].mix[q] != x->bind)
                        q++;
                    slot = (sh[s].slotOf ? sh[s].mixBase : nextSlot) + q;
                }
                if (sh[s].inl < 0 && slot != curSlot) {
                    u32 a = (u32)slot;
                    dl_op(&w, 0x14, &a, 1);
                    u32 sc[3] = {(u32)fx(ps), (u32)fx(ps), (u32)fx(ps)};
                    if (ps != 1)
                        dl_op(&w, 0x1B, sc, 3);
                    curSlot = slot;
                    haveN = 0;   /* lighting happens at NORMAL, with this matrix */
                }
                if (T->has_uv) {
                    s32 su = fx(x->uv[0] / 256.0f), tv = fx(x->uv[1] / 256.0f);   /* 1/16 texel */
                    su = su > 32767 ? 32767 : su < -32768 ? -32768 : su;
                    tv = tv > 32767 ? 32767 : tv < -32768 ? -32768 : tv;
                    s32 uvw = (s32)((u32)(u16)su | (u32)(u16)tv << 16);
                    if (!haveUv || uvw != lastUv) {
                        u32 a = (u32)uvw;
                        dl_op(&w, 0x22, &a, 1);
                        lastUv = uvw;
                        haveUv = 1;
                    }
                    flag |= 4;
                }
                if (lit && T->has_nrm) {
                    u32 a = 0;
                    for (int c = 0; c < 3; c++) {
                        int q = (int)lroundf(x->n[c] * 512);
                        q = q > 511 ? 511 : q < -512 ? -512 : q;
                        a |= ((u32)q & 0x3FF) << (10 * c);
                    }
                    if (!haveN || a != lastN) {
                        dl_op(&w, 0x21, &a, 1);
                        lastN = a;
                        haveN = 1;
                        haveC = 0;   /* lighting replaced the colour: resend it */
                    }
                    flag |= 1;
                }
                if (T->has_col && (!(lit && T->has_nrm) || T->colLast)) {
                    u32 a = c555(x->c);
                    if (!haveC || a != lastC) {
                        dl_op(&w, 0x20, &a, 1);
                        lastC = a;
                        haveC = 1;
                    }
                    flag |= 2;
                }
                u32 vp[2];
                s16 vx = fx16c(x->p[0] / ps), vy = fx16c(x->p[1] / ps), vz = fx16c(x->p[2] / ps);
                vp[0] = (u32)(u16)vx | (u32)(u16)vy << 16;
                vp[1] = (u32)(u16)vz;
                dl_op(&w, 0x23, vp, 2);
                nVert++;
            }
            dl_op(&w, 0x41, NULL, 0);
        }
        free(runs);
        while (w.nops)
            dl_op(&w, 0x00, NULL, 0);
        shflag[s] = flag;
    }

    /* --- SBC */
    mk_buf sbc = {0};
    int prev = -1;
    int curGroup = -2;
    for (int k = 0; k < no; k++) {
        int n = order[k];
        inode *in = &im->nodes[n];
        int par = in->parent < 0 ? n : in->parent;
        int restore = in->parent >= 0 && prev != in->parent;
        int store = in->slot >= 0;
        u8 op = 0x06 | (u8)(store && restore ? 0x60 : restore ? 0x40 : store ? 0x20 : 0);
        buf_u8(&sbc, op);
        buf_u8(&sbc, (u8)n);
        buf_u8(&sbc, (u8)par);
        buf_u8(&sbc, ssc_flags(im, n));
        if (store)
            buf_u8(&sbc, (u8)in->slot);
        if (restore) {
            if (im->nodes[in->parent].slot < 0) {
                snprintf(err, ec, "internal: node %s restores a parent without a slot", in->name);
                return -1;
            }
            buf_u8(&sbc, (u8)im->nodes[in->parent].slot);
        }
        prev = n;
        int scaled = 0, faced = 0;
        int inhChild = 0;
        for (int c = 0; c < nn; c++)
            if (im->nodes[c].parent == n && im->nodes[c].inherit)
                inhChild = 1;
        for (int q = 0; q < nsh; q++) {
            if (sh[q].inl != n)
                continue;
            if (!faced && in->billboard) {
                buf_u8(&sbc, in->billboard == 2 ? 0x08 : 0x07);
                buf_u8(&sbc, (u8)n);
                faced = 1;
            }
            itris *T = &im->tris[sh[q].tris];
            if (T->group != curGroup) {
                buf_u8(&sbc, 0x02);
                buf_u8(&sbc, (u8)(T->group < 0 ? 0 : T->group));
                buf_u8(&sbc, (u8)(T->group >= 0 ? im->nodes[T->group].visible : 1));
                curGroup = T->group;
            }
            if (!scaled && ps != 1) {
                buf_u8(&sbc, 0x0B);
                scaled = 1;
            }
            if (1) {   /* every shape: MAT also resets the vertex colour */
                buf_u8(&sbc, 0x04);
                buf_u8(&sbc, (u8)T->mat);
            }
            buf_u8(&sbc, 0x05);
            buf_u8(&sbc, (u8)q);
        }
        if (scaled)
            buf_u8(&sbc, 0x2B);
        if (in->billboard && inhChild && !faced) {
            buf_u8(&sbc, in->billboard == 2 ? 0x08 : 0x07);
            buf_u8(&sbc, (u8)n);
        }
    }
    /* billboards: turn each one's stored matrix to face the camera (batched
     * shapes do it per batch) */
    for (int i = 0; i < nn && !batched; i++)
        if (im->nodes[i].billboard && im->nodes[i].slot >= 0) {
            buf_u8(&sbc, (u8)((im->nodes[i].billboard == 2 ? 0x08 : 0x07) | 0x60));
            buf_u8(&sbc, (u8)i);
            buf_u8(&sbc, (u8)im->nodes[i].slot);
            buf_u8(&sbc, (u8)im->nodes[i].slot);
        }
    int *walk = mk_alloc(sizeof(int) * (size_t)(nn + 1));
    u8 *need = mk_alloc((size_t)nn + 1);
    for (int s = 0; s < nsh; s++) {
        itris *T = &im->tris[sh[s].tris];
        if (sh[s].inl >= 0)
            continue;
        if (sh[s].slotOf) {
            /* re-evaluate this shape's joints from the root's stored world */
            int nwalk;
            short *so = sh[s].slotOf;
            for (int i = 0; i < nn; i++)
                need[i] = 0;
            for (int ti = 0; ti < sh[s].ntri; ti++)
                for (int v = 0; v < 3; v++) {
                    const ibind *b = &im->binds[T->v[sh[s].tri[ti] * 3 + v].bind];
                    for (int z = 0; z < b->n; z++)
                        need[b->node[z]] = 1;
                }
            short tmp[256];
            batch_plan(im, order, no, need, tmp, walk, &nwalk);
            int pv = -1;
            for (int k = 0; k < nwalk; k++) {
                int n = walk[k], p = im->nodes[n].parent;
                int restore = pv != p;
                int store = so[n] >= 0;
                int src = im->nodes[p].parent < 0 ? ROOT_SLOT : so[p];
                buf_u8(&sbc, (u8)(0x06 | (store && restore ? 0x60 : restore ? 0x40 : store ? 0x20 : 0)));
                buf_u8(&sbc, (u8)n);
                buf_u8(&sbc, (u8)p);
                buf_u8(&sbc, ssc_flags(im, n));
                if (store)
                    buf_u8(&sbc, (u8)so[n]);
                if (restore)
                    buf_u8(&sbc, (u8)src);
                pv = n;
                /* a child inheriting this billboard follows it directly */
                int inh = 0;
                for (int c = 0; c < nn; c++)
                    inh |= im->nodes[c].parent == n && im->nodes[c].inherit;
                if (im->nodes[n].billboard && inh) {
                    buf_u8(&sbc, im->nodes[n].billboard == 2 ? 0x08 : 0x07);
                    buf_u8(&sbc, (u8)n);
                }
            }
            for (int i = 0; i < nn; i++)
                if (im->nodes[i].billboard && need[i] && so[i] >= 0) {
                    buf_u8(&sbc, (u8)((im->nodes[i].billboard == 2 ? 0x08 : 0x07) | 0x60));
                    buf_u8(&sbc, (u8)i);
                    buf_u8(&sbc, (u8)so[i]);
                    buf_u8(&sbc, (u8)so[i]);
                }
        }
        if (T->group != curGroup) {
            buf_u8(&sbc, 0x02);
            buf_u8(&sbc, (u8)(T->group < 0 ? 0 : T->group));
            buf_u8(&sbc, (u8)(T->group >= 0 ? im->nodes[T->group].visible : 1));
            curGroup = T->group;
        }
        for (int q = 0; q < sh[s].nmix; q++) {
            const ibind *b = &im->binds[sh[s].mix[q]];
            buf_u8(&sbc, 0x09);
            buf_u8(&sbc, (u8)((sh[s].slotOf ? sh[s].mixBase : nextSlot) + q));
            buf_u8(&sbc, (u8)b->n);
            for (int z = 0; z < b->n; z++) {
                buf_u8(&sbc, (u8)(sh[s].slotOf ? sh[s].slotOf[b->node[z]] : im->nodes[b->node[z]].slot));
                buf_u8(&sbc, (u8)b->node[z]);
                buf_u8(&sbc, b->w[z]);
            }
        }
        if (1) {   /* every shape: MAT also resets the vertex colour */
            buf_u8(&sbc, 0x04);
            buf_u8(&sbc, (u8)T->mat);
        }
        buf_u8(&sbc, 0x05);
        buf_u8(&sbc, (u8)s);
    }
    free(walk);
    free(need);
    buf_u8(&sbc, 0x01);
    buf_align(&sbc, 4);

    /* --- materials block */
    mk_buf mat = {0};
    buf_u16(&mat, 0);
    buf_u16(&mat, 0);
    {
        int nm = im->nmat;
        const char **names = mk_alloc(sizeof(char *) * (size_t)(nm + 1));
        for (int i = 0; i < nm; i++)
            names[i] = im->mats[i].name;
        u8 *zero = mk_alloc(4 * (size_t)(nm + 1));
        size_t matDictAt = mat.n;
        mk_dict_write(&mat, nm, names, 4, zero);
        /* texture and palette -> material lists */
        const char *tn[256], *pn[256];
        u8 tl[256][64], pl[256][64];
        int tc[256] = {0}, pc[256] = {0}, ntn = 0, npn = 0;
        for (int i = 0; i < nm && i < 256; i++) {
            imat *M = &im->mats[i];
            if (M->texName[0]) {
                int k = 0;
                while (k < ntn && strcmp(tn[k], M->texName)) k++;
                if (k == ntn) tn[ntn++] = M->texName;
                if (tc[k] < 64) tl[k][tc[k]++] = (u8)i;
            }
            if (M->palName[0]) {
                int k = 0;
                while (k < npn && strcmp(pn[k], M->palName)) k++;
                if (k == npn) pn[npn++] = M->palName;
                if (pc[k] < 64) pl[k][pc[k]++] = (u8)i;
            }
        }
        size_t texDictAt = mat.n;
        u8 *slots4 = mk_alloc(4 * 256);
        mk_dict_write(&mat, ntn, tn, 4, slots4);
        size_t palDictAt = mat.n;
        mk_dict_write(&mat, npn, pn, 4, slots4);
        free(slots4);
        wr16(mat.p, (u16)texDictAt);
        wr16(mat.p + 2, (u16)palDictAt);
        /* index lists */
        for (int which = 0; which < 2; which++) {
            size_t at = which ? palDictAt : texDictAt;
            int cnt = which ? npn : ntn;
            for (int k = 0; k < cnt; k++) {
                u16 ofsEntry = rd16(mat.p + at + 6);
                size_t slot = at + ofsEntry + 4 + 4 * (size_t)k;
                u16 off = (u16)mat.n;
                int c = which ? pc[k] : tc[k];
                buf_put(&mat, which ? pl[k] : tl[k], (size_t)c);
                wr16(mat.p + slot, off);
                mat.p[slot + 2] = (u8)c;
                mat.p[slot + 3] = 0;
            }
        }
        buf_align(&mat, 4);
        for (int i = 0; i < nm; i++) {
            imat *M = &im->mats[i];
            u16 ofsEntry = rd16(mat.p + matDictAt + 6);
            wr32(mat.p + matDictAt + ofsEntry + 4 + 4 * (size_t)i, (u32)mat.n);
            size_t start = mat.n;
            buf_u16(&mat, 0);
            buf_u16(&mat, 0);
            buf_u32(&mat, M->diffAmb);
            buf_u32(&mat, M->specEmi);
            buf_u32(&mat, M->polyAttr);
            buf_u32(&mat, M->polyAttrMask);
            buf_u32(&mat, M->texImageParam);
            buf_u32(&mat, 0xFFFFFFFFu);
            buf_u16(&mat, 0);
            buf_u16(&mat, M->flag);
            buf_u16(&mat, M->origW);
            buf_u16(&mat, M->origH);
            buf_u32(&mat, (u32)fx(M->magW));
            buf_u32(&mat, (u32)fx(M->magH));
            if (M->flag & 1) {
                if (!(M->flag & 2)) {
                    buf_u32(&mat, (u32)fx(M->scaleS));
                    buf_u32(&mat, (u32)fx(M->scaleT));
                }
                if (!(M->flag & 4)) {
                    buf_u16(&mat, (u16)fx16c(M->sinR));
                    buf_u16(&mat, (u16)fx16c(M->cosR));
                }
                if (!(M->flag & 8)) {
                    buf_u32(&mat, (u32)fx(M->transS));
                    buf_u32(&mat, (u32)fx(M->transT));
                }
            }
            wr16(mat.p + start + 2, (u16)(mat.n - start));
        }
        free(names);
        free(zero);
    }
    /* --- shapes block */
    mk_buf shp = {0};
    {
        const char **names = mk_alloc(sizeof(char *) * (size_t)(nsh + 1));
        char (*nb)[MK_NAME + 1] = mk_alloc((MK_NAME + 1) * (size_t)(nsh + 1));
        for (int s = 0; s < nsh; s++) {
            snprintf(nb[s], MK_NAME + 1, "polygon%d", s & 0xFFFF);
            names[s] = nb[s];
        }
        u8 *zero = mk_alloc(4 * (size_t)(nsh + 1));
        mk_dict_write(&shp, nsh, names, 4, zero);
        u16 ofsEntry = rd16(shp.p + 6);
        size_t dataAt = shp.n;
        for (int s = 0; s < nsh; s++)
            buf_zero(&shp, 16);
        for (int s = 0; s < nsh; s++) {
            buf_align(&shp, 4);
            size_t sd = dataAt + 16 * (size_t)s;
            wr32(shp.p + ofsEntry + 4 + 4 * (size_t)s, (u32)sd);
            wr16(shp.p + sd, 0);
            wr16(shp.p + sd + 2, 16);
            wr32(shp.p + sd + 4, shflag[s]);
            wr32(shp.p + sd + 8, (u32)(shp.n - sd));
            wr32(shp.p + sd + 12, (u32)dls[s].n);
            buf_put(&shp, dls[s].p, dls[s].n);
        }
        free(names);
        free(nb);
        free(zero);
    }
    /* --- nodes */
    mk_buf nodes = {0};
    {
        const char **names = mk_alloc(sizeof(char *) * (size_t)(nn + 1));
        for (int i = 0; i < nn; i++)
            names[i] = im->nodes[i].name;
        u8 *zero = mk_alloc(4 * (size_t)(nn + 1));
        mk_dict_write(&nodes, nn, names, 4, zero);
        buf_align(&nodes, 4);
        u16 ofsEntry = rd16(nodes.p + 6);
        for (int i = 0; i < nn; i++) {
            wr32(nodes.p + ofsEntry + 4 + 4 * (size_t)i, (u32)nodes.n);
            write_node(&nodes, &im->nodes[i]);
            buf_align(&nodes, 4);
        }
        free(names);
        free(zero);
    }
    /* --- envelope table */
    int anyEvp = 0;
    for (int i = 0; i < nn; i++)
        anyEvp |= im->nodes[i].has_evp;
    /* --- assemble the model */
    float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
    for (int t = 0; t < im->ntris; t++)
        for (int v = 0; v < im->tris[t].nv; v++) {
            const ivtx *x = &im->tris[t].v[v];
            const ibind *b = &im->binds[x->bind];
            float w[3];
            if (b->n < 2)
                m4_xform(&im->nodes[b->node[0]].world, x->p, w);
            else
                memcpy(w, x->p, sizeof w);
            for (int a = 0; a < 3; a++) {
                lo[a] = fminf(lo[a], w[a]);
                hi[a] = fmaxf(hi[a], w[a]);
            }
        }
    if (nVert == 0)
        for (int a = 0; a < 3; a++)
            lo[a] = hi[a] = 0;
    float bmax = 0;
    for (int a = 0; a < 3; a++)
        bmax = fmaxf(bmax, fmaxf(fabsf(lo[a]), fabsf(hi[a] - lo[a])));
    float bps = 1;
    while (bmax / bps >= 7.99f && bps < 65536)
        bps *= 2;
    size_t ofsSbc = 64 + nodes.n;
    size_t ofsMat = ofsSbc + sbc.n;
    size_t ofsShp = ofsMat + mat.n;
    size_t ofsEvp = ofsShp + shp.n;
    size_t size = ofsEvp + (anyEvp ? 84 * (size_t)nn : 0);
    buf_u32(mdl, (u32)size);
    buf_u32(mdl, (u32)ofsSbc);
    buf_u32(mdl, (u32)ofsMat);
    buf_u32(mdl, (u32)ofsShp);
    buf_u32(mdl, (u32)(anyEvp ? ofsEvp : size));
    int anySsc = 0;
    for (int i = 0; i < nn; i++)
        anySsc |= im->nodes[i].ssc;
    buf_u8(mdl, 0);
    buf_u8(mdl, (u8)(anySsc ? 1 : 0));   /* Maya when joints compensate, else standard */
    buf_u8(mdl, 0);                  /* Maya texture matrices */
    buf_u8(mdl, (u8)nn);
    buf_u8(mdl, (u8)im->nmat);
    buf_u8(mdl, (u8)nsh);
    buf_u8(mdl, (u8)(nextSlot + 0));
    buf_u8(mdl, 0);
    buf_u32(mdl, (u32)fx(ps));
    buf_u32(mdl, (u32)fx(1 / ps));
    buf_u16(mdl, (u16)(nVert > 65535 ? 65535 : nVert));
    buf_u16(mdl, (u16)(nTri > 65535 ? 65535 : nTri));
    buf_u16(mdl, (u16)(nTri > 65535 ? 65535 : nTri));
    buf_u16(mdl, 0);
    for (int a = 0; a < 3; a++)
        buf_u16(mdl, (u16)fx16c(lo[a] / bps));
    for (int a = 0; a < 3; a++)
        buf_u16(mdl, (u16)fx16c((hi[a] - lo[a]) / bps));
    buf_u32(mdl, (u32)fx(bps));
    buf_u32(mdl, (u32)fx(1 / bps));
    buf_put(mdl, nodes.p, nodes.n);
    buf_put(mdl, sbc.p, sbc.n);
    buf_put(mdl, mat.p, mat.n);
    buf_put(mdl, shp.p, shp.n);
    if (anyEvp)
        for (int i = 0; i < nn; i++) {
            mat4 M;
            if (im->nodes[i].has_evp)
                M = im->nodes[i].invM;
            else
                m4_invert(&M, &im->nodes[i].world);
            for (int r = 0; r < 4; r++)
                for (int c = 0; c < 3; c++)
                    buf_u32(mdl, (u32)fx(M.m[r * 4 + c]));
            /* the normal part: rotation of M with its scale divided out */
            for (int r = 0; r < 3; r++) {
                float l = sqrtf(M.m[r * 4] * M.m[r * 4] + M.m[r * 4 + 1] * M.m[r * 4 + 1] +
                                M.m[r * 4 + 2] * M.m[r * 4 + 2]);
                for (int c = 0; c < 3; c++)
                    buf_u32(mdl, (u32)fx(l > 0 ? M.m[r * 4 + c] / l : 0));
            }
        }
    (void)mdlName;
    for (int s = 0; s < nsh; s++)
        buf_free(&dls[s]);
    free(dls);
    free(shflag);
    for (int q = 0; q < nsh; q++) {
        free(sh[q].tri);
        free(sh[q].slotOf);
    }
    free(sh);
    free(order);
    buf_free(&sbc);
    buf_free(&mat);
    buf_free(&shp);
    buf_free(&nodes);
    return 0;
}

/* ------------------------------------------------------------ TEX0 writer */
static void write_tex0(imp *im, mk_buf *out, int forceFmt)
{
    /* encode */
    for (int i = 0; i < im->ntex; i++) {
        itex *x = &im->texs[i];
        if (x->base >= 0)
            continue;
        int fmt = forceFmt ? forceFmt : x->fmt ? x->fmt : mk_tex_choose(x->px, x->w, x->h);
        mk_tex_encode(x->px, x->w, x->h, fmt, x->color0, &x->enc);
        x->encoded = 1;
    }
    /* texture entries: unique names */
    mk_buf tdata = {0}, cdata = {0}, cidx = {0}, pdata = {0};
    int nt = 0, np = 0;
    const char *tnames[256], *pnames[256];
    u8 tslot[256 * 8], pslot[256 * 4];
    for (int i = 0; i < im->ntex && nt < 256; i++) {
        itex *x = &im->texs[i];
        if (x->base >= 0)
            continue;
        mk_texout *e = &x->enc;
        u32 addr;
        if (e->fmt == MK_TEXFMT_COMP4x4) {
            buf_align(&cdata, 8);
            while (cidx.n < cdata.n / 2)
                buf_u8(&cidx, 0);
            addr = (u32)cdata.n;
            buf_put(&cdata, e->texel.p, e->texel.n);
            buf_put(&cidx, e->idx.p, e->idx.n);
        } else {
            buf_align(&tdata, 8);
            addr = (u32)tdata.n;
            buf_put(&tdata, e->texel.p, e->texel.n);
        }
        int sw = 0, sh = 0;
        while ((8 << sw) < e->w) sw++;
        while ((8 << sh) < e->h) sh++;
        u32 param = (addr >> 3) | (u32)sw << 20 | (u32)sh << 23 | (u32)e->fmt << 26 |
                    (u32)(e->color0 ? 1 : 0) << 29;
        u32 extra = (u32)e->w | (u32)e->h << 11 | 0x80000000u;
        wr32(tslot + 8 * nt, param);
        wr32(tslot + 8 * nt + 4, extra);
        tnames[nt++] = x->name;
    }
    /* palettes: one per (texture, palette name) */
    for (int i = 0; i < im->ntex && np < 256; i++) {
        itex *x = &im->texs[i];
        itex *b = x->base >= 0 ? &im->texs[x->base] : x;
        if (b->enc.fmt == MK_TEXFMT_DIRECT)
            continue;
        int dup = 0;
        for (int k = 0; k < np; k++)
            if (!strcmp(pnames[k], x->pal))
                dup = 1;
        if (dup)
            continue;
        mk_buf pal = {0};
        if (x->base >= 0)
            mk_tex_repalette(&b->enc, x->px, &pal);
        else
            buf_put(&pal, b->enc.pal.p, b->enc.pal.n);
        int four = b->enc.fmt == MK_TEXFMT_PAL4;
        buf_align(&pdata, four ? 8 : 16);
        u16 off = (u16)(pdata.n >> 3);
        buf_put(&pdata, pal.p, pal.n);
        buf_align(&pdata, 8);
        wr16(pslot + 4 * np, off);
        wr16(pslot + 4 * np + 2, (u16)four);
        pnames[np++] = x->pal;
        buf_free(&pal);
    }
    buf_align(&tdata, 8);
    buf_align(&cdata, 8);
    while (cidx.n < cdata.n / 2)
        buf_u8(&cidx, 0);
    buf_align(&cidx, 8);
    buf_align(&pdata, 8);
    mk_buf td = {0}, pd = {0};
    mk_dict_write(&td, nt, tnames, 8, tslot);
    mk_dict_write(&pd, np, pnames, 4, pslot);
    size_t at = 0x3C;
    size_t texDict = at;
    at += td.n;
    size_t palDict = at;
    at += pd.n;
    at = (at + 7) & ~(size_t)7;
    size_t texOfs = at;
    at += tdata.n;
    size_t cmpOfs = at;
    at += cdata.n;
    size_t cidxOfs = at;
    at += cidx.n;
    size_t palOfs = at;
    at += pdata.n;
    size_t start = out->n;
    buf_put(out, "TEX0", 4);
    buf_u32(out, (u32)at);
    buf_u32(out, 0);
    buf_u16(out, (u16)(tdata.n >> 3));
    buf_u16(out, (u16)texDict);
    buf_u16(out, 0);
    buf_u16(out, 0);
    buf_u32(out, (u32)texOfs);
    buf_u32(out, 0);
    buf_u16(out, (u16)(cdata.n >> 3));
    buf_u16(out, (u16)texDict);
    buf_u16(out, 0);
    buf_u16(out, 0);
    buf_u32(out, (u32)cmpOfs);
    buf_u32(out, (u32)cidxOfs);
    buf_u32(out, 0);
    buf_u16(out, (u16)(pdata.n >> 3));
    buf_u16(out, 0);
    buf_u16(out, (u16)palDict);
    buf_u16(out, 0);
    buf_u32(out, (u32)palOfs);
    buf_put(out, td.p, td.n);
    buf_put(out, pd.p, pd.n);
    while (out->n - start < texOfs)
        buf_u8(out, 0);
    buf_put(out, tdata.p, tdata.n);
    buf_put(out, cdata.p, cdata.n);
    buf_put(out, cidx.p, cidx.n);
    buf_put(out, pdata.p, pdata.n);
    buf_free(&td);
    buf_free(&pd);
    buf_free(&tdata);
    buf_free(&cdata);
    buf_free(&cidx);
    buf_free(&pdata);
}

static void wrap_file(mk_buf *out, const char *magic, u16 ver, mk_buf *const *blocks, int nb)
{
    size_t hdr = 16 + 4 * (size_t)nb, total = hdr;
    for (int i = 0; i < nb; i++)
        total += blocks[i]->n;
    buf_put(out, magic, 4);
    buf_u16(out, 0xFEFF);
    buf_u16(out, ver);
    buf_u32(out, (u32)total);
    buf_u16(out, 16);
    buf_u16(out, (u16)nb);
    size_t o = hdr;
    for (int i = 0; i < nb; i++) {
        buf_u32(out, (u32)o);
        o += blocks[i]->n;
    }
    for (int i = 0; i < nb; i++)
        buf_put(out, blocks[i]->p, blocks[i]->n);
}

/* ------------------------------------------------------------ animations */
static float anim_duration(gltf *g, mk_json *an)
{
    float mx = 0;
    mk_json *sm = js_get(an, "samplers");
    for (int i = 0; i < js_len(sm); i++) {
        int n, c;
        float *t = acc_read(g, js_int(js_get(js_at(sm, i), "input"), -1), &n, &c);
        if (t && n)
            mx = fmaxf(mx, t[n - 1]);
        free(t);
    }
    return mx;
}

static void anim_path(const char *dir, const char *name, const char *ext, char *out, size_t cap)
{
    char clean[64];
    snprintf(clean, sizeof clean, "%s", name);
    for (char *c = clean; *c; c++)
        if (*c == '/' || *c == '\\' || *c == ':' || *c == ' ')
            *c = '_';
    snprintf(out, cap, "%s/%s.%s", dir, clean, ext);
}

static const char *pointer_of(mk_json *ch)
{
    return js_str(js_get(js_get(js_get(js_get(ch, "target"), "extensions"), "KHR_animation_pointer"),
                         "pointer"), NULL);
}

/* A clip kind carried on a carrier joint (see mk_gltf.c): the channels in
 * this animation on the node whose extras say carrier == kind and target ==
 * target. Fills T/R/S tracks; returns 1 when any was found. */
static int carrier_tracks(imp *im, mk_json *an, const char *kind, const char *target, track *tr,
                          mk_json **carrierExtras)
{
    mk_json *nodes = js_get(im->g.j, "nodes"), *chs = js_get(an, "channels"), *sms = js_get(an, "samplers");
    int found = 0;
    for (int c = 0; c < js_len(chs); c++) {
        mk_json *tg = js_get(js_at(chs, c), "target");
        int gn = js_int(js_get(tg, "node"), -1);
        mk_json *nx = nitro(js_at(nodes, gn));
        if (!nx || strcmp(js_str(js_get(nx, "carrier"), ""), kind))
            continue;
        char a[MK_NAME + 1], b[MK_NAME + 1];
        cpyname(a, js_str(js_get(nx, "target"), ""));
        cpyname(b, target);
        if (strcmp(a, b))
            continue;
        const char *p = js_str(js_get(tg, "path"), "");
        int k = !strcmp(p, "translation") ? 0 : !strcmp(p, "rotation") ? 1 : !strcmp(p, "scale") ? 2 : -1;
        if (k >= 0 && !tr[k].t && !load_track(&im->g, js_at(sms, js_int(js_get(js_at(chs, c), "sampler"), -1)), &tr[k])) {
            found = 1;
            if (carrierExtras)
                *carrierExtras = nx;
        }
    }
    return found;
}

static void free_tracks(track *tr, int n)
{
    for (int i = 0; i < n; i++) {
        free(tr[i].t);
        free(tr[i].v);
        tr[i].t = tr[i].v = NULL;
    }
}

static int write_jnt(imp *im, mk_json *an, const char *name, int nf, float fps, u32 flag, const char *path)
{
    /* per node TRS tracks */
    int nn = im->nnode;
    track *tr = mk_alloc(sizeof(track) * 3 * (size_t)(nn + 1));
    int any = 0;
    mk_json *chs = js_get(an, "channels"), *sms = js_get(an, "samplers");
    for (int c = 0; c < js_len(chs); c++) {
        mk_json *ch = js_at(chs, c), *tg = js_get(ch, "target");
        mk_json *nd = js_get(tg, "node");
        if (!nd)
            continue;
        int gn = js_int(nd, -1);
        int in = gn >= 0 ? im->glToNode[gn] : -1;
        const char *p = js_str(js_get(tg, "path"), "");
        int k = !strcmp(p, "translation") ? 0 : !strcmp(p, "rotation") ? 1 : !strcmp(p, "scale") ? 2 : -1;
        if (in < 0 && gn >= 0 && im->sscComp && im->sscComp[gn] >= 0) {
            /* a compensation node's translation is its joint's; its scale is
             * the parent's inverse, which the runtime derives */
            if (k != 0)
                continue;
            in = im->sscComp[gn];
        } else if (in >= 0 && k == 0 && im->nodes[in].ssc)
            continue;   /* the joint under a compensation node sits at its origin */
        if (in < 0 || k < 0)
            continue;
        if (!load_track(&im->g, js_at(sms, js_int(js_get(ch, "sampler"), -1)), &tr[in * 3 + k]))
            any = 1;
    }
    if (!any) {
        free(tr);
        return 0;
    }
    mk_buf a = {0};
    buf_u8(&a, 'J');
    buf_u8(&a, 0);
    buf_u8(&a, 'A');
    buf_u8(&a, 'C');
    buf_u16(&a, (u16)nf);
    buf_u16(&a, (u16)nn);
    buf_u32(&a, flag);
    buf_u32(&a, 0);   /* ofsRot3, patched */
    buf_u32(&a, 0);   /* ofsRot5 */
    size_t ofsArr = a.n;
    buf_zero(&a, 2 * (size_t)nn);
    buf_align(&a, 4);
    mk_buf data = {0};   /* arrays appended after the tags */
    rotpool rp = {0};
    typedef struct { size_t tagAt; size_t fixups[16]; size_t fixdata[16]; int nfix; } tagfix;
    tagfix *tf = mk_alloc(sizeof(tagfix) * (size_t)(nn + 1));
    float *T = mk_alloc(sizeof(float) * 3 * (size_t)nf), *S = mk_alloc(sizeof(float) * 3 * (size_t)nf);
    float *R = mk_alloc(sizeof(float) * 9 * (size_t)nf);
    for (int n = 0; n < nn; n++) {
        inode *in = &im->nodes[n];
        float bt[3], bq[4], bs[3], br[9];
        m4_to_trs(&in->local, bt, bq, bs);
        quat_to_m3(bq, br);
        for (int f = 0; f < nf; f++) {
            float time = (float)f / fps;
            float t[3] = {bt[0], bt[1], bt[2]}, q[4] = {bq[0], bq[1], bq[2], bq[3]}, s[3] = {bs[0], bs[1], bs[2]};
            if (in->gl >= 0) {
                if (tr[n * 3].t) sample(&tr[n * 3], time, t);
                if (tr[n * 3 + 1].t) sample(&tr[n * 3 + 1], time, q);
                if (tr[n * 3 + 2].t) sample(&tr[n * 3 + 2], time, s);
            }
            memcpy(T + 3 * f, t, sizeof t);
            memcpy(S + 3 * f, s, sizeof s);
            quat_to_m3(q, R + 9 * f);
        }
        tf[n].tagAt = a.n;
        wr16(a.p + ofsArr + 2 * (size_t)n, (u16)a.n);
        u32 tag = (u32)n << 24;
        size_t tagPos = a.n;
        buf_u32(&a, 0);
        /* translation */
        int tconst[3], tzero = 1, tbase = 1;
        for (int k = 0; k < 3; k++) {
            tconst[k] = 1;
            for (int f = 1; f < nf; f++)
                if (fx(T[3 * f + k]) != fx(T[k]))
                    tconst[k] = 0;
            for (int f = 0; f < nf; f++) {
                if (fx(T[3 * f + k]) != 0) tzero = 0;
                if (fx(T[3 * f + k]) != fx(bt[k])) tbase = 0;
            }
        }
        if (tzero)
            tag |= 2;
        else if (tbase)
            tag |= 4;
        else
            for (int k = 0; k < 3; k++) {
                if (tconst[k]) {
                    tag |= 8u << k;
                    buf_u32(&a, (u32)fx(T[k]));
                } else {
                    buf_u32(&a, 0);   /* info: step 1, fx32 */
                    tf[n].fixups[tf[n].nfix] = a.n;
                    tf[n].fixdata[tf[n].nfix++] = data.n;
                    buf_u32(&a, 0);
                    for (int f = 0; f < nf; f++)
                        buf_u32(&data, (u32)fx(T[3 * f + k]));
                }
            }
        /* rotation */
        int rconst = 1, rid = 1, rbase = 1;
        for (int f = 0; f < nf; f++)
            for (int k = 0; k < 9; k++) {
                if (f && fabsf(R[9 * f + k] - R[k]) > 1.0f / 8192) rconst = 0;
                if (fabsf(R[9 * f + k] - (k % 4 == 0)) > 1.0f / 8192) rid = 0;
                if (fabsf(R[9 * f + k] - br[k]) > 1.0f / 8192) rbase = 0;
            }
        if (rid)
            tag |= 0x40;
        else if (rbase)
            tag |= 0x80;
        else if (rconst) {
            tag |= 0x100;
            buf_u32(&a, rot_index(&rp, R));
        } else {
            buf_u32(&a, 0);
            tf[n].fixups[tf[n].nfix] = a.n;
            tf[n].fixdata[tf[n].nfix++] = data.n;
            buf_u32(&a, 0);
            for (int f = 0; f < nf; f++)
                buf_u16(&data, rot_index(&rp, R + 9 * f));
            buf_align(&data, 4);
        }
        /* scale */
        int sone = 1, sbase = 1, sconst[3];
        for (int k = 0; k < 3; k++) {
            sconst[k] = 1;
            for (int f = 0; f < nf; f++) {
                if (fx(S[3 * f + k]) != 4096) sone = 0;
                if (fx(S[3 * f + k]) != fx(bs[k])) sbase = 0;
                if (f && fx(S[3 * f + k]) != fx(S[k])) sconst[k] = 0;
            }
        }
        if (sone)
            tag |= 0x200;
        else if (sbase)
            tag |= 0x400;
        else
            for (int k = 0; k < 3; k++) {
                if (sconst[k]) {
                    tag |= 0x800u << k;
                    buf_u32(&a, (u32)fx(S[k]));
                    buf_u32(&a, (u32)fx(S[k] != 0 ? 1 / S[k] : 0));
                } else {
                    buf_u32(&a, 0);
                    tf[n].fixups[tf[n].nfix] = a.n;
                    tf[n].fixdata[tf[n].nfix++] = data.n;
                    buf_u32(&a, 0);
                    for (int f = 0; f < nf; f++) {
                        buf_u32(&data, (u32)fx(S[3 * f + k]));
                        buf_u32(&data, (u32)fx(S[3 * f + k] != 0 ? 1 / S[3 * f + k] : 0));
                    }
                }
            }
        if ((tag & 0x00FFFFFFu) == (2 | 0x40 | 0x200))
            tag = (tag & 0xFF000000u) | 1;   /* identity */
        if (tag & 1)
            a.n = tagPos + 4, tf[n].nfix = 0;
        wr32(a.p + tagPos, tag);
    }
    /* data, rot3, rot5 follow the tags */
    buf_align(&a, 4);
    size_t dataAt = a.n;
    buf_put(&a, data.p, data.n);
    buf_align(&a, 4);
    for (int n = 0; n < nn; n++)
        for (int k = 0; k < tf[n].nfix; k++)
            wr32(a.p + tf[n].fixups[k], (u32)(dataAt + tf[n].fixdata[k]));
    wr32(a.p + 12, (u32)a.n);
    buf_put(&a, rp.rot3.p, rp.rot3.n);
    buf_align(&a, 4);
    wr32(a.p + 16, (u32)a.n);
    buf_put(&a, rp.rot5.p, rp.rot5.n);
    buf_align(&a, 4);
    mk_buf file = {0};
    g3d_file(&file, "BCA0", 1, "JNT0", name, &a);
    mk_write_file(path, file.p, file.n);
    buf_free(&file);
    buf_free(&a);
    buf_free(&data);
    buf_free(&rp.rot3);
    buf_free(&rp.rot5);
    for (int i = 0; i < 3 * nn; i++) {
        free(tr[i].t);
        free(tr[i].v);
    }
    free(tr);
    free(tf);
    free(T);
    free(S);
    free(R);
    return 1;
}

/* per-material raw tracks from extras or pointer channels */
static int write_srt(imp *im, mk_json *an, const char *name, int nf, float fps, u32 flag, const char *path)
{
    mk_json *ex = nitro(an), *raw = js_get(ex, "srt");
    int nm = im->nmat;
    float *v = mk_alloc(sizeof(float) * 6 * (size_t)nf * (size_t)(nm + 1));
    int *has = mk_alloc(sizeof(int) * (size_t)(nm + 1));
    int any = 0;
    for (int i = 0; i < nm; i++) {
        imat *M = &im->mats[i];
        mk_json *r = js_get(raw, M->name);
        if (r) {
            for (int f = 0; f < nf; f++) {
                mk_json *e = js_at(r, f < js_len(r) ? f : js_len(r) - 1);
                for (int k = 0; k < 6; k++)
                    v[((size_t)i * (size_t)nf + (size_t)f) * 6 + (size_t)k] = (float)js_num(js_at(e, k), 0);
            }
            has[i] = any = 1;
            continue;
        }
        {
            track cr[3];
            memset(cr, 0, sizeof cr);
            if (carrier_tracks(im, an, "texsrt", M->name, cr, NULL)) {
                for (int f = 0; f < nf; f++) {
                    float t3[3] = {0, 0, 0}, q4[4] = {0, 0, 0, 1}, s3[3] = {1, 1, 1}, tm = (float)f / fps;
                    if (cr[0].t) sample(&cr[0], tm, t3);
                    if (cr[1].t) sample(&cr[1], tm, q4);
                    if (cr[2].t) sample(&cr[2], tm, s3);
                    float ang = 2 * atan2f(q4[2], q4[3]);
                    float *o = &v[((size_t)i * (size_t)nf + (size_t)f) * 6];
                    o[0] = s3[0]; o[1] = s3[1]; o[2] = sinf(ang); o[3] = cosf(ang); o[4] = t3[0]; o[5] = t3[1];
                }
                free_tracks(cr, 3);
                has[i] = any = 1;
                continue;
            }
        }
        /* KHR_texture_transform pointer channels */
        track tk[3];
        memset(tk, 0, sizeof tk);
        int got = 0;
        mk_json *chs = js_get(an, "channels"), *sms = js_get(an, "samplers");
        for (int c = 0; c < js_len(chs); c++) {
            const char *p = pointer_of(js_at(chs, c));
            char pre[96];
            snprintf(pre, sizeof pre, "/materials/%d/pbrMetallicRoughness/baseColorTexture/extensions/KHR_texture_transform/", M->gl);
            if (!p || strncmp(p, pre, strlen(pre)))
                continue;
            const char *prop = p + strlen(pre);
            int k = !strcmp(prop, "offset") ? 0 : !strcmp(prop, "rotation") ? 1 : !strcmp(prop, "scale") ? 2 : -1;
            if (k >= 0 && !load_track(&im->g, js_at(sms, js_int(js_get(js_at(chs, c), "sampler"), -1)), &tk[k]))
                got = 1;
        }
        if (!got)
            continue;
        /* a property the clip does not animate keeps the material's own value */
        mk_json *kt = js_get(js_get(js_get(js_get(js_at(js_get(im->g.j, "materials"), M->gl),
                                                  "pbrMetallicRoughness"), "baseColorTexture"),
                                    "extensions"), "KHR_texture_transform");
        float off0[2] = {(float)js_num(js_at(js_get(kt, "offset"), 0), 0),
                         (float)js_num(js_at(js_get(kt, "offset"), 1), 0)};
        float rot0 = (float)js_num(js_get(kt, "rotation"), 0);
        float sc0[2] = {(float)js_num(js_at(js_get(kt, "scale"), 0), 1),
                        (float)js_num(js_at(js_get(kt, "scale"), 1), 1)};
        for (int f = 0; f < nf; f++) {
            float off[2] = {off0[0], off0[1]}, rot = rot0, sc[2] = {sc0[0], sc0[1]};
            float t = (float)f / fps;
            if (tk[0].t) sample(&tk[0], t, off);
            if (tk[1].t) sample(&tk[1], t, &rot);
            if (tk[2].t) sample(&tk[2], t, sc);
            imat tmp = *M;
            khr_to_maya(off[0], off[1], rot, sc[0], sc[1], &tmp);
            float *o = &v[((size_t)i * (size_t)nf + (size_t)f) * 6];
            o[0] = tmp.scaleS; o[1] = tmp.scaleT; o[2] = tmp.sinR; o[3] = tmp.cosR; o[4] = tmp.transS; o[5] = tmp.transT;
        }
        for (int k = 0; k < 3; k++) {
            free(tk[k].t);
            free(tk[k].v);
        }
        has[i] = any = 1;
    }
    if (!any) {
        free(v);
        free(has);
        return 0;
    }
    /* struct: header, dict(material -> 10 u32), then arrays */
    const char *names[256];
    int idx[256], cnt = 0;
    for (int i = 0; i < nm && cnt < 256; i++)
        if (has[i]) {
            names[cnt] = im->mats[i].name;
            idx[cnt++] = i;
        }
    u8 *slots = mk_alloc(40 * (size_t)cnt);
    mk_buf a = {0};
    buf_u8(&a, 'M');
    buf_u8(&a, 0);
    buf_u8(&a, 'T');
    buf_u8(&a, 'A');
    buf_u16(&a, (u16)nf);
    buf_u8(&a, (u8)flag);
    buf_u8(&a, 0);
    size_t dictAt = a.n;
    mk_dict_write(&a, cnt, names, 40, slots);
    buf_align(&a, 4);
    u16 ofsEntry = rd16(a.p + dictAt + 6);
    for (int e = 0; e < cnt; e++) {
        const float *base = &v[(size_t)idx[e] * (size_t)nf * 6];
        size_t slot = dictAt + ofsEntry + 4 + 40 * (size_t)e;
        /* component order in the slot: scaleS, scaleT, rot, transS, transT */
        static const int comp[5] = {0, 1, -1, 4, 5};
        for (int c = 0; c < 5; c++) {
            u32 info, data;
            if (comp[c] < 0) {
                int cst = 1;
                for (int f = 1; f < nf; f++)
                    if (fx16c(base[6 * f + 2]) != fx16c(base[2]) || fx16c(base[6 * f + 3]) != fx16c(base[3]))
                        cst = 0;
                if (cst) {
                    info = 0x20000000u;
                    data = (u32)(u16)fx16c(base[2]) | (u32)(u16)fx16c(base[3]) << 16;
                } else {
                    info = 0;
                    buf_align(&a, 4);
                    data = (u32)a.n;
                    for (int f = 0; f < nf; f++) {
                        buf_u16(&a, (u16)fx16c(base[6 * f + 2]));
                        buf_u16(&a, (u16)fx16c(base[6 * f + 3]));
                    }
                }
            } else {
                int k = comp[c], cst = 1;
                for (int f = 1; f < nf; f++)
                    if (fx(base[6 * f + k]) != fx(base[k]))
                        cst = 0;
                if (cst) {
                    info = 0x20000000u;
                    data = (u32)fx(base[k]);
                } else {
                    info = 0;
                    buf_align(&a, 4);
                    data = (u32)a.n;
                    for (int f = 0; f < nf; f++)
                        buf_u32(&a, (u32)fx(base[6 * f + k]));
                }
            }
            wr32(a.p + slot + 8 * (size_t)c, info);
            wr32(a.p + slot + 8 * (size_t)c + 4, data);
        }
    }
    buf_align(&a, 4);
    mk_buf file = {0};
    g3d_file(&file, "BTA0", 1, "SRT0", name, &a);
    mk_write_file(path, file.p, file.n);
    buf_free(&file);
    buf_free(&a);
    free(slots);
    free(v);
    free(has);
    return 1;
}

static int write_matc(imp *im, mk_json *an, const char *name, int nf, float fps, u32 flag, const char *path)
{
    mk_json *raw = js_get(nitro(an), "matcolor");
    int nm = im->nmat;
    u16 *v = mk_alloc(sizeof(u16) * 5 * (size_t)nf * (size_t)(nm + 1));
    int *has = mk_alloc(sizeof(int) * (size_t)(nm + 1)), any = 0;
    for (int i = 0; i < nm; i++) {
        imat *M = &im->mats[i];
        mk_json *r = js_get(raw, M->name);
        if (r) {
            for (int f = 0; f < nf; f++) {
                mk_json *e = js_at(r, f < js_len(r) ? f : js_len(r) - 1);
                for (int k = 0; k < 5; k++)
                    v[((size_t)i * (size_t)nf + (size_t)f) * 5 + (size_t)k] = (u16)js_int(js_at(e, k), 0);
            }
            has[i] = any = 1;
            continue;
        }
        {
            track cr[3];
            memset(cr, 0, sizeof cr);
            if (carrier_tracks(im, an, "matcolor", M->name, cr, NULL)) {
                for (int f = 0; f < nf; f++) {
                    float t3[3] = {0, 0, 0}, s3[3] = {0, 31, 1}, tm = (float)f / fps;
                    if (cr[0].t) sample(&cr[0], tm, t3);
                    if (cr[2].t) sample(&cr[2], tm, s3);
                    u16 *o = &v[((size_t)i * (size_t)nf + (size_t)f) * 5];
                    o[0] = (u16)lroundf(t3[0]);
                    o[1] = (u16)lroundf(t3[1]);
                    o[2] = (u16)lroundf(t3[2]);
                    o[3] = (u16)lroundf(s3[0]);
                    o[4] = (u16)lroundf(s3[1]);
                }
                free_tracks(cr, 3);
                has[i] = any = 1;
                continue;
            }
        }
        track bc = {0}, em = {0};
        mk_json *chs = js_get(an, "channels"), *sms = js_get(an, "samplers");
        char p1[64], p2[64];
        snprintf(p1, sizeof p1, "/materials/%d/pbrMetallicRoughness/baseColorFactor", M->gl);
        snprintf(p2, sizeof p2, "/materials/%d/emissiveFactor", M->gl);
        for (int c = 0; c < js_len(chs); c++) {
            const char *p = pointer_of(js_at(chs, c));
            if (!p)
                continue;
            mk_json *smp = js_at(sms, js_int(js_get(js_at(chs, c), "sampler"), -1));
            if (!strcmp(p, p1))
                load_track(&im->g, smp, &bc);
            else if (!strcmp(p, p2))
                load_track(&im->g, smp, &em);
        }
        if (!bc.t && !em.t)
            continue;
        for (int f = 0; f < nf; f++) {
            float b4[4] = {1, 1, 1, (float)((M->polyAttr >> 16) & 31) / 31}, e3[3] = {0, 0, 0};
            if (bc.t) sample(&bc, (float)f / fps, b4);
            if (em.t) sample(&em, (float)f / fps, e3);
            u16 *o = &v[((size_t)i * (size_t)nf + (size_t)f) * 5];
            float half[3] = {b4[0] / 2, b4[1] / 2, b4[2] / 2};
            o[0] = c555(b4);
            o[1] = c555(half);
            o[2] = 0;
            o[3] = c555(e3);
            o[4] = (u16)(b4[3] * 31 + 0.5f);
        }
        free(bc.t); free(bc.v); free(em.t); free(em.v);
        has[i] = any = 1;
    }
    if (!any) {
        free(v);
        free(has);
        return 0;
    }
    const char *names[256];
    int idx[256], cnt = 0;
    for (int i = 0; i < nm && cnt < 256; i++)
        if (has[i]) {
            names[cnt] = im->mats[i].name;
            idx[cnt++] = i;
        }
    u8 *slots = mk_alloc(20 * (size_t)cnt);
    mk_buf a = {0};
    buf_u8(&a, 'M');
    buf_u8(&a, 0);
    buf_u8(&a, 'M');
    buf_u8(&a, 'A');
    buf_u16(&a, (u16)nf);
    buf_u16(&a, (u16)flag);
    size_t dictAt = a.n;
    mk_dict_write(&a, cnt, names, 20, slots);
    buf_align(&a, 4);
    u16 ofsEntry = rd16(a.p + dictAt + 6);
    for (int e = 0; e < cnt; e++) {
        const u16 *base = &v[(size_t)idx[e] * (size_t)nf * 5];
        size_t slot = dictAt + ofsEntry + 4 + 20 * (size_t)e;
        /* slot order: diffuse, ambient, specular, emission, alpha */
        for (int k = 0; k < 5; k++) {
            int cst = 1;
            for (int f = 1; f < nf; f++)
                if (base[5 * f + k] != base[k])
                    cst = 0;
            u32 info;
            if (cst)
                info = 0x20000000u | base[k];
            else {
                if (k < 4)
                    buf_align(&a, 2);
                info = (u32)a.n;
                for (int f = 0; f < nf; f++) {
                    if (k < 4)
                        buf_u16(&a, base[5 * f + k]);
                    else
                        buf_u8(&a, (u8)base[5 * f + k]);
                }
            }
            wr32(a.p + slot + 4 * (size_t)k, info);
        }
    }
    buf_align(&a, 4);
    mk_buf file = {0};
    g3d_file(&file, "BMA0", 1, "MAT0", name, &a);
    mk_write_file(path, file.p, file.n);
    buf_free(&file);
    buf_free(&a);
    free(slots);
    free(v);
    free(has);
    return 1;
}

static int write_vis(imp *im, mk_json *an, const char *name, int nf, float fps, const char *path)
{
    int nn = im->nnode;
    u8 *vis = mk_alloc((size_t)nn * (size_t)nf);
    memset(vis, 1, (size_t)nn * (size_t)nf);
    for (int n = 0; n < nn; n++)
        memset(vis + (size_t)n * (size_t)nf, im->nodes[n].visible, (size_t)nf);
    int any = 0;
    mk_json *raw = js_get(nitro(an), "visibility");
    if (raw) {
        for (int n = 0; n < nn && n < js_len(raw); n++)
            for (int f = 0; f < nf; f++)
                vis[(size_t)n * (size_t)nf + (size_t)f] = (u8)js_int(js_at(js_at(raw, n), f), 1);
        any = 1;
    } else {
        mk_json *chs = js_get(an, "channels"), *sms = js_get(an, "samplers");
        for (int c = 0; c < js_len(chs); c++) {
            const char *p = pointer_of(js_at(chs, c));
            int gn;
            if (!p || sscanf(p, "/nodes/%d/extensions/KHR_node_visibility/visible", &gn) != 1)
                continue;
            /* a mesh node: its draw group, else the node itself */
            mk_json *gnj = js_at(js_get(im->g.j, "nodes"), gn);
            int target = gn >= 0 && gn < js_len(js_get(im->g.j, "nodes")) ? im->glToNode[gn] : -1;
            target = group_from_extras(im, nitro(gnj), js_len(js_get(im->g.j, "nodes")), target);
            if (target < 0)
                continue;
            track t = {0};
            if (load_track(&im->g, js_at(sms, js_int(js_get(js_at(chs, c), "sampler"), -1)), &t))
                continue;
            for (int f = 0; f < nf; f++) {
                float x = 1;
                sample(&t, (float)f / fps, &x);
                vis[(size_t)target * (size_t)nf + (size_t)f] = x >= 0.5f;
            }
            free(t.t);
            free(t.v);
            any = 1;
        }
    }
    if (!any)
        for (int n = 0; n < nn; n++) {
            track cr[3];
            memset(cr, 0, sizeof cr);
            if (!carrier_tracks(im, an, "visibility", im->nodes[n].name, cr, NULL))
                continue;
            for (int f = 0; f < nf; f++) {
                float s3[3] = {1, 1, 1};
                if (cr[2].t)
                    sample(&cr[2], (float)f / fps, s3);
                vis[(size_t)n * (size_t)nf + (size_t)f] = s3[0] >= 0.5f;
            }
            free_tracks(cr, 3);
            any = 1;
        }
    if (!any) {
        free(vis);
        return 0;
    }
    mk_buf a = {0};
    buf_u8(&a, 'V');
    buf_u8(&a, 0);
    buf_u8(&a, 'V');
    buf_u8(&a, 'A');
    buf_u16(&a, (u16)nf);
    buf_u16(&a, (u16)nn);
    size_t words = ((size_t)nn * (size_t)nf + 31) / 32;
    buf_u16(&a, (u16)(12 + 4 * words));
    buf_u16(&a, 0);
    u32 *bits = mk_alloc(4 * words + 4);
    for (int f = 0; f < nf; f++)
        for (int n = 0; n < nn; n++)
            if (vis[(size_t)n * (size_t)nf + (size_t)f]) {
                u32 pos = (u32)f * (u32)nn + (u32)n;
                bits[pos >> 5] |= 1u << (pos & 31);
            }
    for (size_t w = 0; w < words; w++)
        buf_u32(&a, bits[w]);
    mk_buf file = {0};
    g3d_file(&file, "BVA0", 1, "VIS0", name, &a);
    mk_write_file(path, file.p, file.n);
    buf_free(&file);
    buf_free(&a);
    free(bits);
    free(vis);
    (void)fps;
    return 1;
}

static int write_pat(imp *im, mk_json *an, const char *name, int nf, float fps, const char *path)
{
    mk_json *pat = js_get(nitro(an), "pattern"), *built = NULL;
    if (!pat) {
        /* from carriers: translation = (texture index, palette index) into
         * the name tables the carrier's extras hold */
        mk_buf b = {0};
        buf_u8(&b, '{');
        int first = 1;
        for (int i = 0; i < im->nmat; i++) {
            track cr[3];
            memset(cr, 0, sizeof cr);
            mk_json *cx = NULL;
            if (!carrier_tracks(im, an, "texpat", im->mats[i].name, cr, &cx) || !cr[0].t) {
                free_tracks(cr, 3);
                continue;
            }
            mk_json *tn = js_get(cx, "textures"), *pn = js_get(cx, "palettes");
            buf_printf(&b, "%s\"%s\":[", first ? "" : ",", im->mats[i].name);
            first = 0;
            for (int f = 0; f < nf; f++) {
                float t3[3] = {0, -1, 0};
                sample(&cr[0], (float)f / fps, t3);
                buf_printf(&b, "%s[\"%s\",\"%s\"]", f ? "," : "",
                           js_str(js_at(tn, (int)lroundf(t3[0])), ""),
                           t3[1] >= 0 ? js_str(js_at(pn, (int)lroundf(t3[1])), "") : "");
            }
            buf_u8(&b, ']');
            free_tracks(cr, 3);
        }
        buf_u8(&b, '}');
        char err[64];
        built = mk_json_parse((const char *)b.p, b.n, err, sizeof err);
        buf_free(&b);
        pat = built;
    }
    if (!pat || pat->type != JS_OBJ || !pat->n) {
        mk_json_free(built);
        return 0;
    }
    /* name tables */
    const char *tn[256], *pn[256];
    int ntn = 0, npn = 0;
    for (int m = 0; m < pat->n; m++)
        for (int f = 0; f < js_len(pat->kids[m]); f++) {
            mk_json *e = js_at(pat->kids[m], f);
            const char *t = js_str(js_at(e, 0), ""), *p = js_str(js_at(e, 1), "");
            int k;
            for (k = 0; k < ntn && strcmp(tn[k], t); k++)
                ;
            if (k == ntn && ntn < 255)
                tn[ntn++] = t;
            if (*p) {
                for (k = 0; k < npn && strcmp(pn[k], p); k++)
                    ;
                if (k == npn && npn < 255)
                    pn[npn++] = p;
            }
        }
    const char *mnames[256];
    int cnt = 0;
    for (int m = 0; m < pat->n && cnt < 256; m++)
        mnames[cnt++] = pat->keys[m];
    u8 *slots = mk_alloc(8 * (size_t)cnt);
    mk_buf a = {0};
    buf_u8(&a, 'M');
    buf_u8(&a, 0);
    buf_u8(&a, 'T');
    buf_u8(&a, 'P');
    buf_u16(&a, (u16)nf);
    buf_u8(&a, (u8)ntn);
    buf_u8(&a, (u8)npn);
    buf_u16(&a, 0);
    buf_u16(&a, 0);
    size_t dictAt = a.n;
    mk_dict_write(&a, cnt, mnames, 8, slots);
    buf_align(&a, 4);
    u16 ofsEntry = rd16(a.p + dictAt + 6);
    for (int m = 0; m < cnt; m++) {
        mk_json *fr = pat->kids[m];
        size_t at = a.n;
        int nfv = 0, prevT = -1, prevP = -2;
        for (int f = 0; f < nf; f++) {
            mk_json *e = js_at(fr, f < js_len(fr) ? f : js_len(fr) - 1);
            const char *t = js_str(js_at(e, 0), ""), *p = js_str(js_at(e, 1), "");
            int ti = 0, pi = 255;
            while (ti < ntn && strcmp(tn[ti], t)) ti++;
            if (*p)
                for (pi = 0; pi < npn && strcmp(pn[pi], p); pi++)
                    ;
            if (ti == prevT && pi == prevP)
                continue;
            buf_u16(&a, (u16)f);
            buf_u8(&a, (u8)ti);
            buf_u8(&a, (u8)pi);
            prevT = ti;
            prevP = pi;
            nfv++;
        }
        size_t slot = dictAt + ofsEntry + 4 + 8 * (size_t)m;
        wr16(a.p + slot, (u16)nfv);
        wr16(a.p + slot + 2, 0);
        /* ratioDataFrame: a first guess at the FV index for a frame */
        wr16(a.p + slot + 4, (u16)(s16)(nf > 0 ? (nfv * 4096) / nf : 0));
        wr16(a.p + slot + 6, (u16)at);
    }
    buf_align(&a, 4);
    wr16(a.p + 8, (u16)a.n);
    for (int k = 0; k < ntn; k++) {
        char nm[16] = {0};
        memcpy(nm, tn[k], strnlen(tn[k], 16));
        buf_put(&a, nm, 16);
    }
    wr16(a.p + 10, (u16)a.n);
    for (int k = 0; k < npn; k++) {
        char nm[16] = {0};
        memcpy(nm, pn[k], strnlen(pn[k], 16));
        buf_put(&a, nm, 16);
    }
    mk_buf file = {0};
    g3d_file(&file, "BTP0", 1, "PAT0", name, &a);
    mk_write_file(path, file.p, file.n);
    buf_free(&file);
    buf_free(&a);
    free(slots);
    mk_json_free(built);
    return 1;
}

/* ------------------------------------------------------------ entry */
int mk_import_gltf(const mk_import_opts *o, char *err, size_t ec)
{
    imp im;
    memset(&im, 0, sizeof im);
    if (gltf_open(o->gltfPath, &im.g, err, ec))
        return -1;
    mk_json *J = im.g.j;
    mk_json *gn = js_get(J, "nodes");
    int ngn = js_len(gn);
    int *gpar = mk_alloc(sizeof(int) * (size_t)(ngn + 1));
    for (int i = 0; i < ngn; i++)
        gpar[i] = -1;
    for (int i = 0; i < ngn; i++) {
        mk_json *ch = js_get(js_at(gn, i), "children");
        for (int k = 0; k < js_len(ch); k++) {
            int c = js_int(js_at(ch, k), -1);
            if (c >= 0 && c < ngn)
                gpar[c] = i;
        }
    }
    /* scene's roots */
    mk_json *scenes = js_get(J, "scenes");
    mk_json *sc = js_at(scenes, js_int(js_get(J, "scene"), 0));
    u8 *inScene = mk_alloc((size_t)ngn + 1);
    if (sc) {
        for (int k = 0; k < js_len(js_get(sc, "nodes")); k++) {
            int r = js_int(js_at(js_get(sc, "nodes"), k), -1);
            /* mark the subtree */
            if (r >= 0 && r < ngn)
                inScene[r] = 1;
        }
        for (int pass = 0; pass < ngn; pass++)
            for (int i = 0; i < ngn; i++)
                if (!inScene[i] && gpar[i] >= 0 && inScene[gpar[i]])
                    inScene[i] = 1;
    } else
        memset(inScene, 1, (size_t)ngn);
    /* which glTF nodes become G3D nodes */
    im.glToNode = mk_alloc(sizeof(int) * (size_t)(ngn + 1));
    u8 *keep = mk_alloc((size_t)ngn + 1);
    for (int i = 0; i < ngn; i++) {
        mk_json *n = js_at(gn, i);
        keep[i] = inScene[i] && !(js_get(n, "mesh") && js_get(n, "skin")) &&
                  !js_get(js_get(n, "extras"), "nitro_billboard_helper") &&   /* the Blender add-on's */
                  !js_get(nitro(n), "carrier");   /* clip carriers, read by the clip writers */
        im.glToNode[i] = -1;
    }
    /* a model root that `export` added: dropped when it has one kept child
     * and nothing binds to it */
    for (int i = 0; i < ngn; i++) {
        mk_json *nx = nitro(js_at(gn, i));
        /* the model root modelkit adds, or a pure grouping node another tool
         * adds (Blender's armature object): no G3D node data, no mesh */
        if (!keep[i] || js_get(js_at(gn, i), "mesh") || (nx && !js_get(nx, "scalingRule")))
            continue;
        int kids = 0;
        for (int c = 0; c < ngn; c++)
            kids += keep[c] && gpar[c] == i;
        mat4 l;
        node_local(js_at(gn, i), &l);
        int ident = 1;
        mat4 I;
        m4_identity(&I);
        for (int k = 0; k < 16; k++)
            if (fabsf(l.m[k] - I.m[k]) > 1e-6f)
                ident = 0;
        /* bound by a skin? */
        int bound = 0;
        mk_json *skins = js_get(J, "skins");
        for (int s = 0; s < js_len(skins); s++) {
            mk_json *jn = js_get(js_at(skins, s), "joints");
            for (int k = 0; k < js_len(jn); k++)
                if (js_int(js_at(jn, k), -1) == i) {
                    /* bound only if some vertex weights it: check every
                     * primitive using this skin */
                    for (int m = 0; m < ngn && !bound; m++) {
                        mk_json *mn = js_at(gn, m);
                        if (js_int(js_get(mn, "skin"), -1) != s)
                            continue;
                        mk_json *prims = js_get(js_at(js_get(J, "meshes"), js_int(js_get(mn, "mesh"), -1)), "primitives");
                        for (int p = 0; p < js_len(prims) && !bound; p++) {
                            mk_json *at = js_get(js_at(prims, p), "attributes");
                            int nj, cj, nw, cw;
                            float *Jt = acc_read(&im.g, js_int(js_get(at, "JOINTS_0"), -1), &nj, &cj);
                            float *Wt = acc_read(&im.g, js_int(js_get(at, "WEIGHTS_0"), -1), &nw, &cw);
                            for (int v = 0; Jt && Wt && v < nj && v < nw && !bound; v++)
                                for (int q = 0; q < cj && q < cw; q++)
                                    if ((int)Jt[v * cj + q] == k && Wt[v * cw + q] > 1e-4f)
                                        bound = 1;
                            free(Jt);
                            free(Wt);
                        }
                    }
                }
        }
        if (kids <= 1 && ident && !bound)
            keep[i] = 0;
    }
    /* segment-scale compensation nodes from `modelkit export` (a joint's
     * T * S_parent^-1 above its R * S) fold back into their joint, which
     * then compensates the way Maya rigs do */
    int *compChild = mk_alloc(sizeof(int) * (size_t)(ngn + 1));
    for (int i = 0; i < ngn; i++) {
        compChild[i] = -1;
        mk_json *nd = js_at(gn, i);
        mk_json *ch = js_get(nd, "children");
        if (keep[i] && js_get(nitro(nd), "segmentScaleFor") && js_len(ch) == 1 &&
            keep[js_int(js_at(ch, 0), -1)]) {
            compChild[i] = js_int(js_at(ch, 0), -1);
            keep[i] = 0;
        }
    }
    /* inodes in glTF order */
    for (int i = 0; i < ngn; i++)
        if (keep[i]) {
            im.nodes = mk_grow(im.nodes, sizeof(inode) * (size_t)(im.nnode + 1));
            inode *n = &im.nodes[im.nnode];
            memset(n, 0, sizeof *n);
            char gen[32];
            snprintf(gen, sizeof gen, "node%d", i);
            cpyname(n->name, js_str(js_get(js_at(gn, i), "name"), gen));
            n->gl = i;
            n->visible = 1;
            mk_json *nx = nitro(js_at(gn, i));
            if (js_get(nx, "visible"))
                n->visible = js_int(js_get(nx, "visible"), 1);
            mk_json *vx = js_get(js_get(js_at(gn, i), "extensions"), "KHR_node_visibility");
            if (vx && js_get(vx, "visible") && js_get(vx, "visible")->type == JS_FALSE)
                n->visible = 0;
            node_local(js_at(gn, i), &n->local);
            n->billboard = js_int(js_get(nx, "billboard"), 0);
            n->inherit = js_int(js_get(nx, "inheritBillboard"), 0);
            im.glToNode[i] = im.nnode++;
        }
    /* parents: nearest kept ancestor; dropped ancestors fold into the local */
    for (int k = 0; k < im.nnode; k++) {
        inode *n = &im.nodes[k];
        int p = gpar[n->gl];
        while (p >= 0 && !keep[p]) {
            mat4 l;
            node_local(js_at(gn, p), &l);
            if (compChild[p] == n->gl) {
                /* only the translation: the scale is the parent's inverse,
                 * which the runtime supplies */
                mat4 t;
                m4_identity(&t);
                t.m[12] = l.m[12];
                t.m[13] = l.m[13];
                t.m[14] = l.m[14];
                l = t;
                n->ssc = 1;
            }
            m4_mul(&n->local, &l, &n->local);
            p = gpar[p];
        }
        n->parent = p >= 0 ? im.glToNode[p] : -1;
    }
    int roots = 0;
    for (int k = 0; k < im.nnode; k++)
        roots += im.nodes[k].parent < 0;
    if (roots != 1) {
        /* one identity root for the SBC walk */
        im.nodes = mk_grow(im.nodes, sizeof(inode) * (size_t)(im.nnode + 1));
        memmove(im.nodes + 1, im.nodes, sizeof(inode) * (size_t)im.nnode);
        memset(&im.nodes[0], 0, sizeof(inode));
        cpyname(im.nodes[0].name, o->modelName ? o->modelName : "root");
        im.nodes[0].gl = -1;
        im.nodes[0].parent = -1;
        im.nodes[0].visible = 1;
        m4_identity(&im.nodes[0].local);
        im.nnode++;
        for (int k = 1; k < im.nnode; k++)
            im.nodes[k].parent = im.nodes[k].parent < 0 ? 0 : im.nodes[k].parent + 1;
        for (int i = 0; i < ngn; i++)
            if (im.glToNode[i] >= 0)
                im.glToNode[i]++;
    }
    im.sscComp = mk_alloc(sizeof(int) * (size_t)(ngn + 1));
    for (int i = 0; i < ngn; i++)
        im.sscComp[i] = compChild[i] >= 0 ? im.glToNode[compChild[i]] : -1;
    free(compChild);
    if (im.nnode > 255)
        ERR("%d nodes; G3D holds 255", im.nnode);
    /* worlds */
    for (int pass = 0; pass < im.nnode; pass++)
        for (int k = 0; k < im.nnode; k++) {
            inode *n = &im.nodes[k];
            if (n->parent < 0)
                n->world = n->local;
            else
                m4_mul(&n->world, &im.nodes[n->parent].world, &n->local);
        }
    /* geometry */
    for (int i = 0; i < ngn; i++) {
        mk_json *n = js_at(gn, i);
        if (!inScene[i] || !js_get(n, "mesh"))
            continue;
        mk_json *mesh = js_at(js_get(J, "meshes"), js_int(js_get(n, "mesh"), -1));
        mk_json *skin = js_get(n, "skin") ? js_at(js_get(J, "skins"), js_int(js_get(n, "skin"), -1)) : NULL;
        int group = im.glToNode[i];
        mk_json *nx = nitro(n);
        group = group_from_extras(&im, nx, ngn, group);
        if (group < 0)
            group = 0;
        if (skin && js_get(js_get(n, "extensions"), "KHR_node_visibility")) {
            mk_json *v = js_get(js_get(js_get(n, "extensions"), "KHR_node_visibility"), "visible");
            if (v && v->type == JS_FALSE && !js_get(nx, "node"))
                im.nodes[group].visible = 0;
        }
        mk_json *prims = js_get(mesh, "primitives");
        for (int p = 0; p < js_len(prims); p++)
            if (add_primitive(&im, i, js_at(prims, p), skin, group, err, ec))
                goto fail;
    }
    if (im.nmat > 255)
        ERR("%d materials; G3D holds 255", im.nmat);
    mk_json *anims = js_get(J, "animations");
    /* every texture in the file, not only those a material draws: pattern
     * clips swap in others, by name */
    for (int q = 0; q < js_len(js_get(J, "textures")); q++)
        if (tex_for(&im, q, err, ec) == -2)
            goto fail;
    /* palette names for materials made without Nitro extras */
    for (int i = 0; i < im.nmat; i++) {
        imat *M = &im.mats[i];
        if (M->tex >= 0 && !M->palName[0]) {
            itex *x = &im.texs[M->tex];
            itex *b = x->base >= 0 ? &im.texs[x->base] : x;
            int fmt = o->texFormat ? o->texFormat : b->fmt ? b->fmt : mk_tex_choose(b->px, b->w, b->h);
            if (fmt != MK_TEXFMT_DIRECT)
                cpyname(M->palName, x->pal);
        }
    }

    mk_buf mdl = {0};
    {
        mk_buf m = {0};
        if (write_model(&im, o->modelName, &m, err, ec)) {
            buf_free(&m);
            goto fail;
        }
        /* MDL0 block */
        buf_put(&mdl, "MDL0", 4);
        buf_u32(&mdl, 0);
        const char *mn = o->modelName;
        char base[MK_NAME + 1];
        for (int i = 0; i < ngn && !mn; i++)
            if (js_get(nitro(js_at(gn, i)), "scalingRule"))
                mn = js_str(js_get(nitro(js_at(gn, i)), "model"), js_str(js_get(js_at(gn, i), "name"), NULL));
        if (!mn) {
            const char *s = strrchr(o->outModel, '/');
            s = s ? s + 1 : o->outModel;
            snprintf(base, sizeof base, "%s", s);
            char *dot = strrchr(base, '.');
            if (dot)
                *dot = 0;
            mn = base;
        }
        u8 slot[4] = {0};
        size_t dictAt = mdl.n;
        const char *names[1] = {mn};
        mk_dict_write(&mdl, 1, names, 4, slot);
        buf_align(&mdl, 4);
        u16 ofsEntry = rd16(mdl.p + dictAt + 6);
        wr32(mdl.p + dictAt + ofsEntry + 4, (u32)mdl.n);
        buf_put(&mdl, m.p, m.n);
        buf_align(&mdl, 4);
        wr32(mdl.p + 4, (u32)mdl.n);
        buf_free(&m);
    }
    mk_buf tex = {0};
    if (im.ntex)
        write_tex0(&im, &tex, o->texFormat);
    {
        mk_buf out = {0};
        mk_buf *blocks[2] = {&mdl, &tex};
        wrap_file(&out, "BMD0", 2, blocks, im.ntex && !o->outTex ? 2 : 1);
        mk_write_file(o->outModel, out.p, out.n);
        buf_free(&out);
        if (im.ntex && o->outTex) {
            mk_buf t = {0};
            mk_buf *b1[1] = {&tex};
            wrap_file(&t, "BTX0", 1, b1, 1);
            mk_write_file(o->outTex, t.p, t.n);
            buf_free(&t);
        }
    }
    if (!o->quiet)
        printf("%s: %d nodes, %d materials, %d textures, posScale %g -> %s\n", o->gltfPath, im.nnode,
               im.nmat, im.ntex, im.posScale, o->outModel);
    /* animations */
    int nwritten = 0;
    mk_json *clipTable = NULL;
    for (int i = 0; i < ngn && !clipTable; i++)
        if (js_get(nitro(js_at(gn, i)), "scalingRule"))
            clipTable = js_get(nitro(js_at(gn, i)), "clips");
    for (int a = 0; a < js_len(anims) && o->outAnimDir; a++) {
        mk_json *an = js_at(anims, a);
        mk_json *nx = nitro(an);
        char gen[32];
        snprintf(gen, sizeof gen, "anim%d", a);
        const char *name = js_str(js_get(an, "name"), gen);
        char nm[MK_NAME + 1];
        cpyname(nm, name);
        /* which kinds this clip holds, with their frame counts and flags:
         * from the animation's extras, else from the model root's clip table
         * (what survives tools that drop animation extras), else any kind
         * the channels and carriers show */
        mk_json *kinds = js_get(nx, "kinds"), *table = NULL;
        if (!kinds && clipTable) {
            for (int q = 0; q < clipTable->n; q++) {
                char cn[MK_NAME + 1];
                cpyname(cn, clipTable->keys[q]);
                if (!strcmp(cn, nm))
                    table = clipTable->kids[q];
            }
        }
        const char *legacy = js_str(js_get(nx, "kind"), NULL);
        float fps0 = (float)js_num(js_get(nx, "fps"), o->fps);
        char path[1100];
        int done = 0, nfShown = 0;
        static const char *const kn[5] = {"joint", "texsrt", "matcolor", "visibility", "texpat"};
        static const char *const ext[5] = {"nsbca", "nsbta", "nsbma", "nsbva", "nsbtp"};
        for (int k = 0; k < 5; k++) {
            int nf = 0;
            u32 flag = 0;
            float fps = fps0;
            if (kinds) {
                mk_json *kk = js_get(kinds, kn[k]);
                if (!kk)
                    continue;
                nf = js_int(js_get(kk, "frames"), 0);
                flag = (u32)js_num(js_get(kk, "flag"), 0);
                fps = (float)js_num(js_get(kk, "fps"), fps0);
            } else if (table) {
                mk_json *kk = js_get(table, kn[k]);
                if (!kk)
                    continue;
                nf = js_int(js_at(kk, 0), 0);
                flag = (u32)js_num(js_at(kk, 1), 0);
            } else if (legacy) {
                if (strcmp(legacy, kn[k]))
                    continue;
                nf = js_int(js_get(nx, "frames"), 0);
                flag = (u32)js_num(js_get(nx, "flag"), 0);
            }
            if (nf <= 0)
                nf = (int)lroundf(anim_duration(&im.g, an) * fps) + 1;
            if (nf > 65535)
                nf = 65535;
            anim_path(o->outAnimDir, name, ext[k], path, sizeof path);
            int w = 0;
            switch (k) {
            case 0: w = write_jnt(&im, an, nm, nf, fps, flag, path); break;
            case 1: w = write_srt(&im, an, nm, nf, fps, flag, path); break;
            case 2: w = write_matc(&im, an, nm, nf, fps, flag, path); break;
            case 3: w = write_vis(&im, an, nm, nf, fps, path); break;
            case 4: w = write_pat(&im, an, nm, nf, fps, path); break;
            }
            if (w && nf > nfShown)
                nfShown = nf;
            done += w;
        }
        int nf = nfShown;
        if (done)
            if (!o->quiet)
                printf("  animation '%s': %d frames, %d file(s)\n", name, nf, done);
        nwritten += done;
    }
    buf_free(&mdl);
    buf_free(&tex);
    for (int i = 0; i < im.ntex; i++) {
        free(im.texs[i].px);
        if (im.texs[i].encoded)
            mk_texout_free(&im.texs[i].enc);
    }
    for (int t = 0; t < im.ntris; t++)
        free(im.tris[t].v);
    free(im.tris);
    free(im.texs);
    free(im.mats);
    free(im.binds);
    free(im.nodes);
    free(im.glToNode);
    free(im.sscComp);
    free(keep);
    free(inScene);
    free(gpar);
    gltf_close(&im.g);
    return 0;
fail:
    gltf_close(&im.g);
    return -1;
}
