/*
 * platrevamp_fps_gfx.c -- untextured polygons for the development mods, drawn
 * straight into the field's own 3D frame.
 *
 * Everything the Quake mode shows that the cartridge has no model for -- an
 * item, a rocket, a spark, the weapon in hand, the status bar -- is a handful
 * of flat-coloured boxes and quads sent as immediate geometry commands, the
 * way the Hall of Fame's spotlights are (src/cutscenes/hall_of_fame.c). They
 * go through the same geometry engine as the map, so they are lit by nothing,
 * fogged by nothing, depth-tested against the world, and counted against the
 * same 2048-polygon frame; a quad is one polygon, which is why every shape
 * here is made of quads.
 *
 * Three spaces, each with a begin and an end:
 *
 *   world   field units, after the field's own NNS_G3dGlbFlush has loaded the
 *           camera: the position matrix is the view.
 *   view    the camera's own axes (x right, y up, -z ahead), for a weapon held
 *           in front of the eye.
 *   screen  the projection set to identity, so x and y are -1..1 across the
 *           upper screen; for the status bar and the colour shifts.
 *
 * Vertices are fx16, which holds -8..8, so every shape is drawn as a unit
 * shape under a translate and a scale.
 */

#include <math.h>

#include <nitro.h>
#include <nnsys.h>

#include "platrevamp_fps.h"

static int s_polyId;

static fx32 fx(float v)
{
    return (fx32)(v * (float)FX32_ONE);
}

static fx16 v16(float v)
{
    if (v > 7.99f)
        v = 7.99f;
    if (v < -7.99f)
        v = -7.99f;
    return (fx16)(v * 4096.0f);
}

static void untextured(void)
{
    G3_TexImageParam(GX_TEXFMT_NONE, GX_TEXGEN_NONE, GX_TEXSIZE_S8, GX_TEXSIZE_T8,
                     GX_TEXREPEAT_NONE, GX_TEXFLIP_NONE, GX_TEXPLTTCOLOR0_USE, 0);
}

/* Translucent polygons that share an id do not draw over one another, so each
 * translucent shape takes its own. Opaque ones keep 0, which the field's
 * edge marking leaves alone. */
static void attr(int alpha)
{
    int id = 0;

    if (alpha < 31) {
        id = 40 + (s_polyId++ % 20);
    }
    if (alpha < 1)
        alpha = 1;
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, id,
                   alpha, 0);
}

static GXRgb darken(GXRgb c, int num, int den)
{
    int r = (c & 31) * num / den;
    int g = ((c >> 5) & 31) * num / den;
    int b = ((c >> 10) & 31) * num / den;

    return (GXRgb)GX_RGB(r, g, b);
}

void platrevamp_gfx_begin_world(void)
{
    /* The flush loads the camera times the global base transform, and the
     * field's Easy3D leaves that base at whatever it drew last -- the last
     * person's billboard, its place and its scale. Cleared first, or every
     * shape here lands where that person stands; Easy3D sets all three
     * again on its next draw. */
    static const VecFx32 zero = { 0, 0, 0 };
    static const VecFx32 one = { FX32_ONE, FX32_ONE, FX32_ONE };
    MtxFx33 identity;

    MTX_Identity33(&identity);
    NNS_G3dGlbSetBaseTrans(&zero);
    NNS_G3dGlbSetBaseRot(&identity);
    NNS_G3dGlbSetBaseScale(&one);
    NNS_G3dGlbFlush();
    NNS_G3dGeFlushBuffer();
    G3_MtxMode(GX_MTXMODE_POSITION_VECTOR);
    G3_PushMtx();
    untextured();
    s_polyId = 0;
}

void platrevamp_gfx_end_world(void)
{
    G3_MtxMode(GX_MTXMODE_POSITION_VECTOR);
    G3_PopMtx(1);
}

/* A unit cube, centred, top colour on +y. */
static void unit_cube(GXRgb top, GXRgb side, int alpha)
{
    GXRgb low = darken(side, 2, 3);

    attr(alpha);
    G3_Begin(GX_BEGIN_QUADS);
    G3_Color(top);
    G3_Vtx(-2048, 2048, -2048);
    G3_Vtx(-2048, 2048, 2048);
    G3_Vtx(2048, 2048, 2048);
    G3_Vtx(2048, 2048, -2048);
    G3_Color(low);
    G3_Vtx(-2048, -2048, -2048);
    G3_Vtx(2048, -2048, -2048);
    G3_Vtx(2048, -2048, 2048);
    G3_Vtx(-2048, -2048, 2048);
    G3_Color(side);
    G3_Vtx(-2048, -2048, 2048);
    G3_Vtx(2048, -2048, 2048);
    G3_Vtx(2048, 2048, 2048);
    G3_Vtx(-2048, 2048, 2048);
    G3_Vtx(-2048, -2048, -2048);
    G3_Vtx(-2048, 2048, -2048);
    G3_Vtx(2048, 2048, -2048);
    G3_Vtx(2048, -2048, -2048);
    G3_Color(darken(side, 5, 6));
    G3_Vtx(2048, -2048, -2048);
    G3_Vtx(2048, 2048, -2048);
    G3_Vtx(2048, 2048, 2048);
    G3_Vtx(2048, -2048, 2048);
    G3_Vtx(-2048, -2048, -2048);
    G3_Vtx(-2048, -2048, 2048);
    G3_Vtx(-2048, 2048, 2048);
    G3_Vtx(-2048, 2048, -2048);
    G3_End();
}

void platrevamp_gfx_box(float x, float y, float z, float sx, float sy, float sz,
                     float yaw, GXRgb top, GXRgb side, int alpha)
{
    G3_PushMtx();
    G3_Translate(fx(x), fx(y), fx(z));
    if (yaw != 0.0f)
        G3_RotY(fx(sinf(yaw)), fx(cosf(yaw)));
    G3_Scale(fx(sx), fx(sy), fx(sz));
    unit_cube(top, side, alpha);
    G3_PopMtx(1);
}

/* A diamond standing on its point: the shape every pickup spins as. `r` is
 * the half-width and `h` the half-height. */
void platrevamp_gfx_octa(float x, float y, float z, float r, float h, float yaw,
                      GXRgb a, GXRgb b, int alpha)
{
    static const s8 ring[5][2] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 }, { 1, 0 } };
    int i;

    G3_PushMtx();
    G3_Translate(fx(x), fx(y), fx(z));
    G3_RotY(fx(sinf(yaw)), fx(cosf(yaw)));
    G3_Scale(fx(r), fx(h), fx(r));
    attr(alpha);
    G3_Begin(GX_BEGIN_TRIANGLES);
    for (i = 0; i < 4; i++) {
        G3_Color((i & 1) ? a : b);
        G3_Vtx(0, 4096, 0);
        G3_Vtx(ring[i][0] * 4096, 0, ring[i][1] * 4096);
        G3_Vtx(ring[i + 1][0] * 4096, 0, ring[i + 1][1] * 4096);
        G3_Color((i & 1) ? darken(b, 2, 3) : darken(a, 2, 3));
        G3_Vtx(0, -4096, 0);
        G3_Vtx(ring[i + 1][0] * 4096, 0, ring[i + 1][1] * 4096);
        G3_Vtx(ring[i][0] * 4096, 0, ring[i][1] * 4096);
    }
    G3_End();
    G3_PopMtx(1);
}

/* One flat triangle in world space, its corners within 2048 of each other. */
void platrevamp_gfx_tri(float x0, float y0, float z0, float x1, float y1, float z1,
                     float x2, float y2, float z2, GXRgb c, int alpha)
{
    G3_PushMtx();
    G3_Translate(fx(x0), fx(y0), fx(z0));
    G3_Scale(fx(256.0f), fx(256.0f), fx(256.0f));
    attr(alpha);
    G3_Begin(GX_BEGIN_TRIANGLES);
    G3_Color(c);
    G3_Vtx(0, 0, 0);
    G3_Vtx(v16((x1 - x0) / 256.0f), v16((y1 - y0) / 256.0f), v16((z1 - z0) / 256.0f));
    G3_Vtx(v16((x2 - x0) / 256.0f), v16((y2 - y0) / 256.0f), v16((z2 - z0) / 256.0f));
    G3_End();
    G3_PopMtx(1);
}

/* A square turned to face a camera looking along `camYaw`. */
void platrevamp_gfx_sprite(float x, float y, float z, float r, float camYaw,
                        GXRgb c, int alpha)
{
    float rx = cosf(camYaw), rz = sinf(camYaw);

    G3_PushMtx();
    G3_Translate(fx(x), fx(y), fx(z));
    G3_Scale(fx(r), fx(r), fx(r));
    attr(alpha);
    G3_Begin(GX_BEGIN_QUADS);
    G3_Color(c);
    G3_Vtx(v16(-rx), v16(-1), v16(-rz));
    G3_Vtx(v16(rx), v16(-1), v16(rz));
    G3_Vtx(v16(rx), v16(1), v16(rz));
    G3_Vtx(v16(-rx), v16(1), v16(-rz));
    G3_End();
    G3_PopMtx(1);
}

/* A flat ribbon from a to b, `w` wide, turned toward the camera: the
 * thunderbolt, and a tracer. */
void platrevamp_gfx_beam(const fvec3 *a, const fvec3 *b, float w, float camYaw,
                      GXRgb c, int alpha)
{
    float dx = b->x - a->x, dy = b->y - a->y, dz = b->z - a->z;
    float len = sqrtf(dx * dx + dy * dy + dz * dz);
    float s, sx, sy, sz;

    if (len < 0.01f)
        return;
    /* Across the beam and across the view: the beam's own direction crossed
     * with the camera's look. */
    {
        float fx_ = sinf(camYaw), fz_ = -cosf(camYaw);
        float cx = dy * fz_ - 0.0f * dz;
        float cy = dz * fx_ - dx * fz_;
        float cz = 0.0f * dx - dy * fx_;
        float cl = sqrtf(cx * cx + cy * cy + cz * cz);

        if (cl < 0.001f) {
            cx = cosf(camYaw);
            cy = 0;
            cz = sinf(camYaw);
            cl = 1;
        }
        sx = cx / cl * w * 0.5f;
        sy = cy / cl * w * 0.5f;
        sz = cz / cl * w * 0.5f;
    }
    s = len > w ? len : w;

    G3_PushMtx();
    G3_Translate(fx(a->x), fx(a->y), fx(a->z));
    G3_Scale(fx(s), fx(s), fx(s));
    attr(alpha);
    G3_Begin(GX_BEGIN_QUADS);
    G3_Color(c);
    G3_Vtx(v16(-sx / s), v16(-sy / s), v16(-sz / s));
    G3_Vtx(v16(sx / s), v16(sy / s), v16(sz / s));
    G3_Vtx(v16((dx + sx) / s), v16((dy + sy) / s), v16((dz + sz) / s));
    G3_Vtx(v16((dx - sx) / s), v16((dy - sy) / s), v16((dz - sz) / s));
    G3_End();
    G3_PopMtx(1);
}

void platrevamp_gfx_begin_view(void)
{
    NNS_G3dGeFlushBuffer();
    G3_MtxMode(GX_MTXMODE_POSITION_VECTOR);
    G3_PushMtx();
    G3_Identity();
    untextured();
}

void platrevamp_gfx_end_view(void)
{
    G3_MtxMode(GX_MTXMODE_POSITION_VECTOR);
    G3_PopMtx(1);
}

void platrevamp_gfx_vbox(float x, float y, float z, float sx, float sy, float sz,
                      GXRgb top, GXRgb side, int alpha)
{
    platrevamp_gfx_box(x, y, z, sx, sy, sz, 0.0f, top, side, alpha);
}

void platrevamp_gfx_begin_screen(void)
{
    NNS_G3dGeFlushBuffer();
    G3_MtxMode(GX_MTXMODE_PROJECTION);
    G3_Identity();
    G3_MtxMode(GX_MTXMODE_POSITION_VECTOR);
    G3_PushMtx();
    G3_Identity();
    untextured();
}

/* The projection goes back to the one the field set, from the copy the
 * NitroSystem keeps of it, so whatever the field draws after this frame's
 * hook is drawn as it would have been. */
void platrevamp_gfx_end_screen(void)
{
    G3_MtxMode(GX_MTXMODE_POSITION_VECTOR);
    G3_PopMtx(1);
    G3_MtxMode(GX_MTXMODE_PROJECTION);
    G3_LoadMtx44(NNS_G3dGlbGetProjectionMtx());
    G3_MtxMode(GX_MTXMODE_POSITION_VECTOR);
}

/* Screen space sits just behind the near plane, in front of anything the
 * world can put there. */
#define SCREEN_Z (-4070)

void platrevamp_gfx_rect(float x0, float y0, float x1, float y1, GXRgb c, int alpha)
{
    attr(alpha);
    G3_Begin(GX_BEGIN_QUADS);
    G3_Color(c);
    G3_Vtx(v16(x0), v16(y0), SCREEN_Z);
    G3_Vtx(v16(x1), v16(y0), SCREEN_Z);
    G3_Vtx(v16(x1), v16(y1), SCREEN_Z);
    G3_Vtx(v16(x0), v16(y1), SCREEN_Z);
    G3_End();
}

/* The sky: a gradient laid at the far end of the depth range, so it shows
 * only where the world drew nothing. The field never looks up far enough to
 * need one; a level does. */
void platrevamp_gfx_sky(GXRgb top, GXRgb horizon, float horizonY)
{
    if (horizonY > 0.98f)
        horizonY = 0.98f;
    if (horizonY < -1.0f)
        horizonY = -1.0f;
    attr(31);
    G3_Begin(GX_BEGIN_QUADS);
    /* Zenith to horizon above the horizon line, the horizon's haze below. */
    G3_Color(horizon);
    G3_Vtx(-4096, v16(horizonY), 4090);
    G3_Vtx(4096, v16(horizonY), 4090);
    G3_Color(top);
    G3_Vtx(4096, 4096, 4090);
    G3_Vtx(-4096, 4096, 4090);
    G3_Color(horizon);
    G3_Vtx(-4096, -4096, 4090);
    G3_Vtx(4096, -4096, 4090);
    G3_Vtx(4096, v16(horizonY), 4090);
    G3_Vtx(-4096, v16(horizonY), 4090);
    G3_End();
}

/* Seven segments, a..g, as Quake's own status bar numbers are big block
 * digits: a top, b top-right, c bottom-right, d bottom, e bottom-left,
 * f top-left, g middle. */
static const u8 SEGMENTS[10] = {
    0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F,
};

static void digit(float x, float y, float h, int d, GXRgb c)
{
    float w = h * 0.42f, t = h * 0.13f, m = y + h * 0.5f;
    u8 s = SEGMENTS[d % 10];

    if (s & 0x01)
        platrevamp_gfx_rect(x, y + h - t, x + w, y + h, c, 31);
    if (s & 0x02)
        platrevamp_gfx_rect(x + w - t * 0.75f, m, x + w, y + h, c, 31);
    if (s & 0x04)
        platrevamp_gfx_rect(x + w - t * 0.75f, y, x + w, m, c, 31);
    if (s & 0x08)
        platrevamp_gfx_rect(x, y, x + w, y + t, c, 31);
    if (s & 0x10)
        platrevamp_gfx_rect(x, y, x + t * 0.75f, m, c, 31);
    if (s & 0x20)
        platrevamp_gfx_rect(x, m, x + t * 0.75f, y + h, c, 31);
    if (s & 0x40)
        platrevamp_gfx_rect(x, m - t * 0.5f, x + w, m + t * 0.5f, c, 31);
}

/* `value` right-aligned in `digits` cells starting at x, the bottom at y. */
void platrevamp_gfx_number(float x, float y, float h, int value, int digits, GXRgb c)
{
    float step = h * 0.55f;
    int i;

    if (value < 0)
        value = 0;
    for (i = digits - 1; i >= 0; i--) {
        digit(x + step * i, y, h, value % 10, c);
        value /= 10;
        if (value == 0)
            break;
    }
}
