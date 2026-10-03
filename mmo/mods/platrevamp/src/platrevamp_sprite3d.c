/*
 * platrevamp_sprite3d.c: an overworld body drawn as a shell rather than a card.
 *
 * WHAT IT DRAWS. tools/sprite3d.py carves each walk sheet into a stack of
 * convex rings per step (the .s3d format is in its header) and the package
 * `sprite3d` carries them, keyed by the sheet's own pixels. Where a
 * billboard's sheet has a shell, the billboard list draws the shell in the
 * card's place: the same frame, the same material, the same position, only
 * a volume instead of a quad.
 *
 * WHY IT LOOKS THE SAME. The frame being drawn is projected onto the shell
 * from the camera the frame was drawn for, and the shell is turned so that
 * camera IS the field camera (R below takes the art camera's right, up and
 * back onto the field camera's). Every visible point is then painted with
 * the very texel the card would have shown there, and a clear texel is
 * discarded as the card's was, so the picture is the card's; the tool proves
 * it pixel for pixel over every sheet in the cartridge. What changes is what
 * a card cannot have: depth against the world, a shadow with a volume, and
 * the producer's daylight across real normals.
 *
 * A camera of another pitch (the room camera's 50 degrees) gets the same
 * picture, because R maps the art camera's up onto that camera's up, which
 * leans the body toward it by the difference.
 *
 * WHICH SHEET. ov5_021EE0E8 hands each texture set to platrevamp_sprite3d_note
 * as it is added, while the whole file is still in memory: the key is
 * FNV-1a over the TEX0's texture data then its palette data (sheet_key in
 * the tool), so a shell is never drawn over a sheet it was not carved from,
 * whichever member number a package gave it. The note keeps the resource
 * pointer the billboard will hold and a fingerprint of its dictionary's
 * names, checked at every draw, so a texture set freed and replaced at the
 * same address is never taken for the old one.
 *
 * EXPERIMENTAL, AND OFF BY DEFAULT (owner, 2026-10-03). Cards are drawn
 * unless PLATREVAMP_SPRITE3D=1, and that is a development build's door
 * (platrevamp_dev_env): a release draws cards whatever the environment says.
 * Off, nothing is loaded and the two hooks return at once.
 * PLATREVAMP_SPRITE3D_TRACE=1 prints, every 600 bodies, how many were shells
 * and how many cards (a card here is a sheet no package carved, or a body a
 * rotator turns).
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <nnsys.h>

#include "billboard.h"
#include "billboard_gfx_sequence.h"
#include "pc_gpu3d.h"

#include "../../../include/endpoint.h"

/* pc_gpu3d.h's lamp kind for a shell: the GPU producer keeps its texels
 * nearest, as it does a card's (its own test for a card is a flat quad). */
#define S3D_LAMP_KIND 7

#define S3D_MAX_SHELLS 512
#define S3D_MAX_NOTES 128
#define S3D_K_MAX 16
#define S3D_RINGS_MAX 32
#define S3D_STEPS 8
#define S3D_FRAMES 32

/* Frame base index / 4 -> the art camera's yaw (tools/sprite3d.py VIEWS):
 * back, front, west (camera on the body's left), east. */
static const float kViewYaw[4] = { 180.0f, 0.0f, 90.0f, 270.0f };

typedef struct {
    float x, y, z;
} V3;

typedef struct {
    int rings;
    V3 pt[S3D_RINGS_MAX][S3D_K_MAX];
    V3 nrm[S3D_RINGS_MAX][S3D_K_MAX];
    V3 ctop, cbot;
    int flip[S3D_RINGS_MAX]; /* band b strips b's ring first, or b+1's */
    int flip_top, flip_bot;
} S3dStep;

typedef struct {
    u32 key;
    int k, steps, frame;
    float pitch, r0;
    S3dStep step[S3D_STEPS];
} S3dShell;

typedef struct {
    const NNSG3dResTex *tex;
    u32 names;
    const S3dShell *shell;
} S3dNote;

static S3dShell *sShells;
static int sShellN;
static int sLoaded;
static int sOff;
static S3dNote sNotes[S3D_MAX_NOTES];
static int sTrace;
static unsigned sDrawn, sCards;

static void trace(int shell)
{
    if (!sTrace) {
        return;
    }
    if (shell) {
        sDrawn++;
    } else {
        sCards++;
    }
    if (sDrawn + sCards >= 600) {
        printf("platrevamp: sprite3d: %u of the last %u bodies drawn as shells\n",
               sDrawn, sDrawn + sCards);
        sDrawn = sCards = 0;
    }
}

static u32 fnv32(const u8 *p, u32 n, u32 h)
{
    while (n--) {
        h = (h ^ *p++) * 0x01000193u;
    }
    return h;
}

static V3 v3(float x, float y, float z)
{
    V3 r = { x, y, z };
    return r;
}

static V3 sub(V3 a, V3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static V3 add(V3 a, V3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

static V3 cross(V3 a, V3 b)
{
    return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}

static V3 unit(V3 a)
{
    float l = sqrtf(dot(a, a));

    return l > 1e-9f ? v3(a.x / l, a.y / l, a.z / l) : v3(0, 1, 0);
}

/* ---------------------------------------------------------------- shells */

/* The tool's convex(): lower each support until its line touches the
 * polygon, so consecutive lines make a convex K-gon holding the same set. */
static void convex(float *h, int k)
{
    float c = 2.0f * cosf(2.0f * (float)M_PI / k);
    int pass, i;

    for (pass = 0; pass < k * 2; pass++) {
        float nb[S3D_K_MAX];
        int moved = 0;

        for (i = 0; i < k; i++) {
            nb[i] = (h[(i + k - 1) % k] + h[(i + 1) % k]) / c;
        }
        for (i = 0; i < k; i++) {
            if (h[i] > nb[i] + 1e-6f) {
                h[i] = nb[i];
                moved = 1;
            }
        }
        if (!moved) {
            break;
        }
    }
}

/* The tool's ring_points(): line i and line i+1 meet at corner i. */
static void ring_points(const float *h, int k, float y, V3 *out)
{
    int i;

    for (i = 0; i < k; i++) {
        float a0 = 2.0f * (float)M_PI * i / k, a1 = 2.0f * (float)M_PI * (i + 1) / k;
        float ax = cosf(a0), az = sinf(a0), bx = cosf(a1), bz = sinf(a1);
        float det = ax * bz - az * bx;
        float h0 = h[i], h1 = h[(i + 1) % k];

        out[i] = v3((h0 * bz - az * h1) / det, y, (ax * h1 - h0 * bx) / det);
    }
}

static V3 ring_mid(const V3 *p, int k)
{
    V3 m = v3(0, 0, 0);
    int i;

    for (i = 0; i < k; i++) {
        m = add(m, p[i]);
    }
    return v3(m.x / k, m.y / k, m.z / k);
}

/* Which way round a quad (a, b, c, d) faces, against a point inside it. */
static int faces_in(V3 a, V3 b, V3 c, V3 inside)
{
    V3 n = cross(sub(b, a), sub(c, a));

    return dot(n, sub(add(a, c), add(inside, inside))) < 0.0f;
}

static int build_step(S3dShell *sh, S3dStep *st, const u8 *p, const u8 *end)
{
    int k = sh->k, r, i;

    if (p >= end) {
        return -1;
    }
    st->rings = *p++;
    if (st->rings < 2 || st->rings > S3D_RINGS_MAX || p + st->rings * (1 + k) > end) {
        return -1;
    }
    for (r = 0; r < st->rings; r++) {
        float h[S3D_K_MAX];
        int y = *p++;

        for (i = 0; i < k; i++) {
            h[i] = p[i] / 4.0f;
        }
        p += k;
        convex(h, k);
        ring_points(h, k, (float)y, st->pt[r]);
    }
    st->ctop = ring_mid(st->pt[st->rings - 1], k);
    st->cbot = ring_mid(st->pt[0], k);

    /* Wind each band and cap outward, judged against the middle of the
     * frustum it bounds (convex, so that point is inside it). */
    for (r = 0; r + 1 < st->rings; r++) {
        V3 mid = ring_mid(st->pt[r], k);

        mid = v3((mid.x + ring_mid(st->pt[r + 1], k).x) / 2,
                 (mid.y + ring_mid(st->pt[r + 1], k).y) / 2,
                 (mid.z + ring_mid(st->pt[r + 1], k).z) / 2);
        st->flip[r] = faces_in(st->pt[r][0], st->pt[r + 1][0], st->pt[r + 1][1], mid);
    }
    {
        int t = st->rings - 1;

        st->flip_top = faces_in(st->ctop, st->pt[t][1], st->pt[t][0],
                                ring_mid(st->pt[t - 1], k));
        st->flip_bot = faces_in(st->cbot, st->pt[0][0], st->pt[0][1],
                                ring_mid(st->pt[1], k));
    }

    /* A corner's normal: outward from the body's axis at its height, tipped
     * by the slope to the rings above and below. The producer's daylight
     * reads it; the DS's own light does not (the card's diffuse is zero). */
    for (r = 0; r < st->rings; r++) {
        V3 mid = ring_mid(st->pt[r], k);

        for (i = 0; i < k; i++) {
            V3 out = unit(v3(st->pt[r][i].x - mid.x, 0.0f, st->pt[r][i].z - mid.z));
            float rise = r == 0 ? -1.0f : 1.0f;

            if (r > 0 && r + 1 < st->rings) {
                V3 lo = sub(st->pt[r - 1][i], ring_mid(st->pt[r - 1], k));
                V3 hi = sub(st->pt[r + 1][i], ring_mid(st->pt[r + 1], k));
                float dy = st->pt[r + 1][i].y - st->pt[r - 1][i].y;

                lo.y = hi.y = 0.0f;
                rise = dy > 0.0f ? (sqrtf(dot(lo, lo)) - sqrtf(dot(hi, hi))) / dy : 0.0f;
            }
            st->nrm[r][i] = unit(v3(out.x, rise, out.z));
        }
    }
    return 0;
}

static const u8 *step_end(const u8 *p, int k)
{
    return p + 1 + p[0] * (1 + k);
}

static int build_shell(S3dShell *sh, u32 key, const u8 *p, u32 n)
{
    const u8 *end = p + n;
    int s;

    if (n < 12 || memcmp(p, "S3D1", 4) != 0) {
        return -1;
    }
    sh->key = key;
    sh->k = p[4];
    sh->steps = p[5];
    sh->frame = p[6];
    sh->pitch = (s16)(p[8] | p[9] << 8) / 256.0f;
    sh->r0 = (s16)(p[10] | p[11] << 8) / 256.0f;
    if (sh->k < 3 || sh->k > S3D_K_MAX || sh->steps < 1 || sh->steps > S3D_STEPS
        || sh->frame != 32) {
        return -1;
    }
    p += 12;
    for (s = 0; s < sh->steps; s++) {
        if (build_step(sh, &sh->step[s], p, end) != 0) {
            return -1;
        }
        p = step_end(p, sh->k);
    }
    return 0;
}

/* Every package the run was handed, in PC_MODS order; the first shell for a
 * key wins. */
static void load(void)
{
    const char *dir = getenv("PC_MODS_DIR");
    const char *mods = getenv("PC_MODS");
    const char *on = platrevamp_dev_env("PLATREVAMP_SPRITE3D");
    char list[256];
    char *name, *save = NULL;

    sLoaded = 1;
    sOff = on == NULL || on[0] != '1';
    sTrace = getenv("PLATREVAMP_SPRITE3D_TRACE") != NULL;
    if (sOff || dir == NULL || mods == NULL) {
        return;
    }
    snprintf(list, sizeof list, "%s", mods);
    for (name = strtok_r(list, ",", &save); name != NULL; name = strtok_r(NULL, ",", &save)) {
        char path[640];
        FILE *f;
        long size;
        u8 *blob;
        u32 count, i;

        snprintf(path, sizeof path, "%s/%s/.cooked/generated/sprite3d.bin", dir, name);
        f = fopen(path, "rb");
        if (f == NULL) {
            continue;
        }
        fseek(f, 0, SEEK_END);
        size = ftell(f);
        fseek(f, 0, SEEK_SET);
        blob = size > 8 ? malloc((size_t)size) : NULL;
        if (blob == NULL || fread(blob, 1, (size_t)size, f) != (size_t)size
            || memcmp(blob, "S3DP", 4) != 0) {
            free(blob);
            fclose(f);
            continue;
        }
        fclose(f);
        memcpy(&count, blob + 4, 4);
        if (sShells == NULL) {
            sShells = calloc(S3D_MAX_SHELLS, sizeof *sShells);
        }
        for (i = 0; i < count && 8 + 12 * (i + 1) <= (u32)size && sShells != NULL; i++) {
            u32 key, at, len;
            int j, dup = 0;

            memcpy(&key, blob + 8 + 12 * i, 4);
            memcpy(&at, blob + 12 + 12 * i, 4);
            memcpy(&len, blob + 16 + 12 * i, 4);
            for (j = 0; j < sShellN; j++) {
                dup |= sShells[j].key == key;
            }
            if (dup || sShellN >= S3D_MAX_SHELLS || at + len > (u32)size) {
                continue;
            }
            if (build_shell(&sShells[sShellN], key, blob + at, len) == 0) {
                sShellN++;
            }
        }
        free(blob);
    }
    if (sShellN > 0) {
        printf("platrevamp: sprite3d (experimental): %d overworld shell(s) from the packages\n",
               sShellN);
    }
}

static const S3dShell *find_shell(u32 key)
{
    int i;

    for (i = 0; i < sShellN; i++) {
        if (sShells[i].key == key) {
            return &sShells[i];
        }
    }
    return NULL;
}

/* The texture dictionary's names: what survives in the resource after its
 * pixels are thrown away, and differs between any two sheets. */
static u32 names_of(const NNSG3dResTex *tex)
{
    u32 h = 0x811C9DC5u, i;

    for (i = 0; i < tex->dict.numEntry; i++) {
        const NNSG3dResName *nm = NNS_G3dGetResNameByIdx(&tex->dict, i);

        h = fnv32((const u8 *)nm->name, sizeof nm->name, h);
    }
    return h;
}

void platrevamp_sprite3d_note(const void *res_tex, const void *file)
{
    const NNSG3dResTex *tex = res_tex;
    const NNSG3dResTex *src;
    const S3dShell *shell = NULL;
    int i, free_at = -1;

    if (!sLoaded) {
        load();
    }
    if (tex == NULL || file == NULL) {
        return;
    }
    if (!sOff && sShellN > 0 && memcmp(file, "BTX0", 4) == 0) {
        src = NNS_G3dGetTex((const NNSG3dResFileHeader *)file);
        if (src != NULL) {
            const u8 *base = (const u8 *)src;
            u32 h = fnv32(base + src->texInfo.ofsTex, (u32)src->texInfo.sizeTex << 3, 0x811C9DC5u);

            h = fnv32(base + src->plttInfo.ofsPlttData, (u32)src->plttInfo.sizePltt << 3, h);
            shell = find_shell(h);
        }
    }
    for (i = 0; i < S3D_MAX_NOTES; i++) {
        if (sNotes[i].tex == tex) {
            sNotes[i].tex = NULL;
        }
        if (sNotes[i].tex == NULL && free_at < 0) {
            free_at = i;
        }
    }
    if (shell != NULL && free_at >= 0) {
        sNotes[free_at].tex = tex;
        sNotes[free_at].names = names_of(tex);
        sNotes[free_at].shell = shell;
    }
}

static const S3dShell *shell_of(const NNSG3dResTex *tex)
{
    int i;

    for (i = 0; i < S3D_MAX_NOTES; i++) {
        if (sNotes[i].tex == tex) {
            if (sNotes[i].names != names_of(tex)) {
                sNotes[i].tex = NULL;
                return NULL;
            }
            return sNotes[i].shell;
        }
    }
    return NULL;
}

/* "<base>.<n>": frame n-1 of the sheet, or -1. */
static int frame_of(const NNSG3dResTex *tex, int idx)
{
    const NNSG3dResName *nm;
    const char *dotp = NULL;
    int i, n = 0;

    if (idx < 0 || idx >= tex->dict.numEntry) {
        return -1;
    }
    nm = NNS_G3dGetResNameByIdx(&tex->dict, (u32)idx);
    for (i = 0; i < 16 && nm->name[i] != '\0'; i++) {
        if (nm->name[i] == '.') {
            dotp = &nm->name[i];
        }
    }
    if (dotp == NULL) {
        return -1;
    }
    for (dotp++; dotp < nm->name + 16 && *dotp >= '0' && *dotp <= '9'; dotp++) {
        n = n * 10 + (*dotp - '0');
    }
    return n >= 1 && n <= S3D_FRAMES ? n - 1 : -1;
}

/* ---------------------------------------------------------------- draw */

static float fx(fx32 v) { return v / 4096.0f; }
static fx32 tofx(float v) { return (fx32)lrintf(v * 4096.0f); }

static fx16 tofx16(float v)
{
    float c = v * 4096.0f;

    c = c > 32767.0f ? 32767.0f : c < -32768.0f ? -32768.0f : c;
    return (fx16)lrintf(c);
}

static void ge1(u32 op, u32 v)
{
    NNS_G3dGeBufferOP_N(op, &v, 1);
}

static void vertex(V3 p, V3 n, const V3 *u, const V3 *v, float r0, int lit)
{
    /* rule 4 of the tool: the frame camera's projection is the UV */
    NNS_G3dGeTexCoord(tofx(16.0f + dot(p, *u)), tofx(r0 - dot(p, *v)));
    if (lit) {
        NNS_G3dGeNormal(tofx16(n.x * 0.998f), tofx16(n.y * 0.998f), tofx16(n.z * 0.998f));
    }
    /* drawn at a base scale of 16, so a body fits fx16 */
    NNS_G3dGeVtx(tofx16(p.x / 16.0f), tofx16(p.y / 16.0f), tofx16(p.z / 16.0f));
}

int platrevamp_sprite3d_draw(Billboard *bb)
{
    static const u32 kColorMask[8] = {
        0x00000000, 0x00007fff, 0x7fff0000, 0x7fff7fff,
        0x00008000, 0x0000ffff, 0x7fff8000, 0x7fffffff
    };
    const S3dShell *sh;
    const S3dStep *st;
    const NNSG3dResMatData *mat;
    BillboardTexPlttIndex idx;
    VecFx32 cp, ct, cu;
    V3 U, V, D, u, v, d, o;
    MtxFx33 rot;
    VecFx32 trans, scale;
    float a, e, t;
    int f, view, step, r, i, k, lit;
    u32 attr;

    if (!sLoaded) {
        load();
    }
    if (sOff || sShellN == 0 || bb == NULL || bb->rotMatrix != NULL
        || bb->animTexture == NULL || bb->model == NULL) {
        return 0;
    }
    sh = shell_of(bb->animTexture);
    if (sh == NULL) {
        trace(0);
        return 0;
    }
    idx = BillboardGfxSequence_GetTexPlttIndexAt(&bb->gfxSequence, (u16)(bb->frameNum >> FX32_SHIFT));
    f = frame_of(bb->animTexture, idx.textureIdx);
    if (f < 0) {
        return 0;
    }
    /* sixteen frames a group, four facings of four steps; the player's
     * run is a second group (tools/sprite3d.py Step) */
    view = (f % 16) / 4;
    step = f % 4 + 4 * (f / 16);
    if (step >= sh->steps) {
        return 0;
    }
    st = &sh->step[step];
    k = sh->k;

    /* The field camera's right, up and back, in the world. */
    cp = *NNS_G3dGlbGetCameraPos();
    ct = *NNS_G3dGlbGetCameraTarget();
    cu = *NNS_G3dGlbGetCameraUp();
    D = unit(v3(fx(cp.x - ct.x), fx(cp.y - ct.y), fx(cp.z - ct.z)));
    U = unit(cross(v3(fx(cu.x), fx(cu.y), fx(cu.z)), D));
    V = cross(D, U);

    /* The art camera's, in the body: the tool's Cam. */
    a = kViewYaw[view] * (float)M_PI / 180.0f;
    e = sh->pitch * (float)M_PI / 180.0f;
    d = v3(sinf(a) * cosf(e), sinf(e), cosf(a) * cosf(e));
    u = v3(cosf(a), 0.0f, -sinf(a));
    v = v3(-sinf(a) * sinf(e), cosf(e), -cosf(a) * sinf(e));

    /* world = p R, row vectors: R[i][j] = u_i U_j + v_i V_j + d_i D_j. */
    {
        float m[3][3];
        const float pu[3] = { u.x, u.y, u.z }, pv[3] = { v.x, v.y, v.z }, pd[3] = { d.x, d.y, d.z };
        const float wu[3] = { U.x, U.y, U.z }, wv[3] = { V.x, V.y, V.z }, wd[3] = { D.x, D.y, D.z };
        int ii, jj;

        for (ii = 0; ii < 3; ii++) {
            for (jj = 0; jj < 3; jj++) {
                m[ii][jj] = pu[ii] * wu[jj] + pv[ii] * wv[jj] + pd[ii] * wd[jj];
            }
        }
        rot._00 = tofx(m[0][0]); rot._01 = tofx(m[0][1]); rot._02 = tofx(m[0][2]);
        rot._10 = tofx(m[1][0]); rot._11 = tofx(m[1][1]); rot._12 = tofx(m[1][2]);
        rot._20 = tofx(m[2][0]); rot._21 = tofx(m[2][1]); rot._22 = tofx(m[2][2]);
    }

    /* Where the shell's ground point goes: the card's bottom row is at the
     * billboard's position, and the shell's frame row r0 is its ground, so
     * the ground slides along the world's z (y for a level camera) until
     * the two rows meet on screen. */
    o = v3(fx(bb->pos.x), fx(bb->pos.y), fx(bb->pos.z));
    if (fabsf(V.z) > 0.1f) {
        t = (32.0f - sh->r0) / V.z;
        o.z += t;
    } else {
        t = (32.0f - sh->r0) / V.y;
        o.y += t;
    }
    trans.x = tofx(o.x);
    trans.y = tofx(o.y);
    trans.z = tofx(o.z);
    scale.x = (fx32)(((s64)bb->scale.x * 16));
    scale.y = (fx32)(((s64)bb->scale.y * 16));
    scale.z = (fx32)(((s64)bb->scale.z * 16));

    NNS_G3dGlbSetBaseTrans(&trans);
    NNS_G3dGlbSetBaseRot(&rot);
    NNS_G3dGlbSetBaseScale(&scale);
    NNS_G3dGlbFlush();

    /* The card's own material, as NNS's MAT command would send it; the
     * frame's address is already in it (UpdateTexPlttAddressesForCurrentFrame). */
    mat = NNS_G3dGetMatDataByIdx(NNS_G3dGetMat(bb->model), 0);
    {
        u32 m0 = kColorMask[(mat->flag >> 6) & 7], m1 = kColorMask[(mat->flag >> 9) & 7];

        ge1(G3OP_DIF_AMB, (NNS_G3dGlb.prmMatColor0 & ~m0) | (mat->diffAmb & m0));
        ge1(G3OP_SPE_EMI, (NNS_G3dGlb.prmMatColor1 & ~m1) | (mat->specEmi & m1));
    }
    attr = (NNS_G3dGlb.prmPolygonAttr & ~mat->polyAttrMask) | (mat->polyAttr & mat->polyAttrMask);
    attr = (attr & ~0xC0u) | 0x80u; /* front faces only: the shell is closed */
    lit = (attr & 0xFu) != 0;
    pc_gpu3d_lamp_hold(S3D_LAMP_KIND);
    ge1(G3OP_POLYGON_ATTR, attr);
    ge1(G3OP_TEXIMAGE_PARAM, mat->texImageParam);
    ge1(G3OP_TEXPLTT_BASE, mat->texPlttBase);

    for (r = 0; r + 1 < st->rings; r++) {
        int lo = st->flip[r] ? r + 1 : r, hi = st->flip[r] ? r : r + 1;

        NNS_G3dGeBegin(GX_BEGIN_QUAD_STRIP);
        for (i = 0; i <= k; i++) {
            vertex(st->pt[lo][i % k], st->nrm[lo][i % k], &u, &v, sh->r0, lit);
            vertex(st->pt[hi][i % k], st->nrm[hi][i % k], &u, &v, sh->r0, lit);
        }
        NNS_G3dGeEnd();
    }
    NNS_G3dGeBegin(GX_BEGIN_TRIANGLES);
    {
        int top = st->rings - 1;
        V3 up = v3(0, 1, 0), down = v3(0, -1, 0);

        for (i = 0; i < k; i++) {
            int j = (i + 1) % k;
            int ta = st->flip_top ? i : j, tb = st->flip_top ? j : i;
            int ba = st->flip_bot ? j : i, bbi = st->flip_bot ? i : j;

            vertex(st->ctop, up, &u, &v, sh->r0, lit);
            vertex(st->pt[top][ta], up, &u, &v, sh->r0, lit);
            vertex(st->pt[top][tb], up, &u, &v, sh->r0, lit);
            vertex(st->cbot, down, &u, &v, sh->r0, lit);
            vertex(st->pt[0][ba], down, &u, &v, sh->r0, lit);
            vertex(st->pt[0][bbi], down, &u, &v, sh->r0, lit);
        }
    }
    NNS_G3dGeEnd();
    /* The buffer reaches the geometry engine before the hold is let go, or
     * the tag would land on whatever is drawn next. */
    NNS_G3dGeFlushBuffer();
    pc_gpu3d_lamp_hold(0);
    trace(1);
    return 1;
}
