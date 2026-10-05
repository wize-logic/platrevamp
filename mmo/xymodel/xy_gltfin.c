/*
 * xy_gltfin.c -- an xy_scene from pkmodel's own glTF export.
 *
 * The developer's other way in: `pkmodel.py export N -o N.glb`, then this,
 * then xy_convert_battle -- the C converter on exactly the input the Python
 * one reads, which is how the two are held to each other, and how the C
 * reader (xy_scene_load) is held to the export it reproduces.
 */

#include "xy.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../modelkit/mk.h"

#define ERR(...) do { snprintf(err, ec, __VA_ARGS__); goto fail; } while (0)

typedef struct {
    mk_json *j;
    const uint8_t *bin;
    size_t binLen;
} glbin;

static const uint8_t *view_of(const glbin *g, int vi, size_t *len, int *stride)
{
    mk_json *v = js_at(js_get(g->j, "bufferViews"), vi);
    size_t o = (size_t)js_num(js_get(v, "byteOffset"), 0), l = (size_t)js_num(js_get(v, "byteLength"), 0);
    if (!v || o + l > g->binLen)
        return NULL;
    if (len) *len = l;
    if (stride) *stride = js_int(js_get(v, "byteStride"), 0);
    return g->bin + o;
}

/* An accessor as floats (normalized integers scaled), count*comps. */
static float *acc_f(const glbin *g, int ai, int *count, int *comps)
{
    mk_json *a = js_at(js_get(g->j, "accessors"), ai);
    static const char *const types[] = {"SCALAR", "VEC2", "VEC3", "VEC4", "MAT4"};
    static const int nc[] = {1, 2, 3, 4, 16};
    if (!a)
        return NULL;
    int ct = js_int(js_get(a, "componentType"), 5126), n = js_int(js_get(a, "count"), 0), c = 1, stride;
    for (int i = 0; i < 5; i++)
        if (!strcmp(js_str(js_get(a, "type"), ""), types[i]))
            c = nc[i];
    size_t len;
    const uint8_t *p = view_of(g, js_int(js_get(a, "bufferView"), -1), &len, &stride);
    if (!p)
        return NULL;
    p += (size_t)js_num(js_get(a, "byteOffset"), 0);
    int es = ct == 5126 || ct == 5125 ? 4 : ct == 5123 || ct == 5122 ? 2 : 1;
    if (!stride)
        stride = es * c;
    int norm = js_get(a, "normalized") && js_get(a, "normalized")->type == JS_TRUE;
    float *o = malloc(sizeof(float) * (size_t)n * (size_t)c + 1);
    for (int i = 0; i < n; i++)
        for (int k = 0; k < c; k++) {
            const uint8_t *q = p + (size_t)i * stride + (size_t)k * es;
            double v;
            switch (ct) {
            case 5126: { float f; memcpy(&f, q, 4); v = f; break; }
            case 5125: { uint32_t u; memcpy(&u, q, 4); v = u; break; }
            case 5123: { uint16_t u; memcpy(&u, q, 2); v = norm ? u / 65535.0 : u; break; }
            case 5122: { int16_t u; memcpy(&u, q, 2); v = norm ? u / 32767.0 : u; break; }
            case 5121: v = norm ? *q / 255.0 : *q; break;
            default: { int8_t u = (int8_t)*q; v = norm ? u / 127.0 : u; break; }
            }
            o[(size_t)i * c + k] = (float)v;
        }
    if (count) *count = n;
    if (comps) *comps = c;
    return o;
}

static void cpy(char *d, const char *s)
{
    snprintf(d, XY_NAME, "%s", s ? s : "");
}

xy_scene *xy_scene_from_glb(const char *path, char *err, size_t ec)
{
    FILE *f = fopen(path, "rb");
    uint8_t *file = NULL;
    glbin g = {0};
    xy_scene *s = NULL;
    int *boneOf = NULL;
    long n;
    if (!f)
        ERR("cannot open %s", path);
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    file = malloc((size_t)n + 1);
    if (fread(file, 1, (size_t)n, f) != (size_t)n)
        ERR("cannot read %s", path);
    fclose(f);
    f = NULL;
    if (n < 28 || memcmp(file, "glTF", 4))
        ERR("%s: not a .glb", path);
    uint32_t jl;
    memcpy(&jl, file + 12, 4);
    g.j = mk_json_parse((const char *)file + 20, jl, err, ec);
    if (!g.j)
        goto fail;
    size_t bo = 20 + jl;
    bo += (4 - bo % 4) % 4;
    uint32_t bl;
    memcpy(&bl, file + bo, 4);
    g.bin = file + bo + 8;
    g.binLen = bl;

    s = calloc(1, sizeof *s);
    mk_json *nodes = js_get(g.j, "nodes"), *root = js_at(nodes, 0), *rx = js_get(js_get(root, "extras"), "pokex");
    cpy(s->name, js_str(js_get(root, "name"), ""));
    s->dex = js_int(js_get(rx, "dex"), 0);
    s->form = js_int(js_get(rx, "form"), 0);
    /* bones: the skin's joints */
    mk_json *joints = js_get(js_at(js_get(g.j, "skins"), 0), "joints");
    s->nbones = js_len(joints);
    s->bones = calloc((size_t)s->nbones + 1, sizeof(xy_bone));
    boneOf = malloc(sizeof(int) * (size_t)(js_len(nodes) + 1));
    for (int i = 0; i < js_len(nodes); i++)
        boneOf[i] = -1;
    for (int b = 0; b < s->nbones; b++)
        boneOf[js_int(js_at(joints, b), -1)] = b;
    for (int b = 0; b < s->nbones; b++) {
        mk_json *nd = js_at(nodes, js_int(js_at(joints, b), -1)), *ex = js_get(nd, "extras");
        xy_bone *B = &s->bones[b];
        cpy(B->name, js_str(js_get(nd, "name"), ""));
        B->parent = -1;
        for (int c = 0; c < 3; c++) {
            B->t[c] = (float)js_num(js_at(js_get(nd, "translation"), c), 0);
            B->r[c] = (float)js_num(js_at(js_get(ex, "euler"), c), 0);
            B->s[c] = (float)js_num(js_at(js_get(nd, "scale"), c), 1);
        }
        B->flags = (uint32_t)js_num(js_get(ex, "flags"), 0);
    }
    for (int i = 0; i < js_len(nodes); i++) {
        mk_json *ch = js_get(js_at(nodes, i), "children");
        for (int c = 0; c < js_len(ch); c++) {
            int k = js_int(js_at(ch, c), -1);
            if (k >= 0 && boneOf[k] >= 0 && boneOf[i] >= 0)
                s->bones[boneOf[k]].parent = boneOf[i];
        }
    }
    /* mesh nodes */
    mk_json *mn = js_get(js_get(root, "extras"), "meshNodes"), *mv = js_get(js_get(root, "extras"), "meshNodesVisible");
    s->nnodes = js_len(mn);
    s->nodes = calloc((size_t)s->nnodes + 1, XY_NAME);
    s->nodeVisible = calloc((size_t)s->nnodes + 1, 1);
    for (int i = 0; i < s->nnodes; i++) {
        cpy(s->nodes[i], js_str(js_at(mn, i), ""));
        s->nodeVisible[i] = !js_at(mv, i) || js_at(mv, i)->type != JS_FALSE;
    }
    /* textures (by image) */
    mk_json *imgs = js_get(g.j, "images");
    s->ntexs = js_len(imgs);
    s->texs = calloc((size_t)s->ntexs + 1, sizeof(xy_texture));
    for (int i = 0; i < s->ntexs; i++) {
        size_t len;
        const uint8_t *p = view_of(&g, js_int(js_get(js_at(imgs, i), "bufferView"), -1), &len, NULL);
        mk_image im;
        cpy(s->texs[i].name, js_str(js_get(js_at(imgs, i), "name"), ""));
        if (!p || mk_png_decode(p, len, &im))
            ERR("%s: image %d is not a PNG", path, i);
        s->texs[i].w = im.w;
        s->texs[i].h = im.h;
        s->texs[i].rgba = im.px;
    }
    /* materials */
    mk_json *mats = js_get(g.j, "materials"), *texs = js_get(g.j, "textures"), *samps = js_get(g.j, "samplers");
    s->nmats = js_len(mats);
    s->mats = calloc((size_t)s->nmats + 1, sizeof(xy_material));
    for (int i = 0; i < s->nmats; i++) {
        mk_json *m = js_at(mats, i), *ex = js_get(m, "extras"), *bct = js_get(js_get(m, "pbrMetallicRoughness"), "baseColorTexture");
        xy_material *M = &s->mats[i];
        cpy(M->name, js_str(js_get(m, "name"), ""));
        for (int u = 0; u < 3; u++) {
            mk_json *c = js_at(js_get(ex, "coords"), u);
            cpy(M->tex[u], js_str(js_at(js_get(ex, "textures"), u), ""));
            M->coord[u].scale[0] = (float)js_num(js_at(js_get(c, "scale"), 0), 1);
            M->coord[u].scale[1] = (float)js_num(js_at(js_get(c, "scale"), 1), 1);
            M->coord[u].rotation = (float)js_num(js_get(c, "rotation"), 0);
            M->coord[u].translation[0] = (float)js_num(js_at(js_get(c, "translation"), 0), 0);
            M->coord[u].translation[1] = (float)js_num(js_at(js_get(c, "translation"), 1), 0);
            M->wrap[u][0] = M->wrap[u][1] = 10497;
        }
        if (bct) {
            mk_json *t = js_at(texs, js_int(js_get(bct, "index"), -1)), *sm = js_at(samps, js_int(js_get(t, "sampler"), -1));
            M->wrap[0][0] = js_int(js_get(sm, "wrapS"), 10497);
            M->wrap[0][1] = js_int(js_get(sm, "wrapT"), 10497);
            cpy(M->tex[0], js_str(js_get(js_at(imgs, js_int(js_get(t, "source"), -1)), "name"), M->tex[0]));
        } else {
            M->tex[0][0] = 0;
        }
        const char *am = js_str(js_get(m, "alphaMode"), "OPAQUE");
        M->alphaMode = !strcmp(am, "BLEND") ? 2 : !strcmp(am, "MASK") ? 1 : 0;
        M->alphaCutoff = (float)js_num(js_get(m, "alphaCutoff"), 0.5);
        M->doubleSided = js_get(m, "doubleSided") && js_get(m, "doubleSided")->type == JS_TRUE;
    }
    /* parts: one per mesh node primitive */
    for (int i = 0; i < js_len(nodes); i++) {
        mk_json *nd = js_at(nodes, i);
        if (!js_get(nd, "mesh"))
            continue;
        mk_json *mesh = js_at(js_get(g.j, "meshes"), js_int(js_get(nd, "mesh"), -1)), *prims = js_get(mesh, "primitives");
        for (int pi = 0; pi < js_len(prims); pi++) {
            mk_json *pr = js_at(prims, pi), *at = js_get(pr, "attributes");
            s->parts = realloc(s->parts, sizeof(xy_part) * (size_t)(s->nparts + 1));
            xy_part *P = &s->parts[s->nparts++];
            memset(P, 0, sizeof *P);
            cpy(P->name, js_str(js_get(mesh, "name"), ""));
            cpy(P->node, js_str(js_get(js_get(nd, "extras"), "meshNode"), ""));
            P->material = js_int(js_get(pr, "material"), 0);
            int c, k;
            P->pos = acc_f(&g, js_int(js_get(at, "POSITION"), -1), &P->nv, &c);
            if (js_get(at, "NORMAL")) P->nrm = acc_f(&g, js_int(js_get(at, "NORMAL"), -1), NULL, NULL);
            if (js_get(at, "TEXCOORD_0")) P->uv0 = acc_f(&g, js_int(js_get(at, "TEXCOORD_0"), -1), NULL, NULL);
            if (js_get(at, "COLOR_0")) P->col = acc_f(&g, js_int(js_get(at, "COLOR_0"), -1), NULL, NULL);
            float *jf = acc_f(&g, js_int(js_get(at, "JOINTS_0"), -1), NULL, NULL);
            P->weights = acc_f(&g, js_int(js_get(at, "WEIGHTS_0"), -1), NULL, NULL);
            if (!P->pos || !jf || !P->weights)
                ERR("%s: mesh %s is not skinned", path, P->name);
            P->joints = malloc(sizeof(uint16_t) * (size_t)P->nv * 4);
            for (int v = 0; v < P->nv * 4; v++)
                P->joints[v] = (uint16_t)jf[v];
            free(jf);
            float *ix = acc_f(&g, js_int(js_get(pr, "indices"), -1), &P->ni, &k);
            P->idx = malloc(sizeof(uint32_t) * (size_t)P->ni + 1);
            for (int v = 0; v < P->ni; v++)
                P->idx[v] = (uint32_t)ix[v];
            free(ix);
        }
    }
    /* animations */
    mk_json *anims = js_get(g.j, "animations");
    s->anims = calloc((size_t)js_len(anims) + 1, sizeof(xy_anim));
    for (int a = 0; a < js_len(anims); a++) {
        mk_json *an = js_at(anims, a), *ex = js_get(an, "extras");
        xy_anim *A = &s->anims[s->nanims++];
        cpy(A->name, js_str(js_get(an, "name"), ""));
        snprintf(A->kind, sizeof A->kind, "%s", js_str(js_get(ex, "kind"), "battle"));
        A->slot = js_int(js_get(ex, "slot"), 0);
        A->frames = js_int(js_get(ex, "frames"), 0);
        int F = A->frames + 1;
        A->bones = calloc((size_t)s->nbones + 1, sizeof(xy_track));
        mk_json *chs = js_get(an, "channels"), *sms = js_get(an, "samplers");
        if (strcmp(A->kind, "face"))
            for (int c = 0; c < js_len(chs); c++) {
                mk_json *t = js_get(js_at(chs, c), "target");
                int b = js_get(t, "node") ? boneOf[js_int(js_get(t, "node"), 0)] : -1;
                const char *pth = js_str(js_get(t, "path"), "");
                if (b < 0)
                    continue;
                xy_track *T = &A->bones[b];
                if (!T->present) {
                    const xy_bone *B = &s->bones[b];
                    float q[4];
                    xy_euler_to_quat(B->r, q);
                    T->present = 1;
                    T->t = malloc(sizeof(float) * (size_t)F * 3);
                    T->r = malloc(sizeof(float) * (size_t)F * 4);
                    T->s = malloc(sizeof(float) * (size_t)F * 3);
                    for (int f = 0; f < F; f++) {
                        memcpy(T->t + f * 3, B->t, sizeof(float) * 3);
                        memcpy(T->r + f * 4, q, sizeof(float) * 4);
                        memcpy(T->s + f * 3, B->s, sizeof(float) * 3);
                    }
                }
                int cnt, cc;
                float *o = acc_f(&g, js_int(js_get(js_at(sms, js_int(js_get(js_at(chs, c), "sampler"), 0)), "output"), -1), &cnt, &cc);
                float *dst = !strcmp(pth, "translation") ? T->t : !strcmp(pth, "rotation") ? T->r : T->s;
                for (int f = 0; f < F && f < cnt; f++)
                    memcpy(dst + f * cc, o + f * cc, sizeof(float) * (size_t)cc);
                free(o);
            }
        mk_json *vis = js_get(ex, "visibility");
        if (vis) {
            A->visible = calloc((size_t)s->nnodes + 1, sizeof(uint8_t *));
            for (int q = 0; q < vis->n; q++)
                for (int nd = 0; nd < s->nnodes; nd++)
                    if (!strcmp(vis->keys[q], s->nodes[nd])) {
                        A->visible[nd] = malloc((size_t)F);
                        for (int f = 0; f < F; f++)
                            A->visible[nd][f] = (uint8_t)js_int(js_at(vis->kids[q], f < js_len(vis->kids[q]) ? f : js_len(vis->kids[q]) - 1), 1);
                    }
        }
        mk_json *uv = js_get(ex, "uv");
        if (uv) {
            A->uv0 = calloc((size_t)s->nmats + 1, sizeof(float *));
            for (int q = 0; q < uv->n; q++) {
                mk_json *u0 = js_get(uv->kids[q], "0");
                if (!u0)
                    continue;
                for (int m = 0; m < s->nmats; m++)
                    if (!strcmp(uv->keys[q], s->mats[m].name)) {
                        A->uv0[m] = malloc(sizeof(float) * (size_t)F * 2);
                        for (int f = 0; f < F; f++)
                            for (int c = 0; c < 2; c++)
                                A->uv0[m][f * 2 + c] = (float)js_num(js_at(js_at(u0, f < js_len(u0) ? f : js_len(u0) - 1), c), 0);
                    }
            }
        }
    }
    free(boneOf);
    mk_json_free(g.j);
    free(file);
    return s;
fail:
    if (f)
        fclose(f);
    free(boneOf);
    if (g.j)
        mk_json_free(g.j);
    free(file);
    if (s)
        xy_scene_free(s);
    return NULL;
}

#ifdef XY_GLTFIN_STANDALONE
/* Stand-ins for xy_scene.c's, for building the converter alone. */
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
    double cx = cos(b->r[0]), sx = sin(b->r[0]), cy = cos(b->r[1]), sy = sin(b->r[1]), cz = cos(b->r[2]), sz = sin(b->r[2]);
    /* R = Rz * Ry * Rx, row-major r[row][col] */
    double r[3][3] = {{cz * cy, cz * sy * sx - sz * cx, cz * sy * cx + sz * sx},
                      {sz * cy, sz * sy * sx + cz * cx, sz * sy * cx - cz * sx},
                      {-sy, cy * sx, cy * cx}};
    memset(m, 0, sizeof(float) * 16);
    for (int c = 0; c < 3; c++)
        for (int rr = 0; rr < 3; rr++)
            m[c * 4 + rr] = (float)(r[rr][c] * b->s[c]);
    m[12] = b->t[0];
    m[13] = b->t[1];
    m[14] = b->t[2];
    m[15] = 1;
}

void xy_scene_world(const xy_scene *s, float *world)
{
    for (int i = 0; i < s->nbones; i++) {
        float L[16];
        xy_bone_local(&s->bones[i], L);
        if (s->bones[i].parent < 0) {
            memcpy(world + i * 16, L, sizeof L);
            continue;
        }
        const float *P = world + s->bones[i].parent * 16;
        for (int c = 0; c < 4; c++)
            for (int r = 0; r < 4; r++) {
                double v = 0;
                for (int k = 0; k < 4; k++)
                    v += P[k * 4 + r] * L[c * 4 + k];
                world[i * 16 + c * 4 + r] = (float)v;
            }
    }
}

void xy_scene_free(xy_scene *s)
{
    if (!s)
        return;
    for (int i = 0; i < s->nparts; i++) {
        free(s->parts[i].pos);
        free(s->parts[i].nrm);
        free(s->parts[i].uv0);
        free(s->parts[i].col);
        free(s->parts[i].joints);
        free(s->parts[i].weights);
        free(s->parts[i].idx);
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
#endif
