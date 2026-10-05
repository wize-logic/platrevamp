/*
 * platrevamp_quake_assets.c -- Quake's own models, sprites, item boxes and
 * status bar art, drawn by the console's 3D engine.
 *
 * Everything comes out of the tester's own install (platrevamp_quake_pak.c);
 * nothing of it is in the tree. Four of Quake's formats are read, each the
 * classic one every source port reads:
 *
 *   progs/<x>.mdl   alias models: the weapons in hand, the pickups, the
 *                   missiles and the gibs (modelgen.h, R_AliasSetupFrame)
 *   progs/<x>.spr   sprites: the explosion (spritegn.h, R_DrawSprite)
 *   maps/b_<x>.bsp  brush models: the health and ammo boxes (bspfile.h)
 *   gfx.wad         the status bar's pictures (wad.h, Sbar_Draw)
 *
 * HOW THEY ARE DRAWN. Each skin, sprite frame, box texture and picture is cut
 * down to a small power-of-two 256-colour texture -- Quake's palette is
 * already 256 colours, so the texels are Quake's own indices -- and put in
 * the field's texture VRAM through the same NitroSystem manager its maps use
 * (NNS_GfdAllocTexVram). Two palettes go beside them: Quake's, and Quake's
 * with index 255 swapped into slot 0, which the console draws as clear, for
 * the sprites and pictures that are transparent there. Geometry is
 * immediate-mode, like platrevamp_fps_gfx.c's, lit per vertex from Quake's own
 * normal table (anorms.h) since nothing here takes the field's lights.
 *
 * Texture VRAM is the field's and its free space is whatever the map left, so
 * every upload may fail; a model whose skin did not fit is drawn untextured
 * in its skin's colours, and the caller's flat shapes stand in for anything
 * that did not load at all. The field's VRAM goes when the field does, so
 * platrevamp_qassets_release() is called from the field's exit and the next
 * frame that wants an asset loads it again.
 *
 * origin: port | id Software Quake (GPLv2 or later), WinQuake/modelgen.h,
 * spritegn.h, bspfile.h, wad.c, anorms.h, r_alias.c, r_sprite.c, sbar.c.
 * See mmo/docs/ORIGINS.md.
 */

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <nitro.h>
#include <nnsys.h>

#include "platrevamp_fps.h"
#include "platrevamp_quake_assets.h"
#include "platrevamp_quake_pak.h"

/* ---- Quake's tables ------------------------------------------------------- */

static const float ANORMS[162][3] = {
    {-0.525731, 0.000000, 0.850651},
    {-0.442863, 0.238856, 0.864188},
    {-0.295242, 0.000000, 0.955423},
    {-0.309017, 0.500000, 0.809017},
    {-0.162460, 0.262866, 0.951056},
    {0.000000, 0.000000, 1.000000},
    {0.000000, 0.850651, 0.525731},
    {-0.147621, 0.716567, 0.681718},
    {0.147621, 0.716567, 0.681718},
    {0.000000, 0.525731, 0.850651},
    {0.309017, 0.500000, 0.809017},
    {0.525731, 0.000000, 0.850651},
    {0.295242, 0.000000, 0.955423},
    {0.442863, 0.238856, 0.864188},
    {0.162460, 0.262866, 0.951056},
    {-0.681718, 0.147621, 0.716567},
    {-0.809017, 0.309017, 0.500000},
    {-0.587785, 0.425325, 0.688191},
    {-0.850651, 0.525731, 0.000000},
    {-0.864188, 0.442863, 0.238856},
    {-0.716567, 0.681718, 0.147621},
    {-0.688191, 0.587785, 0.425325},
    {-0.500000, 0.809017, 0.309017},
    {-0.238856, 0.864188, 0.442863},
    {-0.425325, 0.688191, 0.587785},
    {-0.716567, 0.681718, -0.147621},
    {-0.500000, 0.809017, -0.309017},
    {-0.525731, 0.850651, 0.000000},
    {0.000000, 0.850651, -0.525731},
    {-0.238856, 0.864188, -0.442863},
    {0.000000, 0.955423, -0.295242},
    {-0.262866, 0.951056, -0.162460},
    {0.000000, 1.000000, 0.000000},
    {0.000000, 0.955423, 0.295242},
    {-0.262866, 0.951056, 0.162460},
    {0.238856, 0.864188, 0.442863},
    {0.262866, 0.951056, 0.162460},
    {0.500000, 0.809017, 0.309017},
    {0.238856, 0.864188, -0.442863},
    {0.262866, 0.951056, -0.162460},
    {0.500000, 0.809017, -0.309017},
    {0.850651, 0.525731, 0.000000},
    {0.716567, 0.681718, 0.147621},
    {0.716567, 0.681718, -0.147621},
    {0.525731, 0.850651, 0.000000},
    {0.425325, 0.688191, 0.587785},
    {0.864188, 0.442863, 0.238856},
    {0.688191, 0.587785, 0.425325},
    {0.809017, 0.309017, 0.500000},
    {0.681718, 0.147621, 0.716567},
    {0.587785, 0.425325, 0.688191},
    {0.955423, 0.295242, 0.000000},
    {1.000000, 0.000000, 0.000000},
    {0.951056, 0.162460, 0.262866},
    {0.850651, -0.525731, 0.000000},
    {0.955423, -0.295242, 0.000000},
    {0.864188, -0.442863, 0.238856},
    {0.951056, -0.162460, 0.262866},
    {0.809017, -0.309017, 0.500000},
    {0.681718, -0.147621, 0.716567},
    {0.850651, 0.000000, 0.525731},
    {0.864188, 0.442863, -0.238856},
    {0.809017, 0.309017, -0.500000},
    {0.951056, 0.162460, -0.262866},
    {0.525731, 0.000000, -0.850651},
    {0.681718, 0.147621, -0.716567},
    {0.681718, -0.147621, -0.716567},
    {0.850651, 0.000000, -0.525731},
    {0.809017, -0.309017, -0.500000},
    {0.864188, -0.442863, -0.238856},
    {0.951056, -0.162460, -0.262866},
    {0.147621, 0.716567, -0.681718},
    {0.309017, 0.500000, -0.809017},
    {0.425325, 0.688191, -0.587785},
    {0.442863, 0.238856, -0.864188},
    {0.587785, 0.425325, -0.688191},
    {0.688191, 0.587785, -0.425325},
    {-0.147621, 0.716567, -0.681718},
    {-0.309017, 0.500000, -0.809017},
    {0.000000, 0.525731, -0.850651},
    {-0.525731, 0.000000, -0.850651},
    {-0.442863, 0.238856, -0.864188},
    {-0.295242, 0.000000, -0.955423},
    {-0.162460, 0.262866, -0.951056},
    {0.000000, 0.000000, -1.000000},
    {0.295242, 0.000000, -0.955423},
    {0.162460, 0.262866, -0.951056},
    {-0.442863, -0.238856, -0.864188},
    {-0.309017, -0.500000, -0.809017},
    {-0.162460, -0.262866, -0.951056},
    {0.000000, -0.850651, -0.525731},
    {-0.147621, -0.716567, -0.681718},
    {0.147621, -0.716567, -0.681718},
    {0.000000, -0.525731, -0.850651},
    {0.309017, -0.500000, -0.809017},
    {0.442863, -0.238856, -0.864188},
    {0.162460, -0.262866, -0.951056},
    {0.238856, -0.864188, -0.442863},
    {0.500000, -0.809017, -0.309017},
    {0.425325, -0.688191, -0.587785},
    {0.716567, -0.681718, -0.147621},
    {0.688191, -0.587785, -0.425325},
    {0.587785, -0.425325, -0.688191},
    {0.000000, -0.955423, -0.295242},
    {0.000000, -1.000000, 0.000000},
    {0.262866, -0.951056, -0.162460},
    {0.000000, -0.850651, 0.525731},
    {0.000000, -0.955423, 0.295242},
    {0.238856, -0.864188, 0.442863},
    {0.262866, -0.951056, 0.162460},
    {0.500000, -0.809017, 0.309017},
    {0.716567, -0.681718, 0.147621},
    {0.525731, -0.850651, 0.000000},
    {-0.238856, -0.864188, -0.442863},
    {-0.500000, -0.809017, -0.309017},
    {-0.262866, -0.951056, -0.162460},
    {-0.850651, -0.525731, 0.000000},
    {-0.716567, -0.681718, -0.147621},
    {-0.716567, -0.681718, 0.147621},
    {-0.525731, -0.850651, 0.000000},
    {-0.500000, -0.809017, 0.309017},
    {-0.238856, -0.864188, 0.442863},
    {-0.262866, -0.951056, 0.162460},
    {-0.864188, -0.442863, 0.238856},
    {-0.809017, -0.309017, 0.500000},
    {-0.688191, -0.587785, 0.425325},
    {-0.681718, -0.147621, 0.716567},
    {-0.442863, -0.238856, 0.864188},
    {-0.587785, -0.425325, 0.688191},
    {-0.309017, -0.500000, 0.809017},
    {-0.147621, -0.716567, 0.681718},
    {-0.425325, -0.688191, 0.587785},
    {-0.162460, -0.262866, 0.951056},
    {0.442863, -0.238856, 0.864188},
    {0.162460, -0.262866, 0.951056},
    {0.309017, -0.500000, 0.809017},
    {0.147621, -0.716567, 0.681718},
    {0.000000, -0.525731, 0.850651},
    {0.425325, -0.688191, 0.587785},
    {0.587785, -0.425325, 0.688191},
    {0.688191, -0.587785, 0.425325},
    {-0.955423, 0.295242, 0.000000},
    {-0.951056, 0.162460, 0.262866},
    {-1.000000, 0.000000, 0.000000},
    {-0.850651, 0.000000, 0.525731},
    {-0.955423, -0.295242, 0.000000},
    {-0.951056, -0.162460, 0.262866},
    {-0.864188, 0.442863, -0.238856},
    {-0.951056, 0.162460, -0.262866},
    {-0.809017, 0.309017, -0.500000},
    {-0.864188, -0.442863, -0.238856},
    {-0.951056, -0.162460, -0.262866},
    {-0.809017, -0.309017, -0.500000},
    {-0.681718, 0.147621, -0.716567},
    {-0.681718, -0.147621, -0.716567},
    {-0.850651, 0.000000, -0.525731},
    {-0.688191, 0.587785, -0.425325},
    {-0.587785, 0.425325, -0.688191},
    {-0.425325, 0.688191, -0.587785},
    {-0.425325, -0.688191, -0.587785},
    {-0.587785, -0.425325, -0.688191},
    {-0.688191, -0.587785, -0.425325},
};

/* ---- the palette, and the textures ------------------------------------------- */

typedef struct {
    int ok;
    NNSGfdTexKey key;
    u32 addr;
    int w, h;          /* texels */
    int sizeS, sizeT;  /* GX_TEXSIZE_* */
    int clear;         /* 1: the swapped palette, slot 0 clear (Quake's 255);
                        * 2: Quake's palette with its own 0 clear (conchars) */
} QTex;

static GXRgb s_pal[256];
static int s_palLoaded;
static NNSGfdPlttKey s_palKey[2];
static u32 s_palAddr[2];
static int s_palUp;
static u32 s_vramUsed;
static int s_vramFailed;

/* The polygons this frame has spent on Quake's things, against a budget
 * that leaves the map its share of the console's 2048. */
static int s_polys;
#define POLY_BUDGET 1100

static void load_palette(void)
{
    uint32_t len;
    uint8_t *p;
    int i;

    if (s_palLoaded)
        return;
    s_palLoaded = -1;
    p = platrevamp_pak_load("gfx/palette.lmp", &len);
    if (p == NULL || len < 768) {
        free(p);
        return;
    }
    for (i = 0; i < 256; i++)
        s_pal[i] = (GXRgb)GX_RGB(p[i * 3] >> 3, p[i * 3 + 1] >> 3, p[i * 3 + 2] >> 3);
    free(p);
    s_palLoaded = 1;
}

static int palettes_up(void)
{
    static GXRgb pal[2][256];
    int k;

    if (s_palUp)
        return s_palUp > 0;
    load_palette();
    if (s_palLoaded <= 0)
        return 0;
    memcpy(pal[0], s_pal, sizeof s_pal);
    memcpy(pal[1], s_pal, sizeof s_pal);
    pal[1][0] = s_pal[255];
    pal[1][255] = s_pal[0];
    for (k = 0; k < 2; k++) {
        s_palKey[k] = NNS_GfdAllocPlttVram(sizeof pal[k], FALSE, 0);
        if (s_palKey[k] == NNS_GFD_ALLOC_ERROR_PLTTKEY) {
            printf("platrevamp: quake: no palette VRAM; models draw untextured\n");
            s_palUp = -1;
            return 0;
        }
        s_palAddr[k] = NNS_GfdGetPlttKeyAddr(s_palKey[k]);
        DC_FlushRange(pal[k], sizeof pal[k]);
        GX_BeginLoadTexPltt();
        GX_LoadTexPltt(pal[k], s_palAddr[k], sizeof pal[k]);
        GX_EndLoadTexPltt();
    }
    s_palUp = 1;
    return 1;
}

static int size_enum(int texels)
{
    int e = 0;

    while ((8 << e) < texels && e < 7)
        e++;
    return e;
}

/* The largest power of two not over `n`, between 8 and `cap`. */
static int pow2_fit(int n, int cap)
{
    int p = 8;

    while (p * 2 <= n && p * 2 <= cap)
        p *= 2;
    return p;
}

/* Quake's indices into a texture: nearest-sampled to w x h, with 255 and 0
 * swapped when the picture is clear at 255. */
static int make_texture(QTex *t, const uint8_t *src, int sw, int sh, int w, int h, int clear)
{
    uint8_t *buf;
    int x, y;

    memset(t, 0, sizeof *t);
    if (!palettes_up() || src == NULL || sw <= 0 || sh <= 0)
        return 0;
    buf = malloc((size_t)w * h);
    if (buf == NULL)
        return 0;
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            uint8_t c = src[(y * sh / h) * sw + (x * sw / w)];

            if (clear == 1)
                c = c == 255 ? 0 : (c == 0 ? 255 : c);
            buf[y * w + x] = c;
        }
    }
    t->key = NNS_GfdAllocTexVram((u32)(w * h), FALSE, 0);
    if (t->key == NNS_GFD_ALLOC_ERROR_TEXKEY) {
        if (!s_vramFailed)
            printf("platrevamp: quake: texture VRAM full after %u bytes; the rest draw untextured\n",
                   (unsigned)s_vramUsed);
        s_vramFailed = 1;
        free(buf);
        return 0;
    }
    t->addr = NNS_GfdGetTexKeyAddr(t->key);
    DC_FlushRange(buf, (u32)(w * h));
    GX_BeginLoadTex();
    GX_LoadTex(buf, t->addr, (u32)(w * h));
    GX_EndLoadTex();
    free(buf);
    t->w = w;
    t->h = h;
    t->sizeS = size_enum(w);
    t->sizeT = size_enum(h);
    t->clear = clear;
    t->ok = 1;
    s_vramUsed += (u32)(w * h);
    return 1;
}

static void free_texture(QTex *t)
{
    if (t->ok)
        NNS_GfdFreeTexVram(t->key);
    t->ok = 0;
}

static void tex_bind(const QTex *t, int repeat)
{
    G3_TexImageParam(GX_TEXFMT_PLTT256, GX_TEXGEN_TEXCOORD, (GXTexSizeS)t->sizeS,
                     (GXTexSizeT)t->sizeT, repeat ? GX_TEXREPEAT_ST : GX_TEXREPEAT_NONE,
                     GX_TEXFLIP_NONE, t->clear ? GX_TEXPLTTCOLOR0_TRNS : GX_TEXPLTTCOLOR0_USE,
                     t->addr);
    G3_TexPlttBase(s_palAddr[t->clear == 1 ? 1 : 0], GX_TEXFMT_PLTT256);
}

static void tex_unbind(void)
{
    G3_TexImageParam(GX_TEXFMT_NONE, GX_TEXGEN_NONE, GX_TEXSIZE_S8, GX_TEXSIZE_T8,
                     GX_TEXREPEAT_NONE, GX_TEXFLIP_NONE, GX_TEXPLTTCOLOR0_USE, 0);
}

static int le32(const uint8_t *p)
{
    return (int)((uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24));
}

static float lef(const uint8_t *p)
{
    union {
        uint32_t u;
        float f;
    } v;

    v.u = (uint32_t)le32(p);
    return v.f;
}

static fx16 v16(float v)
{
    if (v > 7.99f)
        v = 7.99f;
    if (v < -7.99f)
        v = -7.99f;
    return (fx16)(v * 4096.0f);
}

static fx32 fx(float v)
{
    return (fx32)(v * (float)FX32_ONE);
}

/* ---- alias models ---------------------------------------------------------- */

#define MAX_SKINS 3

typedef struct {
    int tried, ok;
    int numverts, numtris, numframes, numskins, skinw, skinh;
    float scale[3], origin[3];
    int *st;           /* onseam, s, t */
    int *tris;         /* facesfront, v0, v1, v2 */
    uint8_t *frames;   /* numframes x numverts x (x, y, z, normal) */
    uint8_t *skinPix[MAX_SKINS];
    QTex skin[MAX_SKINS];
    int skinTried[MAX_SKINS];
    GXRgb *vcolor;     /* per vertex, from the skin: the untextured fallback */
} QMdl;

static const char *const MDL_NAMES[QM_COUNT] = {
    [QM_V_AXE] = "progs/v_axe.mdl",
    [QM_V_SHOT] = "progs/v_shot.mdl",
    [QM_V_SHOT2] = "progs/v_shot2.mdl",
    [QM_V_NAIL] = "progs/v_nail.mdl",
    [QM_V_NAIL2] = "progs/v_nail2.mdl",
    [QM_V_ROCK] = "progs/v_rock.mdl",
    [QM_V_ROCK2] = "progs/v_rock2.mdl",
    [QM_V_LIGHT] = "progs/v_light.mdl",
    [QM_G_SHOT] = "progs/g_shot.mdl",
    [QM_G_NAIL] = "progs/g_nail.mdl",
    [QM_G_NAIL2] = "progs/g_nail2.mdl",
    [QM_G_ROCK] = "progs/g_rock.mdl",
    [QM_G_ROCK2] = "progs/g_rock2.mdl",
    [QM_G_LIGHT] = "progs/g_light.mdl",
    [QM_ARMOR] = "progs/armor.mdl",
    [QM_MISSILE] = "progs/missile.mdl",
    [QM_GRENADE] = "progs/grenade.mdl",
    [QM_SPIKE] = "progs/spike.mdl",
    [QM_S_SPIKE] = "progs/s_spike.mdl",
    [QM_BOLT2] = "progs/bolt2.mdl",
    [QM_GIB1] = "progs/gib1.mdl",
    [QM_GIB2] = "progs/gib2.mdl",
    [QM_GIB3] = "progs/gib3.mdl",
};

static QMdl s_mdl[QM_COUNT];

static void mdl_free(QMdl *m)
{
    int k;

    for (k = 0; k < MAX_SKINS; k++) {
        free_texture(&m->skin[k]);
        free(m->skinPix[k]);
    }
    free(m->st);
    free(m->tris);
    free(m->frames);
    free(m->vcolor);
    memset(m, 0, sizeof *m);
}

/* Mod_LoadAliasModel, for the parts drawn here: the first skin of a group,
 * the first frame of a frame group. */
static int mdl_parse(QMdl *m, const uint8_t *b, uint32_t n)
{
    uint32_t p = 84;
    int i, k;

    if (n < 84 || memcmp(b, "IDPO", 4) != 0 || le32(b + 4) != 6)
        return 0;
    for (i = 0; i < 3; i++) {
        m->scale[i] = lef(b + 8 + i * 4);
        m->origin[i] = lef(b + 20 + i * 4);
    }
    m->numskins = le32(b + 48);
    m->skinw = le32(b + 52);
    m->skinh = le32(b + 56);
    m->numverts = le32(b + 60);
    m->numtris = le32(b + 64);
    m->numframes = le32(b + 68);
    if (m->numverts <= 0 || m->numverts > 2048 || m->numtris <= 0 || m->numtris > 4096
        || m->numframes <= 0 || m->numframes > 256 || m->skinw <= 0 || m->skinh <= 0)
        return 0;

    for (k = 0; k < m->numskins; k++) {
        uint32_t sz = (uint32_t)(m->skinw * m->skinh);
        int type, groupN = 1;

        if (p + 4 > n)
            return 0;
        type = le32(b + p);
        p += 4;
        if (type != 0) {
            groupN = le32(b + p);
            p += 4 + 4 * (uint32_t)groupN;
        }
        if (p + sz * (uint32_t)groupN > n)
            return 0;
        if (k < MAX_SKINS) {
            m->skinPix[k] = malloc(sz);
            if (m->skinPix[k] == NULL)
                return 0;
            memcpy(m->skinPix[k], b + p, sz);
        }
        p += sz * (uint32_t)groupN;
    }
    if (m->numskins > MAX_SKINS)
        m->numskins = MAX_SKINS;

    m->st = malloc(sizeof(int) * 3 * m->numverts);
    m->tris = malloc(sizeof(int) * 4 * m->numtris);
    m->frames = malloc((size_t)m->numframes * m->numverts * 4);
    if (m->st == NULL || m->tris == NULL || m->frames == NULL)
        return 0;
    if (p + 12u * m->numverts + 16u * m->numtris > n)
        return 0;
    for (i = 0; i < m->numverts * 3; i++)
        m->st[i] = le32(b + p + i * 4);
    p += 12u * m->numverts;
    for (i = 0; i < m->numtris * 4; i++)
        m->tris[i] = le32(b + p + i * 4);
    p += 16u * m->numtris;

    for (k = 0; k < m->numframes; k++) {
        int type, sub = 1;

        if (p + 4 > n)
            return 0;
        type = le32(b + p);
        p += 4;
        if (type != 0) {
            sub = le32(b + p);
            p += 4 + 8 + 4 * (uint32_t)sub;
        }
        /* daliasframe_t: bboxmin, bboxmax, name[16], then the vertices. */
        if (p + 24 + 4u * m->numverts > n)
            return 0;
        memcpy(m->frames + (size_t)k * m->numverts * 4, b + p + 24, (size_t)m->numverts * 4);
        p += (24 + 4u * m->numverts) * (uint32_t)sub;
    }

    for (i = 0; i < m->numverts * 4 * m->numframes; i += 4) {
        if (m->frames[i + 3] >= 162)
            m->frames[i + 3] = 0;
    }

    m->vcolor = malloc(sizeof(GXRgb) * m->numverts);
    if (m->vcolor != NULL && m->skinPix[0] != NULL && s_palLoaded > 0) {
        for (i = 0; i < m->numverts; i++) {
            int s = m->st[i * 3 + 1], t = m->st[i * 3 + 2];

            if (s < 0)
                s = 0;
            if (t < 0)
                t = 0;
            if (s >= m->skinw)
                s = m->skinw - 1;
            if (t >= m->skinh)
                t = m->skinh - 1;
            m->vcolor[i] = s_pal[m->skinPix[0][t * m->skinw + s]];
        }
    } else if (m->vcolor != NULL) {
        for (i = 0; i < m->numverts; i++)
            m->vcolor[i] = GX_RGB(20, 20, 20);
    }
    return 1;
}

static QMdl *mdl_get(int id)
{
    QMdl *m;

    if (id < 0 || id >= QM_COUNT)
        return NULL;
    m = &s_mdl[id];
    if (!m->tried) {
        uint32_t len;
        uint8_t *b;

        m->tried = 1;
        load_palette();
        b = platrevamp_pak_load(MDL_NAMES[id], &len);
        if (b != NULL) {
            m->ok = mdl_parse(m, b, len);
            if (!m->ok) {
                mdl_free(m);
                m->tried = 1;
            }
        }
        free(b);
    }
    return m->ok ? m : NULL;
}

int platrevamp_qmdl_ready(int id)
{
    return mdl_get(id) != NULL;
}

int platrevamp_qmdl_frames(int id)
{
    QMdl *m = mdl_get(id);

    return m != NULL ? m->numframes : 0;
}

/* Viewmodels get the bigger texture: they fill a third of the screen. */
static QTex *mdl_skin(QMdl *m, int id, int skin)
{
    if (skin < 0 || skin >= m->numskins)
        skin = 0;
    if (!m->skinTried[skin]) {
        int cap = id <= QM_V_LIGHT ? 128 : 64;

        m->skinTried[skin] = 1;
        make_texture(&m->skin[skin], m->skinPix[skin], m->skinw, m->skinh,
                     pow2_fit(m->skinw, cap), pow2_fit(m->skinh, cap / 2 < 32 ? 32 : cap / 2), 0);
    }
    return m->skin[skin].ok ? &m->skin[skin] : NULL;
}

/* R_AliasDrawModel's shape, at this engine's scale. `fwd`, `left` and `up`
 * are where the model's own x, y and z point -- world axes for a thing in the
 * world, the camera's for the weapon in hand -- and `light` is 0..1. The
 * vertex bytes are Quake units over 32 so they fit fx16, and the matrix puts
 * the 32 and PLATREVAMP_Q back. */
static int mdl_draw(int id, int frame, int skin, const fvec3 *at, const fvec3 *fwd,
                     const fvec3 *left, const fvec3 *up, float scale, float light, int alpha)
{
    QMdl *m = mdl_get(id);
    QTex *tex;
    MtxFx33 rot;
    const uint8_t *verts;
    float k;
    int i, c;
    /* Light from above and a little in front of the model. */
    const float lx = 0.4f, ly = 0.2f, lz = 0.9f;

    if (m == NULL || s_polys + m->numtris > POLY_BUDGET)
        return 0;
    s_polys += m->numtris;
    if (frame < 0 || frame >= m->numframes)
        frame = 0;
    verts = m->frames + (size_t)frame * m->numverts * 4;
    tex = mdl_skin(m, id, skin);

    G3_PushMtx();
    G3_Translate(fx(at->x), fx(at->y), fx(at->z));
    rot.m[0][0] = fx(fwd->x);
    rot.m[0][1] = fx(fwd->y);
    rot.m[0][2] = fx(fwd->z);
    rot.m[1][0] = fx(left->x);
    rot.m[1][1] = fx(left->y);
    rot.m[1][2] = fx(left->z);
    rot.m[2][0] = fx(up->x);
    rot.m[2][1] = fx(up->y);
    rot.m[2][2] = fx(up->z);
    G3_MultMtx33(&rot);
    k = 32.0f * PLATREVAMP_Q * scale;
    G3_Scale(fx(k), fx(k), fx(k));

    if (tex != NULL)
        tex_bind(tex, 0);
    else
        tex_unbind();
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, alpha < 31 ? 50 : 0,
                   alpha, 0);
    G3_Begin(GX_BEGIN_TRIANGLES);
    for (i = 0; i < m->numtris; i++) {
        const int *t = &m->tris[i * 4];

        for (c = 1; c <= 3; c++) {
            int v = t[c];
            const uint8_t *tv;
            const float *nrm;
            float shade, s, tt;
            int g;

            if (v < 0 || v >= m->numverts)
                v = 0;
            tv = verts + v * 4;
            nrm = ANORMS[tv[3]];
            shade = 0.55f + 0.45f * (nrm[0] * lx + nrm[1] * ly + nrm[2] * lz);
            if (shade < 0.35f)
                shade = 0.35f;
            shade *= light;
            if (shade > 1.0f)
                shade = 1.0f;
            if (tex != NULL) {
                g = (int)(shade * 31.0f);
                G3_Color(GX_RGB(g, g, g));
                s = (float)m->st[v * 3 + 1];
                tt = (float)m->st[v * 3 + 2];
                if (m->st[v * 3] && !t[0])
                    s += m->skinw * 0.5f;  /* the back half of a seam */
                G3_TexCoord(fx((s + 0.5f) * tex->w / m->skinw), fx((tt + 0.5f) * tex->h / m->skinh));
            } else {
                GXRgb vc = m->vcolor[v];

                G3_Color(GX_RGB((int)((vc & 31) * shade), (int)(((vc >> 5) & 31) * shade),
                                (int)(((vc >> 10) & 31) * shade)));
            }
            G3_Vtx(v16((tv[0] * m->scale[0] + m->origin[0]) / 32.0f),
                   v16((tv[1] * m->scale[1] + m->origin[1]) / 32.0f),
                   v16((tv[2] * m->scale[2] + m->origin[2]) / 32.0f));
        }
    }
    G3_End();
    tex_unbind();
    G3_PopMtx(1);
    return 1;
}

/* In the world, facing `yaw` (this engine's: 0 north, turning right). Quake's
 * model x is the way the entity faces, y its left, z up; `pitch` tips the
 * nose up, as a missile's angles do. */
int platrevamp_qmdl_draw_world(int id, int frame, int skin, float x, float y, float z,
                            float yaw, float pitch, float scale, float light, int alpha)
{
    fvec3 at = { x, y, z }, f, l, u;
    float cp = cosf(pitch), sp = sinf(pitch);

    if (mdl_get(id) == NULL)
        return 0;
    f.x = sinf(yaw) * cp;
    f.y = sp;
    f.z = -cosf(yaw) * cp;
    l.x = -cosf(yaw);
    l.y = 0;
    l.z = -sinf(yaw);
    /* up = forward x left: x east, y up, z south is right-handed. */
    u.x = f.y * l.z - f.z * l.y;
    u.y = f.z * l.x - f.x * l.z;
    u.z = f.x * l.y - f.y * l.x;
    return mdl_draw(id, frame, skin, &at, &f, &l, &u, scale, light, alpha);
}

/* The weapon in hand, in the camera's space: V_CalcViewModel puts the model
 * at the eye with the view's angles, so its x is straight ahead (-z here),
 * its y the view's left and its z the view's up.
 *
 * Quake draws that view only above the status bar -- a 320x152 viewport with
 * a 90-degree horizontal fov, so tan(fov_y/2) is 152/320 -- while this one
 * fills the screen at the field camera's own fov. So that the gun lands
 * where Quake put it, its height is mapped from Quake's viewport into this
 * one: y' = (152/200) * y * tan(ours) / (152/320) + (24/200) * 2 * depth *
 * tan(ours), a scale and a shear, folded into the model's up and forward.
 * `up` and `ahead` are Quake's own nudges (the bob, the status bar fudge),
 * in field units. */
int platrevamp_qmdl_draw_view(int id, int frame, float fovTan, float up, float ahead)
{
    float scaleY = (152.0f / 200.0f) * fovTan / (152.0f / 320.0f);
    float shear = (24.0f / 200.0f) * 2.0f * fovTan;
    fvec3 at = { 0, up * scaleY + ahead * shear, -ahead };
    fvec3 f = { 0, shear, -1 }, l = { -1, 0, 0 }, u = { 0, scaleY, 0 };

    if (mdl_get(id) == NULL)
        return 0;
    return mdl_draw(id, frame, 0, &at, &f, &l, &u, 1.0f, 1.0f, 31);
}

/* ---- sprites ------------------------------------------------------------------- */

#define MAX_SPR_FRAMES 8

typedef struct {
    int tried, ok, numframes;
    struct {
        int ox, oy, w, h;
        uint8_t *pix;
        QTex tex;
        int texTried;
    } f[MAX_SPR_FRAMES];
} QSpr;

static QSpr s_explod;

static int spr_load(QSpr *s, const char *name)
{
    uint32_t len, p = 36;
    uint8_t *b;
    int k, n;

    s->tried = 1;
    b = platrevamp_pak_load(name, &len);
    if (b == NULL)
        return 0;
    if (len < 36 || memcmp(b, "IDSP", 4) != 0) {
        free(b);
        return 0;
    }
    n = le32(b + 24);
    for (k = 0; k < n && k < MAX_SPR_FRAMES; k++) {
        int type, w, h;

        if (p + 4 > len)
            break;
        type = le32(b + p);
        p += 4;
        if (type != 0)
            break;  /* a group; the explosion has none */
        if (p + 16 > len)
            break;
        w = le32(b + p + 8);
        h = le32(b + p + 12);
        if (w <= 0 || h <= 0 || p + 16 + (uint32_t)(w * h) > len)
            break;
        s->f[k].ox = le32(b + p);
        s->f[k].oy = le32(b + p + 4);
        s->f[k].w = w;
        s->f[k].h = h;
        s->f[k].pix = malloc((size_t)w * h);
        if (s->f[k].pix == NULL)
            break;
        memcpy(s->f[k].pix, b + p + 16, (size_t)w * h);
        p += 16 + (uint32_t)(w * h);
        s->numframes = k + 1;
    }
    free(b);
    s->ok = s->numframes > 0;
    return s->ok;
}

int platrevamp_qspr_explosion_frames(void)
{
    if (!s_explod.tried)
        spr_load(&s_explod, "progs/s_explod.spr");
    return s_explod.ok ? s_explod.numframes : 0;
}

/* R_DrawSprite, SPR_VP_PARALLEL: the frame's own rectangle around the point,
 * turned to the camera. */
int platrevamp_qspr_draw_explosion(int frame, float x, float y, float z, float camYaw)
{
    float rx = cosf(camYaw), rz = sinf(camYaw), l, r, t, bt;
    QSpr *s = &s_explod;

    if (platrevamp_qspr_explosion_frames() == 0 || frame < 0 || frame >= s->numframes)
        return 0;
    if (!s->f[frame].texTried) {
        s->f[frame].texTried = 1;
        make_texture(&s->f[frame].tex, s->f[frame].pix, s->f[frame].w, s->f[frame].h,
                     pow2_fit(s->f[frame].w, 64), pow2_fit(s->f[frame].h, 64), 1);
    }
    if (!s->f[frame].tex.ok || s_polys + 1 > POLY_BUDGET)
        return 0;
    s_polys++;
    l = s->f[frame].ox * PLATREVAMP_Q;
    r = (s->f[frame].ox + s->f[frame].w) * PLATREVAMP_Q;
    t = s->f[frame].oy * PLATREVAMP_Q;
    bt = (s->f[frame].oy - s->f[frame].h) * PLATREVAMP_Q;

    G3_PushMtx();
    G3_Translate(fx(x), fx(y), fx(z));
    G3_Scale(fx(16), fx(16), fx(16));
    tex_bind(&s->f[frame].tex, 0);
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, 0, 31, 0);
    G3_Begin(GX_BEGIN_QUADS);
    G3_Color(GX_RGB(31, 31, 31));
    G3_TexCoord(0, fx((float)s->f[frame].tex.h));
    G3_Vtx(v16(rx * l / 16), v16(bt / 16), v16(rz * l / 16));
    G3_TexCoord(fx((float)s->f[frame].tex.w), fx((float)s->f[frame].tex.h));
    G3_Vtx(v16(rx * r / 16), v16(bt / 16), v16(rz * r / 16));
    G3_TexCoord(fx((float)s->f[frame].tex.w), 0);
    G3_Vtx(v16(rx * r / 16), v16(t / 16), v16(rz * r / 16));
    G3_TexCoord(0, 0);
    G3_Vtx(v16(rx * l / 16), v16(t / 16), v16(rz * l / 16));
    G3_End();
    tex_unbind();
    G3_PopMtx(1);
    return 1;
}

/* ---- brush models: the boxes ---------------------------------------------------- */

#define MAX_BOX_TEX   8
#define MAX_BOX_FACES 16
#define MAX_FACE_VERTS 8

typedef struct {
    int tried, ok;
    int numfaces;
    struct {
        int nv, tex;
        float v[MAX_FACE_VERTS][3];
        float st[MAX_FACE_VERTS][2];
        float shade;
    } face[MAX_BOX_FACES];
    struct {
        int w, h;
        uint8_t *pix;
        QTex tex;
        int texTried;
        GXRgb avg;
    } tex[MAX_BOX_TEX];
    int numtex;
    float center[3];
} QBox;

static const char *const BOX_NAMES[QB_COUNT] = {
    [QB_HEALTH] = "maps/b_bh25.bsp",
    [QB_MEGAHEALTH] = "maps/b_bh100.bsp",
    [QB_SHELLS] = "maps/b_shell0.bsp",
    [QB_NAILS] = "maps/b_nail0.bsp",
    [QB_ROCKETS] = "maps/b_rock0.bsp",
    [QB_CELLS] = "maps/b_batt0.bsp",
};

static QBox s_box[QB_COUNT];

/* Mod_LoadBrushModel, cut to a box: its faces, their texture vectors and
 * miptex, and the first model's extent to centre it on its spot. */
static int box_parse(QBox *bx, const uint8_t *b, uint32_t n)
{
    int lofs[15], llen[15], i, j;
    const uint8_t *planes, *verts, *edges, *surf, *texinfo, *faces, *texl, *models;
    float mins[3], maxs[3];

    if (n < 4 + 15 * 8 || le32(b) != 29)
        return 0;
    for (i = 0; i < 15; i++) {
        lofs[i] = le32(b + 4 + i * 8);
        llen[i] = le32(b + 8 + i * 8);
        if (lofs[i] < 0 || llen[i] < 0 || (uint32_t)(lofs[i] + llen[i]) > n)
            return 0;
    }
    planes = b + lofs[1];
    verts = b + lofs[3];
    texinfo = b + lofs[6];
    faces = b + lofs[7];
    edges = b + lofs[12];
    surf = b + lofs[13];
    texl = b + lofs[2];
    models = b + lofs[14];
    if (llen[14] < 64)
        return 0;

    /* miptex: a count, offsets, then each name[16], width, height, offsets[4]. */
    if (llen[2] >= 4) {
        int nt = le32(texl);

        for (i = 0; i < nt && i < MAX_BOX_TEX; i++) {
            int o = le32(texl + 4 + i * 4);
            const uint8_t *mt;
            int w, h, p0;

            if (o < 0 || o + 40 > llen[2])
                continue;
            mt = texl + o;
            w = le32(mt + 16);
            h = le32(mt + 20);
            p0 = le32(mt + 24);
            if (w <= 0 || h <= 0 || o + p0 + w * h > llen[2])
                continue;
            bx->tex[i].w = w;
            bx->tex[i].h = h;
            bx->tex[i].pix = malloc((size_t)w * h);
            if (bx->tex[i].pix != NULL) {
                int r = 0, g = 0, bl = 0, k;

                memcpy(bx->tex[i].pix, mt + p0, (size_t)w * h);
                for (k = 0; k < w * h; k++) {
                    GXRgb c = s_pal[bx->tex[i].pix[k]];

                    r += c & 31;
                    g += (c >> 5) & 31;
                    bl += (c >> 10) & 31;
                }
                bx->tex[i].avg = GX_RGB(r / (w * h), g / (w * h), bl / (w * h));
            }
            bx->numtex = i + 1;
        }
    }

    for (i = 0; i < 3; i++) {
        mins[i] = lef(models + i * 4);
        maxs[i] = lef(models + 12 + i * 4);
        bx->center[i] = (mins[i] + maxs[i]) * 0.5f;
    }
    bx->center[2] = mins[2];

    for (i = 0; i < llen[7] / 20 && bx->numfaces < MAX_BOX_FACES; i++) {
        const uint8_t *f = faces + i * 20;
        int planenum = (int16_t)(f[0] | (f[1] << 8));
        int side = (int16_t)(f[2] | (f[3] << 8));
        int firstedge = le32(f + 4);
        int numedges = (int16_t)(f[8] | (f[9] << 8));
        int ti = (int16_t)(f[10] | (f[11] << 8));
        const uint8_t *tinf;
        float vecs[2][4], nz;
        int fi = bx->numfaces;

        if (numedges < 3 || numedges > MAX_FACE_VERTS || ti < 0 || (ti + 1) * 40 > llen[6])
            continue;
        tinf = texinfo + ti * 40;
        for (j = 0; j < 8; j++)
            vecs[j / 4][j % 4] = lef(tinf + j * 4);
        bx->face[fi].tex = le32(tinf + 32);
        for (j = 0; j < numedges; j++) {
            int se, e, vi;
            const uint8_t *ed;

            if ((firstedge + j + 1) * 4 > llen[13])
                return 0;
            se = le32(surf + (firstedge + j) * 4);
            e = se < 0 ? -se : se;
            if ((e + 1) * 4 > llen[12])
                return 0;
            ed = edges + e * 4;
            vi = se < 0 ? (ed[2] | (ed[3] << 8)) : (ed[0] | (ed[1] << 8));
            if ((vi + 1) * 12 > llen[3])
                return 0;
            bx->face[fi].v[j][0] = lef(verts + vi * 12);
            bx->face[fi].v[j][1] = lef(verts + vi * 12 + 4);
            bx->face[fi].v[j][2] = lef(verts + vi * 12 + 8);
            bx->face[fi].st[j][0] = bx->face[fi].v[j][0] * vecs[0][0] + bx->face[fi].v[j][1] * vecs[0][1]
                + bx->face[fi].v[j][2] * vecs[0][2] + vecs[0][3];
            bx->face[fi].st[j][1] = bx->face[fi].v[j][0] * vecs[1][0] + bx->face[fi].v[j][1] * vecs[1][1]
                + bx->face[fi].v[j][2] * vecs[1][2] + vecs[1][3];
        }
        bx->face[fi].nv = numedges;
        nz = 0.0f;
        if (planenum >= 0 && (planenum + 1) * 20 <= llen[1])
            nz = lef(planes + planenum * 20 + 8) * (side ? -1.0f : 1.0f);
        /* The top lit, the sides by how far they lean to it. */
        bx->face[fi].shade = 0.7f + 0.3f * nz;
        bx->numfaces++;
    }
    return bx->numfaces > 0;
}

int platrevamp_qbox_ready(int id)
{
    QBox *bx;

    if (id < 0 || id >= QB_COUNT)
        return 0;
    bx = &s_box[id];
    if (!bx->tried) {
        uint32_t len;
        uint8_t *b;

        bx->tried = 1;
        load_palette();
        b = platrevamp_pak_load(BOX_NAMES[id], &len);
        if (b != NULL)
            bx->ok = box_parse(bx, b, len);
        free(b);
    }
    return bx->ok;
}

/* The box on the ground at (x, y, z), its Quake origin at its foot. */
int platrevamp_qbox_draw(int id, float x, float y, float z)
{
    QBox *bx;
    int i, j;

    if (!platrevamp_qbox_ready(id))
        return 0;
    bx = &s_box[id];
    if (s_polys + bx->numfaces > POLY_BUDGET)
        return 0;
    s_polys += bx->numfaces;

    G3_PushMtx();
    G3_Translate(fx(x), fx(y), fx(z));
    /* Quake x east, y north, z up, into this world's x east, z south. */
    G3_Scale(fx(32.0f * PLATREVAMP_Q), fx(32.0f * PLATREVAMP_Q), fx(32.0f * PLATREVAMP_Q));
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, 0, 31, 0);
    for (i = 0; i < bx->numfaces; i++) {
        int ti = bx->face[i].tex;
        QTex *tex = NULL;
        int g = (int)(bx->face[i].shade * 31.0f);

        if (ti >= 0 && ti < bx->numtex && bx->tex[ti].pix != NULL) {
            if (!bx->tex[ti].texTried) {
                bx->tex[ti].texTried = 1;
                make_texture(&bx->tex[ti].tex, bx->tex[ti].pix, bx->tex[ti].w, bx->tex[ti].h,
                             pow2_fit(bx->tex[ti].w, 32), pow2_fit(bx->tex[ti].h, 32), 0);
            }
            if (bx->tex[ti].tex.ok)
                tex = &bx->tex[ti].tex;
        }
        if (tex != NULL) {
            tex_bind(tex, 1);
            G3_Color(GX_RGB(g, g, g));
        } else {
            GXRgb c = (ti >= 0 && ti < bx->numtex) ? bx->tex[ti].avg : GX_RGB(20, 20, 20);

            tex_unbind();
            G3_Color(GX_RGB((c & 31) * g / 31, ((c >> 5) & 31) * g / 31, ((c >> 10) & 31) * g / 31));
        }
        G3_Begin(GX_BEGIN_TRIANGLES);
        for (j = 1; j + 1 < bx->face[i].nv; j++) {
            int idx[3] = { 0, j, j + 1 }, c;

            for (c = 0; c < 3; c++) {
                const float *v = bx->face[i].v[idx[c]];
                const float *st = bx->face[i].st[idx[c]];

                if (tex != NULL)
                    G3_TexCoord(fx(st[0] * tex->w / bx->tex[ti].w), fx(st[1] * tex->h / bx->tex[ti].h));
                G3_Vtx(v16((v[0] - bx->center[0]) / 32.0f), v16((v[2] - bx->center[2]) / 32.0f),
                       v16(-(v[1] - bx->center[1]) / 32.0f));
            }
        }
        G3_End();
    }
    tex_unbind();
    G3_PopMtx(1);
    return 1;
}

/* ---- the status bar's pictures ---------------------------------------------------- */

static const char *const PIC_NAMES[QP_COUNT] = {
    [QP_NUM_0] = "num_0", [QP_NUM_0 + 1] = "num_1", [QP_NUM_0 + 2] = "num_2",
    [QP_NUM_0 + 3] = "num_3", [QP_NUM_0 + 4] = "num_4", [QP_NUM_0 + 5] = "num_5",
    [QP_NUM_0 + 6] = "num_6", [QP_NUM_0 + 7] = "num_7", [QP_NUM_0 + 8] = "num_8",
    [QP_NUM_0 + 9] = "num_9",
    [QP_ANUM_0] = "anum_0", [QP_ANUM_0 + 1] = "anum_1", [QP_ANUM_0 + 2] = "anum_2",
    [QP_ANUM_0 + 3] = "anum_3", [QP_ANUM_0 + 4] = "anum_4", [QP_ANUM_0 + 5] = "anum_5",
    [QP_ANUM_0 + 6] = "anum_6", [QP_ANUM_0 + 7] = "anum_7", [QP_ANUM_0 + 8] = "anum_8",
    [QP_ANUM_0 + 9] = "anum_9",
    [QP_SBAR] = "sbar",
    [QP_IBAR] = "ibar",
    [QP_FACE1] = "face1", [QP_FACE1 + 1] = "face2", [QP_FACE1 + 2] = "face3",
    [QP_FACE1 + 3] = "face4", [QP_FACE1 + 4] = "face5",
    [QP_FACE_P1] = "face_p1", [QP_FACE_P1 + 1] = "face_p2", [QP_FACE_P1 + 2] = "face_p3",
    [QP_FACE_P1 + 3] = "face_p4", [QP_FACE_P1 + 4] = "face_p5",
    [QP_SB_SHELLS] = "sb_shells", [QP_SB_NAILS] = "sb_nails",
    [QP_SB_ROCKET] = "sb_rocket", [QP_SB_CELLS] = "sb_cells",
    [QP_SB_ARMOR1] = "sb_armor1", [QP_SB_ARMOR1 + 1] = "sb_armor2", [QP_SB_ARMOR1 + 2] = "sb_armor3",
    [QP_INV_SHOTGUN] = "inv_shotgun", [QP_INV_SHOTGUN + 1] = "inv_sshotgun",
    [QP_INV_SHOTGUN + 2] = "inv_nailgun", [QP_INV_SHOTGUN + 3] = "inv_snailgun",
    [QP_INV_SHOTGUN + 4] = "inv_rlaunch", [QP_INV_SHOTGUN + 5] = "inv_srlaunch",
    [QP_INV_SHOTGUN + 6] = "inv_lightng",
    [QP_INV2_SHOTGUN] = "inv2_shotgun", [QP_INV2_SHOTGUN + 1] = "inv2_sshotgun",
    [QP_INV2_SHOTGUN + 2] = "inv2_nailgun", [QP_INV2_SHOTGUN + 3] = "inv2_snailgun",
    [QP_INV2_SHOTGUN + 4] = "inv2_rlaunch", [QP_INV2_SHOTGUN + 5] = "inv2_srlaunch",
    [QP_INV2_SHOTGUN + 6] = "inv2_lightng",
};

typedef struct {
    int tried, ok, w, h;
    QTex tex;
} QPic;

static QPic s_pic[QP_COUNT];
static int s_picLayer;      /* each picture a step nearer than the last */
static uint8_t *s_wad;
static uint32_t s_wadLen;
static int s_wadTried;

static int name_eq(const char *a, const char *b)
{
    for (; *a && *b; a++, b++) {
        char x = *a >= 'A' && *a <= 'Z' ? (char)(*a + 32) : *a;
        char y = *b >= 'A' && *b <= 'Z' ? (char)(*b + 32) : *b;

        if (x != y)
            return 0;
    }
    return *a == *b;
}

/* W_GetLumpName: a qpic out of gfx.wad. */
static int pic_load(int id)
{
    QPic *p = &s_pic[id];
    int nl, io, i;

    p->tried = 1;
    if (!s_wadTried) {
        s_wadTried = 1;
        load_palette();
        s_wad = platrevamp_pak_load("gfx.wad", &s_wadLen);
    }
    if (s_wad == NULL || s_wadLen < 12 || memcmp(s_wad, "WAD2", 4) != 0 || PIC_NAMES[id] == NULL)
        return 0;
    nl = le32(s_wad + 4);
    io = le32(s_wad + 8);
    for (i = 0; i < nl; i++) {
        const uint8_t *e;
        char name[17];
        int fp, w, h;

        if ((uint32_t)(io + (i + 1) * 32) > s_wadLen)
            return 0;
        e = s_wad + io + i * 32;
        memcpy(name, e + 16, 16);
        name[16] = '\0';
        if (e[12] != 0x42 || !name_eq(name, PIC_NAMES[id]))
            continue;
        fp = le32(e);
        if (fp < 0 || (uint32_t)fp + 8 > s_wadLen)
            return 0;
        w = le32(s_wad + fp);
        h = le32(s_wad + fp + 4);
        if (w <= 0 || h <= 0 || (uint32_t)(fp + 8 + w * h) > s_wadLen)
            return 0;
        p->w = w;
        p->h = h;
        p->ok = make_texture(&p->tex, s_wad + fp + 8, w, h, pow2_fit(w, 256), pow2_fit(h, 32), 1);
        return p->ok;
    }
    return 0;
}

int platrevamp_qpic_ready(int id)
{
    if (id < 0 || id >= QP_COUNT)
        return 0;
    if (!s_pic[id].tried)
        pic_load(id);
    return s_pic[id].ok;
}

/* Sbar_DrawPic: a picture at Quake's own 320x200 position, its own size. */
void platrevamp_qpic_draw(int id, int x, int y)
{
    QPic *p;
    float x0, x1, y0, y1;
    fx16 z;

    if (!platrevamp_qpic_ready(id))
        return;
    p = &s_pic[id];
    x0 = x / 160.0f - 1.0f;
    x1 = (x + p->w) / 160.0f - 1.0f;
    y0 = 1.0f - (y + p->h) / 100.0f;
    y1 = 1.0f - y / 100.0f;
    z = (fx16)(-4072 - (s_picLayer < 20 ? s_picLayer : 20));
    s_picLayer++;
    tex_bind(&p->tex, 0);
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, 0, 31, 0);
    G3_Begin(GX_BEGIN_QUADS);
    G3_Color(GX_RGB(31, 31, 31));
    G3_TexCoord(0, fx((float)p->tex.h));
    G3_Vtx(v16(x0), v16(y0), z);
    G3_TexCoord(fx((float)p->tex.w), fx((float)p->tex.h));
    G3_Vtx(v16(x1), v16(y0), z);
    G3_TexCoord(fx((float)p->tex.w), 0);
    G3_Vtx(v16(x1), v16(y1), z);
    G3_TexCoord(0, 0);
    G3_Vtx(v16(x0), v16(y1), z);
    G3_End();
    tex_unbind();
}

/* ---- the console font ----------------------------------------------------------- */

/* gfx.wad's CONCHARS: a raw 128x128 sheet of sixteen by sixteen 8x8 glyphs,
 * index 0 clear (Draw_Character). */
static QTex s_chars;
static int s_charsTried;

static int chars_ready(void)
{
    int nl, io, i;

    if (s_charsTried)
        return s_chars.ok;
    s_charsTried = 1;
    if (!s_wadTried) {
        s_wadTried = 1;
        load_palette();
        s_wad = platrevamp_pak_load("gfx.wad", &s_wadLen);
    }
    if (s_wad == NULL || s_wadLen < 12 || memcmp(s_wad, "WAD2", 4) != 0)
        return 0;
    nl = le32(s_wad + 4);
    io = le32(s_wad + 8);
    for (i = 0; i < nl; i++) {
        const uint8_t *e;
        char name[17];
        int fp;

        if ((uint32_t)(io + (i + 1) * 32) > s_wadLen)
            return 0;
        e = s_wad + io + i * 32;
        memcpy(name, e + 16, 16);
        name[16] = '\0';
        if (!name_eq(name, "conchars"))
            continue;
        fp = le32(e);
        if (fp < 0 || (uint32_t)fp + 128 * 128 > s_wadLen)
            return 0;
        return make_texture(&s_chars, s_wad + fp, 128, 128, 128, 128, 2);
    }
    return 0;
}

/* Draw_String at Quake's 320x200: eight pixels a glyph. */
void platrevamp_qchars_draw(const char *text, int x, int y)
{
    fx16 z;

    if (text == NULL || !chars_ready())
        return;
    z = (fx16)(-4072 - (s_picLayer < 20 ? s_picLayer : 20));
    s_picLayer++;
    tex_bind(&s_chars, 0);
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, 0, 31, 0);
    G3_Begin(GX_BEGIN_QUADS);
    G3_Color(GX_RGB(31, 31, 31));
    for (; *text; text++, x += 8) {
        int c = (unsigned char)*text, sx = (c & 15) * 8, sy = (c >> 4) * 8;
        float x0 = x / 160.0f - 1.0f, x1 = (x + 8) / 160.0f - 1.0f;
        float y0 = 1.0f - (y + 8) / 100.0f, y1 = 1.0f - y / 100.0f;

        if (c == ' ')
            continue;
        G3_TexCoord(fx((float)sx), fx((float)(sy + 8)));
        G3_Vtx(v16(x0), v16(y0), z);
        G3_TexCoord(fx((float)(sx + 8)), fx((float)(sy + 8)));
        G3_Vtx(v16(x1), v16(y0), z);
        G3_TexCoord(fx((float)(sx + 8)), fx((float)sy));
        G3_Vtx(v16(x1), v16(y1), z);
        G3_TexCoord(fx((float)sx), fx((float)sy));
        G3_Vtx(v16(x0), v16(y1), z);
    }
    G3_End();
    tex_unbind();
}

/* Sbar_DrawCharacter's glyphs by number, for the inventory's small counts:
 * 18 + digit is the gold digit row. */
void platrevamp_qchars_glyph(int glyph, int x, int y)
{
    char one[2] = { (char)glyph, 0 };

    platrevamp_qchars_draw(one, x, y);
}

/* ---- the frame, and letting go ------------------------------------------------- */

void platrevamp_qassets_frame(void)
{
    s_polys = 0;
    s_picLayer = 0;
}

int platrevamp_qassets_available(void)
{
    return platrevamp_pak_available();
}

/* The field is going: its VRAM managers are about to be torn down, so every
 * key is handed back now and every texture is made again next time. The
 * parsed files stay; they are host memory. */
void platrevamp_qassets_release(void)
{
    int i, k;

    for (i = 0; i < QM_COUNT; i++) {
        for (k = 0; k < MAX_SKINS; k++) {
            free_texture(&s_mdl[i].skin[k]);
            s_mdl[i].skinTried[k] = 0;
        }
    }
    for (k = 0; k < MAX_SPR_FRAMES; k++) {
        free_texture(&s_explod.f[k].tex);
        s_explod.f[k].texTried = 0;
    }
    for (i = 0; i < QB_COUNT; i++) {
        for (k = 0; k < MAX_BOX_TEX; k++) {
            free_texture(&s_box[i].tex[k].tex);
            s_box[i].tex[k].texTried = 0;
        }
    }
    free_texture(&s_chars);
    s_charsTried = 0;
    for (i = 0; i < QP_COUNT; i++) {
        free_texture(&s_pic[i].tex);
        s_pic[i].tried = 0;
        s_pic[i].ok = 0;
    }
    if (s_palUp > 0) {
        NNS_GfdFreePlttVram(s_palKey[0]);
        NNS_GfdFreePlttVram(s_palKey[1]);
    }
    s_palUp = 0;
    s_vramUsed = 0;
    s_vramFailed = 0;
}
