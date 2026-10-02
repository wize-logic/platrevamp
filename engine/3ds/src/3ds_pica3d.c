/*
 * 3ds/src/3ds_pica3d.c -- see 3ds_pica3d.h. 11.9(b2).
 *
 * THE COORDINATE CONVENTIONS, ONCE, BECAUSE EVERY BUG IN A FILE LIKE THIS IS
 * ONE OF THEM.
 *
 *   DS screen space   x right, y DOWN, (0,0) the top-left pixel of a 256x192
 *                     picture. FinalPosition is an integer pixel index.
 *   PICA clip space   x right, y UP, the visible volume -w <= x,y <= w and
 *                     -w <= z <= 0, which is the range citro3d's depth map is
 *                     set up for.
 *
 * So y is flipped here and nowhere else. The 3D layer's texture is sampled
 * with its own v flip already (11.7's layer3d_quad), so flipping again would
 * put the picture back upside down -- the two are not the same flip and it is
 * worth saying which is which: this one turns a DS y into a PICA y, and that
 * one turns a memory row into a texture coordinate.
 *
 * DEPTH GOES OUT NEGATIVE. -1 is the near plane and 0 the far one, so a
 * smaller DS depth -- nearer -- has to become a more negative PICA z for the
 * usual GPU_LESS test to mean the same thing. That is one subtraction, and it
 * is the reason the W-buffer case comes out needing GPU_GREATER rather than
 * two subtractions cancelling.
 */

#include "3ds_pica3d.h"

#include <stdio.h>
#include <string.h>
#include <math.h>

#include "../../pc/include/pc_gpu3d.h"

/* The DS's depth field, and its reciprocal's scale. FinalZ is 24 bits in both
 * modes: a Z-buffer polygon carries the normalized device z scaled to it, and
 * a W-buffer polygon carries the renormalized W. */
#define DS_DEPTH_MAX 16777215.0

/*
 * WHERE EACH MACHINE ASKS THE POLYGON WHAT COLOUR IT IS, AND THEY ARE HALF A
 * PIXEL APART.
 *
 * pc_gpu3d_soft.c evaluates a span at INTEGER x and y: interp_set_x(&interpX,
 * x) with x an int, and render_scanline(y) likewise, so the point the DS asks
 * about for pixel (x, y) is the corner (x, y). A PICA asks about the pixel's
 * CENTRE, (x + 0.5, y + 0.5), because that is what a rasterizer does. Feeding
 * the DS's own vertex positions therefore samples every attribute half a pixel
 * down and to the right of where the DS sampled it.
 *
 * Moving the geometry by +0.5 puts the two grids back on top of each other: a
 * point that was at q draws at q + 0.5, so the fragment for pixel (x, y) --
 * whose centre is (x + 0.5, y + 0.5) -- carries the attribute the polygon had
 * at (x, y), which is the DS's own sample. Coverage lands the same way round.
 *
 * IT IS NOT EXACTLY A HALF, AND THE REASON IS THAT EVERY DS VERTEX IS AN
 * INTEGER. At exactly 0.5 every polygon edge lands exactly on a pixel centre,
 * which is a tie for both fill rules -- and the two machines break it the
 * other way from each other: the floor's bottom row drew on the PICA and not
 * on the DS, a full 160-pixel row every frame. A thirty-second of a pixel of
 * margin removes every tie and costs a thirty-second of a pixel of sampling.
 *
 * Swept over the new-game replay with the pixel diff, as a share of layer
 * pixels differing by more than one six-bit step: 0 -> 8.89%, 0.25 -> 5.56%,
 * 0.375 -> 4.37%, 0.4375 -> 3.61%, 15/32 -> 3.31%, 31/64 -> 3.30%, and back up
 * to 6.73% at exactly 0.5. Flat either side of 15/32, so that is the value and
 * the jump at the end is the tie.
 *
 * It is a variable rather than a literal in the transform because it is the
 * kind of claim that wants to be turned off from the SD card and diffed, and
 * because pica3d_project() has to take it back off for the round trip the
 * self-test asserts.
 */
/*
 * 11.16 DERIVED IT, AND THE ANSWER IS ONE SIXTEENTH LESS. The sweep above was
 * on Azahar's GL renderer, which rasterizes in float; the software renderer
 * and (by its model) the console rasterize in 12.4, and round(x * 16 + 7.5)
 * is 16x + 8 for every integer x -- so 15/32 is exactly the tie the sweep
 * measured at 0.5 and blamed on 0.5 alone, on every edge of every polygon.
 * 7/16 is the largest sixteenth that is not one. See the header's note on
 * the two offsets, and 11.16's write-up for why there is no single right
 * number: coverage wants none, the attribute sample wants a half.
 */
/* 11.19: the geometry at the coverage offset, the attributes moved by
 * 3ds_pica3d_gpu.c's default `attr`. 7/16 is what `noattr` wants back. */
static double sSampleOffset = PICA3D_OFFSET_COVERAGE;

/* ------------------------------------------------------------------ */
/* The modulate encoding (11.15)                                       */
/* ------------------------------------------------------------------ */

static int sEnc = P3D_ENC_FIT;

void pica3d_set_encoding(int enc)
{
    sEnc = enc == P3D_ENC_E8 ? P3D_ENC_E8 : P3D_ENC_FIT;
}

int pica3d_encoding(void)
{
    return sEnc;
}

const char *pica3d_encoding_name(int enc)
{
    return enc == P3D_ENC_E8 ? "e8" : "fit";
}

/* Six bits to eight the way a DS surface does it, and (int)(x + 0.5) is the
 * rounding the tabulation was pinned with. */
static unsigned widen6(unsigned c6)
{
    return (c6 << 2) | (c6 >> 4);
}

/* INTEGERS ONLY. The ramps were fitted as 4.005 t + 2.5 and 4.06 v + 3.5 and
 * rounded half up; written as (4005 t + 3000) / 1000 and (406 v + 400) / 100
 * they are the same bytes on every host, and the self-test that pins them
 * cannot disagree between the build machine and the console over a double. */
static uint8_t clamp_byte(unsigned v)
{
    return (uint8_t)(v > 255u ? 255u : v);
}

uint8_t pica3d_texel_byte(int enc, unsigned c5)
{
    /* render_pixel()'s own widening: doubled, and + 1 when that is not 0. */
    unsigned t6 = (c5 << 1) & 0x3Eu;

    if (t6) {
        t6++;
    }
    if (enc == P3D_ENC_E8) {
        return (uint8_t)widen6(t6);
    }
    return clamp_byte((4005u * t6 + 3000u) / 1000u);
}

uint8_t pica3d_vertex_byte(int enc, unsigned c6, int textured)
{
    c6 &= 0x3Fu;
    if (enc == P3D_ENC_E8) {
        /* v / 63 as a float, quantized by the rasterizer -- 11.9's ramp,
         * kept exactly so `mod=e8` is that picture. */
        return clamp_byte((510u * c6 + 63u) / 126u);
    }
    if (!textured) {
        return (uint8_t)widen6(c6);
    }
    return clamp_byte((406u * c6 + 400u) / 100u);
}

int pica3d_tev_bias(int enc)
{
    return enc == P3D_ENC_E8 ? 0 : 2;
}

void pica3d_modulate_residual(int enc, unsigned long hist[6], int *worst,
                              unsigned long *sum)
{
    unsigned t5, v6;
    int i;

    for (i = 0; i < 6; i++) {
        hist[i] = 0ul;
    }
    *worst = 0;
    *sum = 0ul;
    for (t5 = 0; t5 < 32u; t5++) {
        unsigned t6 = (t5 << 1) & 0x3Eu;
        unsigned T = pica3d_texel_byte(enc, t5);

        if (t6) {
            t6++;
        }
        for (v6 = 0; v6 < 64u; v6++) {
            unsigned C = pica3d_vertex_byte(enc, v6, 1);
            /* hwtests' console formula, then the second stage's subtract. */
            int pica = (int)((T * C + 127u) / 255u) - pica3d_tev_bias(enc);
            int ds = (int)widen6(((t6 + 1u) * (v6 + 1u) - 1u) >> 6);
            int gap;

            if (pica < 0) {
                pica = 0;
            }
            gap = pica > ds ? pica - ds : ds - pica;
            hist[gap > 5 ? 5 : gap]++;
            if (gap > *worst) {
                *worst = gap;
            }
            *sum += (unsigned long)gap;
        }
    }
}

void pica3d_set_sample_offset(double px)
{
    sSampleOffset = px;
}

/* ------------------------------------------------------------------ */
/* Azahar's rasterizer rule (11.16) -- see the header for the licence  */
/* ------------------------------------------------------------------ */

int pica3d_fix12p4(double v)
{
    /* round(), half away from zero, is the emulator's own choice; its
     * comment beside it says the rounding is what keeps triangle borders
     * clean and asks whether it is the right answer. */
    double r = v * 16.0;

    return (int)(r < 0.0 ? -floor(-r + 0.5) : floor(r + 0.5));
}

static int rule_area(int ax, int ay, int bx, int by, int cx, int cy)
{
    return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
}

/* IsRightSideOrFlatBottomEdge: the edge is line1 -> line2, `v` the opposite
 * vertex. A flat edge below the vertex, or an edge the vertex lies left of. */
static int rule_bias(int vx, int vy, int l1x, int l1y, int l2x, int l2y)
{
    if (l1y == l2y) {
        return vy < l1y;
    }
    return vx < l1x + (l2x - l1x) * (vy - l1y) / (l2y - l1y);
}

int pica3d_rule_covers(const int x[3], const int y[3], int px, int py)
{
    int x0 = x[0], y0 = y[0], x1 = x[1], y1 = y[1], x2 = x[2], y2 = y[2];
    int b0, b1, b2, w0, w1, w2;
    int sx = px * 16 + 8, sy = py * 16 + 8;     /* the pixel's centre */

    if (rule_area(x0, y0, x1, y1, x2, y2) <= 0) {
        int t;

        t = x1; x1 = x2; x2 = t;
        t = y1; y1 = y2; y2 = t;
    }
    if (rule_area(x0, y0, x1, y1, x2, y2) <= 0) {
        return 0;                               /* no area at all */
    }
    b0 = rule_bias(x0, y0, x1, y1, x2, y2) ? -1 : 0;
    b1 = rule_bias(x1, y1, x2, y2, x0, y0) ? -1 : 0;
    b2 = rule_bias(x2, y2, x0, y0, x1, y1) ? -1 : 0;
    w0 = b0 + rule_area(x1, y1, x2, y2, sx, sy);
    w1 = b1 + rule_area(x2, y2, x0, y0, sx, sy);
    w2 = b2 + rule_area(x0, y0, x1, y1, sx, sy);
    return w0 >= 0 && w1 >= 0 && w2 >= 0;
}

double pica3d_sample_offset(void)
{
    return sSampleOffset;
}

void pica3d_state_of(const PcGxPolygon *p, int textured,
                     struct pica3d_state *out)
{
    uint32_t attr = p->Attr;

    memset(out, 0, sizeof *out);

    /*
     * The image bits only, the way 11.9(b1) keys its cache: the wrap and flip
     * bits and the coordinate-transform mode change how an image is sampled
     * and not what is in it. Wrapping IS a state change on the PICA, but it
     * belongs to the texture binding rather than to the image, and a texture
     * carries its own -- so two polygons sampling one image with different
     * wrap bits are still one draw only if they also agree there. They do not
     * in general, so the wrap bits stay in the key.
     */
    out->texkey = textured ? (p->TexParam & 0x3FFFFFFFu) : 0u;
    out->texpal = textured ? p->TexPalette : 0u;

    out->shading    = (uint8_t)((attr >> 4) & 3);
    out->blend      = p->Translucent;
    out->depthEqual = (uint8_t)((attr >> 14) & 1);
    out->wbuffer    = p->WBuffer;

    /*
     * An opaque polygon always writes depth. A translucent one writes it only
     * with Attr bit 11 set, which is the DS's own rule and the reason two
     * translucent surfaces behind each other both show.
     */
    out->depthWrite = p->Translucent ? (uint8_t)((attr >> 11) & 1) : 1u;
    out->polyid     = (uint8_t)((attr >> 24) & 0x3F);
}

int pica3d_state_eq(const struct pica3d_state *a, const struct pica3d_state *b)
{
    return a->texkey == b->texkey && a->texpal == b->texpal
        && a->shading == b->shading
        && a->blend == b->blend && a->depthWrite == b->depthWrite
        && a->depthEqual == b->depthEqual && a->wbuffer == b->wbuffer
        && a->polyid == b->polyid;
}

int pica3d_depth_reversed(const PcGxPolygon *p)
{
    return p->WBuffer != 0;
}

int pica3d_depth_keeps_greater(int reversed)
{
    return !reversed;
}

uint32_t pica3d_depth_clear(int reversed)
{
    /* The far end, which is the opposite end from the test's. */
    return pica3d_depth_keeps_greater(reversed) ? 0u : 0xFFFFFFFFu;
}

/*
 * The frame's 1/W range; see the header. lo == hi means no range was set, and
 * the raw value goes out the way it did before this existed.
 */
static double sSpanLo, sSpanHi;

double pica3d_depth_raw(const PcGxPolygon *p, unsigned i)
{
    double raw;

    if (p == NULL || i >= p->NumVertices) {
        return 1.0;
    }
    if (p->WBuffer) {
        double fw = (double)p->FinalZ[i];   /* the renormalized W */

        raw = (fw > 0.0) ? (1.0 / fw) : 1.0;
    } else {
        raw = (double)p->FinalZ[i] / DS_DEPTH_MAX;
    }
    if (raw < 0.0) {
        raw = 0.0;
    }
    return (raw > 1.0) ? 1.0 : raw;
}

void pica3d_depth_span(double lo, double hi)
{
    if (hi > lo && lo >= 0.0) {
        sSpanLo = lo;
        sSpanHi = hi;
    } else {
        sSpanLo = 0.0;
        sSpanHi = 0.0;
    }
}

void pica3d_depth_span_reset(void)
{
    sSpanLo = 0.0;
    sSpanHi = 0.0;
}

/*
 * The window value the PICA would store for a vertex this transform produced,
 * following citro3d's default depth map. Only the selftest needs it -- the
 * hardware does it -- and it is what makes the rule above checkable rather
 * than asserted.
 */
double pica3d_depth_window(const struct pica3d_vertex *v)
{
    return (v->w != 0.0f) ? -((double)v->z / (double)v->w) : 0.0;
}

/*
 * ...AND THE SAME THING IN THE PICA's ARITHMETIC RATHER THAN THE HOST's.
 *
 * The hardware's vertex float is 1 sign, 7 exponent biased 63, and 16
 * significand bits [3DS Programming Manual, vertex shader reference]. A host
 * divides z by w in 53 bits and can never see a frame whose depths only
 * differ below the sixteenth, which is exactly the frame this port was
 * sending. Rounding both terms first is what makes that visible to a test.
 */
static double pica3d_round_f24(double x)
{
    double m;
    int e;

    if (x == 0.0 || x != x) {
        return x;
    }
    m = frexp(fabs(x), &e);          /* [0.5, 1) */
    m *= 2.0;
    e -= 1;                          /* [1, 2)   */
    m = floor(m * 65536.0 + 0.5) / 65536.0;
    if (m >= 2.0) {
        m *= 0.5;
        e += 1;
    }
    return (x < 0.0 ? -1.0 : 1.0) * ldexp(m, e);
}

double pica3d_window_f24(const struct pica3d_vertex *v)
{
    double z = pica3d_round_f24((double)v->z);
    double w = pica3d_round_f24((double)v->w);

    return (w != 0.0) ? -(z / w) : 0.0;
}

int pica3d_vertex(const PcGxPolygon *p, unsigned i, int surfW, int surfH,
                  unsigned texW, unsigned texH, struct pica3d_vertex *out)
{
    const PcGxVertex *v;
    double w, ndcx, ndcy, depth;

    if (p == NULL || out == NULL || i >= p->NumVertices
        || surfW <= 0 || surfH <= 0 || texW == 0 || texH == 0) {
        return -1;
    }
    v = p->Vertices[i];
    if (v == NULL) {
        return -1;
    }

    /*
     * W IS THE ONE THAT CANNOT BE ZERO. The geometry engine already refuses to
     * divide by it -- a zero-W vertex gets FinalPosition (0,0) rather than a
     * projected one -- so a polygon carrying one has a corner nailed to the
     * top-left whatever this file does. It is refused here so the caller sends
     * the frame to software instead of drawing that corner.
     */
    w = (double)p->FinalW[i];
    if (w == 0.0) {
        return -1;
    }

    /*
     * The screen pixel back to normalized device coordinates. The DS's y grows
     * downward and the PICA's grows upward, so that axis is negated -- and it
     * is negated here rather than in the projection matrix so that
     * pica3d_project() below can be a plain inverse and the test can assert
     * the round trip.
     */
    ndcx =  (2.0 * ((double)v->FinalPosition[0] + sSampleOffset)
             / (double)surfW) - 1.0;
    ndcy = -((2.0 * ((double)v->FinalPosition[1] + sSampleOffset)
              / (double)surfH) - 1.0);

    /*
     * DEPTH, AND WHICH OF THE TWO RULES APPLIES.
     *
     * Z buffer: FinalZ is already the normalized device z, scaled. Screen
     * linear on both machines, so it goes out as it is.
     *
     * W buffer: the DS interpolates W perspective-correctly and the PICA
     * cannot be asked for that -- but 1/W is screen-linear, so it is fed
     * instead and the depth test is reversed for the frame. The reciprocal is
     * scaled by the largest W the field can hold, so the result stays in
     * 0..1 and the nearest surface is the LARGEST value rather than the
     * smallest, which is what pica3d_depth_reversed() tells the caller.
     */
    depth = pica3d_depth_raw(p, i);
    /*
     * ...ACROSS THE FRAME'S OWN RANGE, because the raw value cannot survive
     * the hardware's 24-bit divide (see the header). The map is increasing in
     * both modes, so near stays on the end it was on and the frame's depth
     * test and clear value are unchanged. The window value is kept strictly
     * inside 0 and 1 so that whichever end the frame cleared to, the farthest
     * surface still passes against the rear plane.
     */
    if (sSpanHi > sSpanLo) {
        double t = (depth - sSpanLo) / (sSpanHi - sSpanLo);

        if (t < 0.0) {
            t = 0.0;
        } else if (t > 1.0) {
            t = 1.0;
        }
        depth = PICA3D_DEPTH_BASE + t * (1.0 - 2.0 * PICA3D_DEPTH_BASE);
    }

    /* -1 near, 0 far: the visible volume citro3d's depth map is set for. */
    out->x = (float)(ndcx * w);
    out->y = (float)(ndcy * w);
    out->z = (float)((depth - 1.0) * w);
    out->w = (float)w;

    /*
     * COLOUR, AND `FinalColor` IS NOT THE SIX BITS ITS NAME SUGGESTS. The
     * geometry engine writes `(c5 << 4) + 0xF` for a five-bit vertex colour
     * and 0 for zero (pc_gpu3d.c), so the field runs 0..511 and carries four
     * spare bits for the interpolator. pc_gpu3d_soft.c takes them back off at
     * the pixel -- render_pixel() is handed `vr >> 3` and modulates in six
     * bits -- so >> 3 is the scale, and dividing the raw field by 63 makes
     * every colour past c5 = 3 saturate to white.
     *
     * That is exactly what it did, and the picture said so before this comment
     * did: an untextured polygon drew as a white box where the DS drew a
     * shadow, and every lit surface drew at full brightness, because
     * modulating by a saturated white is modulating by nothing. It is the
     * largest single difference the pixel diff has found.
     *
     * The polygon's alpha rides in the vertex rather than in a uniform, which
     * is what keeps a change of alpha from being a change of state -- and this
     * game uses every value from 1 to 31, so that is the difference between
     * one draw and hundreds.
     *
     * ALPHA 0 IS NOT TRANSPARENT, IT IS WIREFRAME. render_pixel() sets the
     * alpha to 31 for it and draws the edges only. Nothing in this game does
     * that -- the survey found zero wireframe polygons in 6.8 million -- so it
     * is expressed as opaque here and the survey's counter is what would say
     * if that ever stopped being true.
     */
    {
        uint32_t alpha = (p->Attr >> 16) & 0x1F;
        /* 1, 1 is the header's word for "no texture" (11.15): the ramp then
         * has nothing to modulate and carries the DS's own value. */
        int textured = texW > 1u || texH > 1u;

        out->r = (float)pica3d_vertex_byte(sEnc, v->FinalColor[0] >> 3,
                                           textured) / 255.0f;
        out->g = (float)pica3d_vertex_byte(sEnc, v->FinalColor[1] >> 3,
                                           textured) / 255.0f;
        out->b = (float)pica3d_vertex_byte(sEnc, v->FinalColor[2] >> 3,
                                           textured) / 255.0f;
        out->a = (alpha == 0u) ? 1.0f : (float)alpha / 31.0f;
    }

    /*
     * Texture coordinates: the DS carries them in 1/16 of a texel, signed, and
     * the PICA wants a fraction of the image. Dividing by 16 and by the size
     * is the whole conversion -- the wrapping that makes a coordinate outside
     * the image mean something is the sampler's, which is why 11.9(b1) leaves
     * it out of the converted texels.
     *
     * v is NOT flipped here. The converter writes DS row 0 into texture row 0,
     * and the flip that a PICA texture needs belongs to whoever binds it.
     */
    out->u = (float)v->TexCoords[0] / (16.0f * (float)texW);
    /*
     * AND v COUNTS DOWN FROM 1, WHICH IS THE WHOLE OF THIS LINE. Memory row 0
     * of a PICA texture is v = 1.0 -- 11.2 settled that with a byte compare and
     * 11.7's layer quad already draws by it. 3ds_tex3d.c writes DS texel row 0
     * into memory row 0, so sampling with v = t / height reads every texture
     * upside down. On hardware that is not subtle and it is not obviously a v
     * flip either: it reads as "garbled", because a mirrored texture on a
     *3D model looks like corruption rather than like a reflection.
     */
    out->v = 1.0f - (float)v->TexCoords[1] / (16.0f * (float)texH);
    return 0;
}

void pica3d_project(const struct pica3d_vertex *v, int surfW, int surfH,
                    double *sx, double *sy, double *depth)
{
    double w = (double)v->w;

    if (w == 0.0) {
        w = 1.0;
    }
    /* ...less the half pixel pica3d_vertex() added, so this stays the plain
     * inverse the self-test asserts the round trip against. */
    if (sx != NULL) {
        *sx = (((double)v->x / w) + 1.0) * 0.5 * (double)surfW - sSampleOffset;
    }
    if (sy != NULL) {
        *sy = (1.0 - ((double)v->y / w)) * 0.5 * (double)surfH - sSampleOffset;
    }
    if (depth != NULL) {
        *depth = ((double)v->z / w) + 1.0;
    }
}

/* ------------------------------------------------------------------ */
/* Attributes without the geometry (11.19)                             */
/* ------------------------------------------------------------------ */

/* The plane q(s) = q0 + gx (sx - sx0) + gy (sy - sy0) through three samples,
 * as its two gradients. `det` is the caller's, twice the signed area. */
static void plane_grad(const double sx[3], const double sy[3],
                       const double q[3], double det, double *gx, double *gy)
{
    double ax = sx[1] - sx[0], ay = sy[1] - sy[0];
    double bx = sx[2] - sx[0], by = sy[2] - sy[0];
    double dq1 = q[1] - q[0], dq2 = q[2] - q[0];

    *gx = (dq1 * by - dq2 * ay) / det;
    *gy = (dq2 * ax - dq1 * bx) / det;
}

int pica3d_shift_attributes(struct pica3d_vertex v[3], int surfW, int surfH,
                            double dx, double dy)
{
    double sx[3], sy[3], invw[3], w[3];
    double q[3], gx, gy, det;
    double ninvw[3], nw[3];
    /* r g b a u v, over w, then the depth's own plane. */
    double over[6][3], nover[6][3], zndc[3], nz[3];
    int i, k;

    for (i = 0; i < 3; i++) {
        w[i] = (double)v[i].w;
        if (w[i] == 0.0) {
            return 0;
        }
        invw[i] = 1.0 / w[i];
        sx[i] = (((double)v[i].x * invw[i]) + 1.0) * 0.5 * (double)surfW;
        sy[i] = (1.0 - ((double)v[i].y * invw[i])) * 0.5 * (double)surfH;
        zndc[i] = (double)v[i].z * invw[i];
        over[0][i] = (double)v[i].r * invw[i];
        over[1][i] = (double)v[i].g * invw[i];
        over[2][i] = (double)v[i].b * invw[i];
        over[3][i] = (double)v[i].a * invw[i];
        over[4][i] = (double)v[i].u * invw[i];
        over[5][i] = (double)v[i].v * invw[i];
    }
    det = (sx[1] - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (sy[1] - sy[0]);
    if (det < 0.25 && det > -0.25) {
        return 0;                       /* a sliver: no plane to speak of */
    }

    plane_grad(sx, sy, invw, det, &gx, &gy);
    for (i = 0; i < 3; i++) {
        ninvw[i] = invw[i] + gx * dx + gy * dy;
        if (ninvw[i] <= 1e-9) {
            return 0;                   /* the shift would cross the eye */
        }
        nw[i] = 1.0 / ninvw[i];
    }
    for (k = 0; k < 6; k++) {
        for (i = 0; i < 3; i++) {
            q[i] = over[k][i];
        }
        plane_grad(sx, sy, q, det, &gx, &gy);
        for (i = 0; i < 3; i++) {
            nover[k][i] = q[i] + gx * dx + gy * dy;
        }
    }
    plane_grad(sx, sy, zndc, det, &gx, &gy);
    for (i = 0; i < 3; i++) {
        nz[i] = zndc[i] + gx * dx + gy * dy;
    }

    for (i = 0; i < 3; i++) {
        double c;

        /* The screen position stays: x/w and y/w are what the PICA divides
         * to, so both scale with the new w. */
        v[i].x = (float)(((double)v[i].x * invw[i]) * nw[i]);
        v[i].y = (float)(((double)v[i].y * invw[i]) * nw[i]);
        v[i].z = (float)(nz[i] * nw[i]);
        v[i].w = (float)nw[i];
        c = nover[0][i] * nw[i]; v[i].r = (float)(c < 0.0 ? 0.0 : c > 1.0 ? 1.0 : c);
        c = nover[1][i] * nw[i]; v[i].g = (float)(c < 0.0 ? 0.0 : c > 1.0 ? 1.0 : c);
        c = nover[2][i] * nw[i]; v[i].b = (float)(c < 0.0 ? 0.0 : c > 1.0 ? 1.0 : c);
        c = nover[3][i] * nw[i]; v[i].a = (float)(c < 0.0 ? 0.0 : c > 1.0 ? 1.0 : c);
        v[i].u = (float)(nover[4][i] * nw[i]);
        v[i].v = (float)(nover[5][i] * nw[i]);
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/* Self-test                                                           */
/* ------------------------------------------------------------------ */

#define CHECK(cond)                                                          \
    do {                                                                     \
        ran++;                                                               \
        if (!(cond)) {                                                       \
            fprintf(stderr, "  3ds_pica3d.c:%d failed\n", __LINE__);          \
            bad++;                                                           \
        }                                                                    \
    } while (0)

int pica3d_selftest(int *ranOut)
{
    int ran = 0, bad = 0;
    PcGxPolygon poly;
    PcGxVertex vtx;
    struct pica3d_vertex out;
    struct pica3d_state a, b;
    double sx, sy, depth;

    memset(&poly, 0, sizeof poly);
    memset(&vtx, 0, sizeof vtx);
    poly.NumVertices = 1;
    poly.Vertices[0] = &vtx;
    poly.Attr = 31u << 16;              /* opaque, modulation, no culling */

    /*
     * THE ROUND TRIP, WHICH IS THE PROPERTY THE FILE EXISTS TO HAVE: a screen
     * pixel out of the geometry engine, through the clip-space form, through
     * the divide the PICA will perform, and back to the same pixel. A sign
     * error on either axis fails here and nowhere else without a GPU.
     */
    vtx.FinalPosition[0] = 200;
    vtx.FinalPosition[1] = 40;
    poly.FinalW[0] = 0x1000;
    poly.FinalZ[0] = 0x400000;
    CHECK(pica3d_vertex(&poly, 0, 256, 192, 8, 8, &out) == 0);
    pica3d_project(&out, 256, 192, &sx, &sy, &depth);
    CHECK(sx > 199.99 && sx < 200.01);
    CHECK(sy > 39.99 && sy < 40.01);

    /* ...and it has to hold at a different W, which is the whole point of
     * multiplying through by it. */
    poly.FinalW[0] = 0x7FFF;
    CHECK(pica3d_vertex(&poly, 0, 256, 192, 8, 8, &out) == 0);
    pica3d_project(&out, 256, 192, &sx, &sy, NULL);
    CHECK(sx > 199.99 && sx < 200.01);
    CHECK(sy > 39.99 && sy < 40.01);

    /* The corners, where an off-by-one in the flip hides. */
    vtx.FinalPosition[0] = 0;
    vtx.FinalPosition[1] = 0;
    CHECK(pica3d_vertex(&poly, 0, 256, 192, 8, 8, &out) == 0);
    pica3d_project(&out, 256, 192, &sx, &sy, NULL);
    CHECK(sx > -0.01 && sx < 0.01);
    CHECK(sy > -0.01 && sy < 0.01);
    /* DS y = 0 is the TOP, so it must be the PICA's +y. */
    CHECK(out.y > 0.0f);

    /* Depth: nearer is more negative, and the near plane is -w. */
    poly.FinalW[0] = 0x1000;
    poly.FinalZ[0] = 0;
    CHECK(pica3d_vertex(&poly, 0, 256, 192, 8, 8, &out) == 0);
    pica3d_project(&out, 256, 192, NULL, NULL, &depth);
    CHECK(depth > -0.001 && depth < 0.001);
    poly.FinalZ[0] = 0xFFFFFF;
    CHECK(pica3d_vertex(&poly, 0, 256, 192, 8, 8, &out) == 0);
    pica3d_project(&out, 256, 192, NULL, NULL, &depth);
    CHECK(depth > 0.999 && depth < 1.001);

    /* W-buffer depth runs the other way: a LARGER W is further, and 1/W is
     * therefore smaller -- so the test has to be reversed, and the flag has to
     * say so. */
    poly.WBuffer = 1;
    poly.FinalZ[0] = 0x100;
    CHECK(pica3d_vertex(&poly, 0, 256, 192, 8, 8, &out) == 0);
    pica3d_project(&out, 256, 192, NULL, NULL, &depth);
    {
        double near_ = depth;

        poly.FinalZ[0] = 0x8000;        /* further away */
        CHECK(pica3d_vertex(&poly, 0, 256, 192, 8, 8, &out) == 0);
        pica3d_project(&out, 256, 192, NULL, NULL, &depth);
        CHECK(depth < near_);
    }
    CHECK(pica3d_depth_reversed(&poly) == 1);
    poly.WBuffer = 0;
    CHECK(pica3d_depth_reversed(&poly) == 0);

    /*
     * THE SURFACE IS THE RENDER TARGET AND NOT THE PICTURE, and this pins the
     * distinction because getting it wrong is invisible in every host check:
     * both are self-consistent, and only the compositor sampling the top 192
     * rows of a 256-row target shows it. A DS pixel must land on the SAME
     * numbered pixel of the target, so the middle of the picture is target row
     * 96 and not target row 128.
     */
    vtx.FinalPosition[0] = 128;
    vtx.FinalPosition[1] = 96;
    poly.FinalW[0] = 0x1000;
    CHECK(pica3d_vertex(&poly, 0, 256, 256, 8, 8, &out) == 0);
    pica3d_project(&out, 256, 256, &sx, &sy, NULL);
    CHECK(sy > 95.99 && sy < 96.01);
    /* ...and the bottom row of the picture is target row 192, inside a 256-row
     * target, which is what the compositor's quad stops at. */
    vtx.FinalPosition[1] = 192;
    CHECK(pica3d_vertex(&poly, 0, 256, 256, 8, 8, &out) == 0);
    pica3d_project(&out, 256, 256, NULL, &sy, NULL);
    CHECK(sy > 191.99 && sy < 192.01);
    vtx.FinalPosition[0] = 200;
    vtx.FinalPosition[1] = 40;

    /*
     * 11.19: THE ATTRIBUTE SHIFT, CHECKED THE WAY THE PICA WILL READ IT. A
     * triangle with three different w's, u and v and red made affine over w
     * in screen space (which is what a texture on a receding floor is), and
     * the interpolation the PICA does -- 1/w and attr/w linear in screen
     * space, then the divide -- evaluated on the host at a few screen points
     * before and after the shift. After it, the value at p must be the
     * original's at p + d, and the screen position of every vertex must not
     * have moved by a float.
     */
    {
        struct pica3d_vertex t[3], o[3];
        static const double vw[3] = { 1.0, 2.0, 4.0 };
        static const double vsx[3] = { 10.0, 40.0, 16.0 };
        static const double vsy[3] = { 10.0, 14.0, 44.0 };
        static const double pts[4][2] = { { 20.0, 20.0 }, { 14.0, 12.0 },
                                          { 30.0, 25.0 }, { 18.0, 36.0 } };
        const double dx = -0.5, dy = -0.5;
        int i, k, worstPos = 0, worstVal = 0;

        for (i = 0; i < 3; i++) {
            /* u = sx / 64, v = sy / 64, r = (sx + sy) / 128 at the vertex;
             * over w these are affine in screen space by construction. */
            t[i].w = (float)vw[i];
            t[i].x = (float)((2.0 * vsx[i] / 256.0 - 1.0) * vw[i]);
            t[i].y = (float)(-(2.0 * vsy[i] / 192.0 - 1.0) * vw[i]);
            t[i].z = (float)((0.25 + 0.001 * vsx[i] - 1.0) * vw[i]);
            t[i].u = (float)(vsx[i] / 64.0);
            t[i].v = (float)(vsy[i] / 64.0);
            t[i].r = (float)((vsx[i] + vsy[i]) / 128.0);
            t[i].g = 0.5f; t[i].b = 0.25f; t[i].a = 1.0f;
            o[i] = t[i];
        }
        CHECK(pica3d_shift_attributes(t, 256, 192, dx, dy) == 1);
        for (i = 0; i < 3; i++) {
            double sxo, syo, sxn, syn;

            pica3d_project(&o[i], 256, 192, &sxo, &syo, NULL);
            pica3d_project(&t[i], 256, 192, &sxn, &syn, NULL);
            if (sxo - sxn > 1e-4 || sxn - sxo > 1e-4 || syo - syn > 1e-4
                || syn - syo > 1e-4) {
                worstPos++;
            }
        }
        CHECK(worstPos == 0);
        for (k = 0; k < 4; k++) {
            /*
             * The invariant, and the only one that holds for any attribute:
             * what the PICA interpolates at p from the SHIFTED vertices is
             * what it interpolated at p + d from the original ones. Both are
             * the PICA's own arithmetic -- 1/w and attr/w linear in screen
             * space, then the divide -- with barycentrics from the vertex
             * positions, which the shift leaves where they were.
             */
            double det = (vsx[1] - vsx[0]) * (vsy[2] - vsy[0])
                       - (vsx[2] - vsx[0]) * (vsy[1] - vsy[0]);
            double got_u = 0.0, got_r = 0.0, want_u = 0.0, want_r = 0.0;
            int side;

            for (side = 0; side < 2; side++) {
                const struct pica3d_vertex *src = side ? o : t;
                double px = pts[k][0] + (side ? dx : 0.0);
                double py = pts[k][1] + (side ? dy : 0.0);
                double l1 = ((px - vsx[0]) * (vsy[2] - vsy[0])
                             - (vsx[2] - vsx[0]) * (py - vsy[0])) / det;
                double l2 = ((vsx[1] - vsx[0]) * (py - vsy[0])
                             - (px - vsx[0]) * (vsy[1] - vsy[0])) / det;
                const double lam[3] = { 1.0 - l1 - l2, l1, l2 };
                double iw = 0.0, uw = 0.0, rw = 0.0;

                for (i = 0; i < 3; i++) {
                    iw += lam[i] / (double)src[i].w;
                    uw += lam[i] * (double)src[i].u / (double)src[i].w;
                    rw += lam[i] * (double)src[i].r / (double)src[i].w;
                }
                if (side) { want_u = uw / iw; want_r = rw / iw; }
                else      { got_u = uw / iw;  got_r = rw / iw; }
            }
            if (got_u - want_u > 1e-4 || want_u - got_u > 1e-4
                || got_r - want_r > 1e-4 || want_r - got_r > 1e-4) {
                worstVal++;
            }
        }
        CHECK(worstVal == 0);
        /* A sliver is left alone, and so is a shift that would cross w = 0. */
        for (i = 0; i < 3; i++) { t[i] = o[i]; }
        t[2].x = t[0].x; t[2].y = t[0].y; t[2].w = t[0].w;
        CHECK(pica3d_shift_attributes(t, 256, 192, dx, dy) == 0);
    }

    /* A zero W is refused rather than divided by. */
    poly.FinalW[0] = 0;
    CHECK(pica3d_vertex(&poly, 0, 256, 192, 8, 8, &out) == -1);
    poly.FinalW[0] = 0x1000;

    /*
     * 11.15: THE MODULATE TABULATION, PINNED. Both encodings are recomputed
     * here from the console's formula and held to the histograms the search
     * on a build machine produced, so a change to either ramp, the bias or
     * the formula moves a number rather than a picture. FIT is better than E8
     * on every row of the histogram that matters, and that claim is a check
     * and not a comment.
     */
    {
        unsigned long h[6], sum;
        int worst;

        pica3d_modulate_residual(P3D_ENC_E8, h, &worst, &sum);
        CHECK(worst == 5 && sum == 2488ul);
        CHECK(h[0] == 593ul && h[1] == 718ul && h[2] == 477ul
              && h[3] == 225ul && h[4] == 34ul && h[5] == 1ul);
        pica3d_modulate_residual(P3D_ENC_FIT, h, &worst, &sum);
        CHECK(worst == 3 && sum == 2019ul);
        CHECK(h[0] == 576ul && h[1] == 928ul && h[2] == 541ul
              && h[3] == 3ul && h[4] == 0ul && h[5] == 0ul);
        /* The ends of the ramps: black stays black after the bias, white
         * reaches white, and the untextured ramp is the DS's own. */
        CHECK(pica3d_texel_byte(P3D_ENC_FIT, 0) == 3
              && pica3d_texel_byte(P3D_ENC_FIT, 31) == 255);
        CHECK(pica3d_texel_byte(P3D_ENC_E8, 16) == 134
              && pica3d_texel_byte(P3D_ENC_E8, 31) == 255);
        CHECK(pica3d_vertex_byte(P3D_ENC_FIT, 63, 1) == 255
              && pica3d_vertex_byte(P3D_ENC_FIT, 0, 1) == 4);
        CHECK(pica3d_vertex_byte(P3D_ENC_FIT, 0, 0) == 0
              && pica3d_vertex_byte(P3D_ENC_FIT, 33, 0) == 134
              && pica3d_vertex_byte(P3D_ENC_FIT, 63, 0) == 255);
        CHECK(pica3d_vertex_byte(P3D_ENC_E8, 63, 0) == 255
              && pica3d_vertex_byte(P3D_ENC_E8, 32, 1) == 130);
        CHECK(pica3d_tev_bias(P3D_ENC_FIT) == 2
              && pica3d_tev_bias(P3D_ENC_E8) == 0);
        /* ...and the vertex builder writes the ramp it was told to. */
        {
            int enc = pica3d_encoding();

            pica3d_set_encoding(P3D_ENC_E8);
            vtx.FinalColor[0] = (16 << 4) + 0xF;    /* c6 = 33 */
            CHECK(pica3d_vertex(&poly, 0, 256, 192, 8, 8, &out) == 0);
            CHECK(out.r > 133.5f / 255.0f && out.r < 134.5f / 255.0f);
            pica3d_set_encoding(P3D_ENC_FIT);
            CHECK(pica3d_vertex(&poly, 0, 256, 192, 8, 8, &out) == 0);
            CHECK(out.r > 136.5f / 255.0f && out.r < 137.5f / 255.0f);
            CHECK(pica3d_vertex(&poly, 0, 256, 192, 1, 1, &out) == 0);
            CHECK(out.r > 133.5f / 255.0f && out.r < 134.5f / 255.0f);
            pica3d_set_encoding(enc);
        }
    }

    /*
     * 11.16: THE LIFTED RULE, AND WHAT IT SAYS ABOUT THE OFFSET. The
     * quantization first, because it is the finding: an integer vertex plus
     * the fitted 15/32 is the sample point in 12.4, and plus 7/16 is not.
     */
    CHECK(pica3d_fix12p4(10.0) == 160);
    CHECK(pica3d_fix12p4(10.0 + PICA3D_OFFSET_FITTED) == 168);
    CHECK(pica3d_fix12p4(10.0 + PICA3D_OFFSET_DERIVED) == 167);
    CHECK(pica3d_fix12p4(10.0 + 0.5) == 168);
    {
        /* A rectangle split on its diagonal: every pixel inside [4, 14) x
         * [3, 9) exactly once, at the fitted offset (a tie on every edge)
         * and at the derived one -- the bias rule breaks the ties so that
         * the shared diagonal has neither a crack nor a double draw. */
        static const double offs[2] = { PICA3D_OFFSET_FITTED,
                                        PICA3D_OFFSET_DERIVED };
        int k;

        for (k = 0; k < 2; k++) {
            int ax[3], ay[3], bx[3], by[3], px, py, wrong = 0;

            ax[0] = pica3d_fix12p4(4 + offs[k]);  ay[0] = pica3d_fix12p4(3 + offs[k]);
            ax[1] = pica3d_fix12p4(14 + offs[k]); ay[1] = pica3d_fix12p4(3 + offs[k]);
            ax[2] = pica3d_fix12p4(14 + offs[k]); ay[2] = pica3d_fix12p4(9 + offs[k]);
            bx[0] = ax[0]; by[0] = ay[0];
            bx[1] = ax[2]; by[1] = ay[2];
            bx[2] = pica3d_fix12p4(4 + offs[k]);  by[2] = pica3d_fix12p4(9 + offs[k]);
            for (py = 0; py < 14; py++) {
                for (px = 0; px < 20; px++) {
                    int n = pica3d_rule_covers(ax, ay, px, py)
                          + pica3d_rule_covers(bx, by, px, py);
                    int inside = px >= 4 && px < 14 && py >= 3 && py < 9;

                    if (n != (inside ? 1 : 0)) {
                        wrong++;
                    }
                }
            }
            CHECK(wrong == 0);
        }
    }
    /* ...and a sloped triangle at the tie is still one pixel per pixel: the
     * three edges of (4,3) (20,5) (8,16) at the fitted offset. */
    {
        int tx[3], ty[3], px, py, n = 0;

        tx[0] = pica3d_fix12p4(4 + PICA3D_OFFSET_FITTED);  ty[0] = pica3d_fix12p4(3 + PICA3D_OFFSET_FITTED);
        tx[1] = pica3d_fix12p4(20 + PICA3D_OFFSET_FITTED); ty[1] = pica3d_fix12p4(5 + PICA3D_OFFSET_FITTED);
        tx[2] = pica3d_fix12p4(8 + PICA3D_OFFSET_FITTED);  ty[2] = pica3d_fix12p4(16 + PICA3D_OFFSET_FITTED);
        for (py = 0; py < 20; py++) {
            for (px = 0; px < 26; px++) {
                n += pica3d_rule_covers(tx, ty, px, py);
            }
        }
        /* The signed area is 2 * 94 = 188 px; a centre-sampled fill of it
         * lands within a few pixels of that either side. */
        CHECK(n > 84 && n < 104);
    }

    /*
     * Texture coordinates: 1/16 texel to a fraction of the image, and v counts
     * DOWN from 1 because memory row 0 of a PICA texture is v = 1.0. Getting
     * that wrong samples every texture upside down, which reads on hardware as
     * garbled rather than as mirrored.
     */
    vtx.TexCoords[0] = 16 * 8;          /* eight texels across an 8-wide  */
    vtx.TexCoords[1] = 16 * 4;
    CHECK(pica3d_vertex(&poly, 0, 256, 192, 8, 8, &out) == 0);
    CHECK(out.u > 0.999f && out.u < 1.001f);
    CHECK(out.v > 0.499f && out.v < 0.501f);
    /* Texel row 0 is the TOP of the image and therefore v = 1. */
    vtx.TexCoords[1] = 0;
    CHECK(pica3d_vertex(&poly, 0, 256, 192, 8, 8, &out) == 0);
    CHECK(out.v > 0.999f && out.v < 1.001f);
    /* ...and the last row is the bottom, at v = 0. */
    vtx.TexCoords[1] = 16 * 8;
    CHECK(pica3d_vertex(&poly, 0, 256, 192, 8, 8, &out) == 0);
    CHECK(out.v > -0.001f && out.v < 0.001f);
    vtx.TexCoords[0] = 0;
    vtx.TexCoords[1] = 0;

    /*
     * THE VERTEX COLOUR'S SCALE, which nothing checked until it was wrong on
     * every polygon in the game. `FinalColor` is (c5 << 4) + 0xF, so white is
     * 511 and not 63; the renderer wants pc_gpu3d_soft.c's own `>> 3`, which
     * puts white at 1.0 and a mid grey near the middle rather than saturated.
     */
    {
        /* Under the E8 ramp, which is the plain v / 63 this check is about;
         * 11.15's FIT ramp is pinned separately above. */
        int enc = pica3d_encoding();

        pica3d_set_encoding(P3D_ENC_E8);
        vtx.FinalColor[0] = (31 << 4) + 0xF;        /* c5 = 31, white      */
        vtx.FinalColor[1] = (16 << 4) + 0xF;        /* c5 = 16, about half */
        vtx.FinalColor[2] = 0;                      /* c5 = 0 stays 0      */
        CHECK(pica3d_vertex(&poly, 0, 256, 192, 8, 8, &out) == 0);
        CHECK(out.r > 0.999f && out.r < 1.001f);
        CHECK(out.g > 0.51f && out.g < 0.53f);
        CHECK(out.b > -0.001f && out.b < 0.001f);
        vtx.FinalColor[0] = vtx.FinalColor[1] = vtx.FinalColor[2] = 0;
        pica3d_set_encoding(enc);
    }

    /* Alpha rides in the vertex, and 0 means wireframe rather than invisible. */
    poly.Attr = (31u << 16);
    CHECK(pica3d_vertex(&poly, 0, 256, 192, 8, 8, &out) == 0);
    CHECK(out.a > 0.999f);
    poly.Attr = (16u << 16);
    CHECK(pica3d_vertex(&poly, 0, 256, 192, 8, 8, &out) == 0);
    CHECK(out.a > 0.51f && out.a < 0.52f);
    poly.Attr = 0;
    CHECK(pica3d_vertex(&poly, 0, 256, 192, 8, 8, &out) == 0);
    CHECK(out.a > 0.999f);

    /*
     * The cull bits are NOT state, because pc_gpu3d.c has already applied them
     * -- so two polygons that differ only there are still one draw. Culling
     * them a second time is what made the ground disappear.
     */
    poly.Attr = (1u << 6);
    pica3d_state_of(&poly, 0, &a);
    poly.Attr = (2u << 6);
    pica3d_state_of(&poly, 0, &b);
    CHECK(pica3d_state_eq(&a, &b));

    /* The polygon ID splits a batch, because edge marking's stencil reference
     * is per draw. Seven a frame, so it is affordable; see the header. */
    poly.Attr = (9u << 24);
    pica3d_state_of(&poly, 0, &a);
    CHECK(a.polyid == 9);
    poly.Attr = (10u << 24);
    pica3d_state_of(&poly, 0, &b);
    CHECK(!pica3d_state_eq(&a, &b));
    poly.Attr = 0;

    /* An opaque polygon always writes depth; a translucent one asks. */
    poly.Attr = 0;
    poly.Translucent = 0;
    pica3d_state_of(&poly, 0, &a);
    CHECK(a.depthWrite == 1);
    poly.Translucent = 1;
    pica3d_state_of(&poly, 0, &a);
    CHECK(a.depthWrite == 0);
    poly.Attr = (1u << 11);
    pica3d_state_of(&poly, 0, &a);
    CHECK(a.depthWrite == 1);
    poly.Translucent = 0;

    /* An untextured polygon carries no image identity, whatever TexParam
     * says -- which is what stops DISP3DCNT bit 0 being clear from splitting
     * one draw into hundreds. */
    poly.Attr = 0;
    poly.TexParam = 0x12345678u;
    poly.TexPalette = 0x99u;
    pica3d_state_of(&poly, 0, &a);
    CHECK(a.texkey == 0 && a.texpal == 0);
    pica3d_state_of(&poly, 1, &b);
    CHECK(b.texkey != 0);
    CHECK(!pica3d_state_eq(&a, &b));
    pica3d_state_of(&poly, 1, &a);
    CHECK(pica3d_state_eq(&a, &b));

    /* The alpha is not state, and it rides in the vertex for that reason. The
     * polygon ID is, since 11.9(c): the stencil reference is per draw. */
    poly.Attr = (7u << 16) | (13u << 24);
    pica3d_state_of(&poly, 1, &a);
    poly.Attr = (29u << 16) | (13u << 24);
    pica3d_state_of(&poly, 1, &b);
    CHECK(pica3d_state_eq(&a, &b));
    poly.Attr = (29u << 16) | (44u << 24);
    pica3d_state_of(&poly, 1, &b);
    CHECK(!pica3d_state_eq(&a, &b));

    /*
     * WHICH DEPTH TEST KEEPS THE NEARER SURFACE, checked rather than asserted.
     * Two vertices at the same pixel, one near and one far, in both modes: the
     * window value the PICA would store for the nearer one has to be the one
     * the frame's test keeps, and the clear has to be the other end. The
     * renderer had this backwards in both modes and every check in this file
     * passed, because they all compare in the DS's depth units and the error is
     * in the mapping out of them.
     */
    poly.Attr = 31u << 16;
    poly.NumVertices = 1;
    vtx.FinalPosition[0] = 128;
    vtx.FinalPosition[1] = 96;
    poly.FinalW[0] = 0x1000;
    {
        struct pica3d_vertex vNear, vFar;
        int mode;

        for (mode = 0; mode < 2; mode++) {
            double dNear, dFar;
            int rev;

            poly.WBuffer = (uint8_t)mode;
            rev = pica3d_depth_reversed(&poly);
            /* The DS's own convention on both: a smaller stored value is
             * nearer for Z, and a smaller W is nearer for the other. */
            poly.FinalZ[0] = 0x000100;
            CHECK(pica3d_vertex(&poly, 0, 256, 256, 1, 1, &vNear) == 0);
            dNear = pica3d_depth_window(&vNear);
            poly.FinalZ[0] = 0x7F0000;
            CHECK(pica3d_vertex(&poly, 0, 256, 256, 1, 1, &vFar) == 0);
            dFar = pica3d_depth_window(&vFar);

            if (pica3d_depth_keeps_greater(rev)) {
                CHECK(dNear > dFar);
                CHECK(pica3d_depth_clear(rev) == 0u);
            } else {
                CHECK(dNear < dFar);
                CHECK(pica3d_depth_clear(rev) == 0xFFFFFFFFu);
            }
        }
        poly.WBuffer = 0;
    }

    /*
     * THE DEPTH COLLAPSE, IN THE HARDWARE'S OWN ARITHMETIC.
     *
     * This is the fault that made the console draw the title's model as
     * scattered triangles while the emulator drew it correctly, and nothing
     * that compares two host floats can see it: the difference only exists
     * after z and w have been rounded to the PICA's 24-bit float, which the
     * emulator does not do.
     *
     * The numbers are the console's own, off B-VDUMP's vertex dump on
     * 2026-09-10: a renormalized W near 1.8 million, a clip W near 7,619, and
     * a frame whose whole depth range is a fifth of a millionth wide. Counted
     * rather than compared, because a count is an integer and two hosts round
     * a double differently.
     */
    {
        static const int32_t kFz[8] = {
            1758000, 1806000, 1854000, 1902000,
            1950000, 2010000, 2100000, 2200000
        };
        unsigned a, b;
        int distinctRaw = 0, distinctSpan = 0;

        poly.WBuffer = 1;
        poly.NumVertices = 1;
        poly.FinalW[0] = 7619;
        vtx.FinalPosition[0] = 128;
        vtx.FinalPosition[1] = 96;

        /* Every pair, so this counts what the depth test can actually tell
         * apart rather than what one lucky pair does. */
        for (a = 0; a < 8; a++) {
            for (b = a + 1; b < 8; b++) {
                struct pica3d_vertex va, vb;

                pica3d_depth_span_reset();
                poly.FinalZ[0] = kFz[a];
                CHECK(pica3d_vertex(&poly, 0, 256, 256, 1, 1, &va) == 0);
                poly.FinalZ[0] = kFz[b];
                CHECK(pica3d_vertex(&poly, 0, 256, 256, 1, 1, &vb) == 0);
                if (pica3d_window_f24(&va) != pica3d_window_f24(&vb)) {
                    distinctRaw++;
                }

                pica3d_depth_span(1.0 / (double)kFz[7], 1.0 / (double)kFz[0]);
                poly.FinalZ[0] = kFz[a];
                CHECK(pica3d_vertex(&poly, 0, 256, 256, 1, 1, &va) == 0);
                poly.FinalZ[0] = kFz[b];
                CHECK(pica3d_vertex(&poly, 0, 256, 256, 1, 1, &vb) == 0);
                if (pica3d_window_f24(&va) != pica3d_window_f24(&vb)) {
                    distinctSpan++;
                }
            }
        }
        pica3d_depth_span_reset();
        /* The raw form tells NONE of the 28 pairs apart on this hardware. */
        CHECK(distinctRaw == 0);
        /* The frame's own range tells all 28 apart. */
        CHECK(distinctSpan == 28);

        /*
         * AND THE SPAN MUST NOT HAVE TURNED THE DEPTH AROUND, in either mode:
         * the nearer surface stays on the end the frame's own test keeps, and
         * the farther one stays inside the value the buffer was cleared to, so
         * the farthest surface in the frame still draws against the rear
         * plane. Getting this backwards would draw every model inside out and
         * no host picture would look wrong for it.
         */
        {
            int mode;

            for (mode = 0; mode < 2; mode++) {
                struct pica3d_vertex vn, vf;
                double wn, wf, clearW;
                int rev;

                /* NEARER IS THE SMALLER STORED VALUE IN BOTH MODES: a
                 * smaller renormalized W, and a smaller Z. */
                const int32_t zNear = mode ? kFz[0] : 0x000100;
                const int32_t zFar  = mode ? kFz[7] : 0x7F0000;
                double a, b;

                poly.WBuffer = (uint8_t)mode;
                rev = pica3d_depth_reversed(&poly);

                poly.FinalZ[0] = zNear;
                a = pica3d_depth_raw(&poly, 0);
                poly.FinalZ[0] = zFar;
                b = pica3d_depth_raw(&poly, 0);
                pica3d_depth_span(a < b ? a : b, a < b ? b : a);

                poly.FinalZ[0] = zNear;
                CHECK(pica3d_vertex(&poly, 0, 256, 256, 1, 1, &vn) == 0);
                poly.FinalZ[0] = zFar;
                CHECK(pica3d_vertex(&poly, 0, 256, 256, 1, 1, &vf) == 0);
                wn = pica3d_depth_window(&vn);
                wf = pica3d_depth_window(&vf);
                clearW = (pica3d_depth_clear(rev) == 0u) ? 0.0 : 1.0;

                if (pica3d_depth_keeps_greater(rev)) {
                    CHECK(wn > wf);
                    CHECK(wf > clearW);
                } else {
                    CHECK(wn < wf);
                    CHECK(wf < clearW);
                }
                pica3d_depth_span_reset();
            }
        }
        poly.WBuffer = 0;
        poly.FinalW[0] = 0x1000;
        poly.FinalZ[0] = 0;
    }

    if (ranOut != NULL) {
        *ranOut = ran;
    }
    return bad;
}
