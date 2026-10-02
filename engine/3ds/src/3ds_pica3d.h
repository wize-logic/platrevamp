/*
 * 3ds/src/3ds_pica3d.h -- a DS polygon as the PICA takes it. 11.9(b2).
 *
 * THERE IS NO MODEL OR VIEW TRANSFORM TO WRITE, and that is the whole reason
 * this task is a rasterizer swap rather than a GX translation. pc_gpu3d.c has
 * already done the matrices, the lighting, the clipping and the viewport
 * transform; a polygon arrives with `FinalPosition` in SCREEN PIXELS,
 * `FinalColor` in six bits a channel, `FinalZ`/`FinalW`, and the attribute
 * word. What is left is to hand that to a GPU that insists on doing a
 * perspective divide of its own.
 *
 * SO THE DIVIDE IS UNDONE BEFORE IT HAPPENS. A vertex goes out as
 * (ndc * w, z, w) rather than as (ndc, 1): the PICA divides by w, recovers
 * exactly the screen position the DS computed, and -- this is the point --
 * interpolates every attribute perspective-correctly with respect to the same
 * w the DS used. Feeding screen positions with w = 1 would have been simpler
 * and would have made every texture on a floor or a wall affine, which is the
 * classic wrong picture and is not subtle.
 *
 * DEPTH IS TWO DIFFERENT PROBLEMS AND THE DS SAYS WHICH ONE.
 * pc_gpu3d_soft.c's interp_interpolate_z() takes a linear path for a Z-buffer
 * polygon and a perspective-correct one for a W-buffer polygon, and 34.5% of
 * this game's polygons are the second kind.
 *
 *   Z buffer: the DS interpolates FinalZ linearly in screen space and so does
 *             a PICA. NOT the same function, though, and the first draft of
 *             this file said it was: the DS truncates the GRADIENT first
 *             (`disp >>= 9` along X), so its ramp is linear with a rounded
 *             slope where the PICA's is linear with the true one. Measured:
 *             the two never disagree about which of two surfaces is in front
 *             once the DS itself holds them 0x1000 apart, and disagree on
 *             about 0.8% of comparisons below that.
 *
 *   W buffer: the DS interpolates W perspective-correctly. A PICA cannot be
 *             asked for that directly. But 1/W IS screen-linear, so feeding
 *             1/W as the depth reproduces the same curve -- running the other
 *             way, which means the depth TEST is reversed for those frames.
 *             See pica3d_depth_reversed(). This one does not become exact at
 *             any separation: the DS approximates the perspective curve with
 *             eight bits of a factor and the PICA does not approximate it at
 *             all, so they differ on 0.048% of comparisons even where the DS
 *             holds the surfaces well apart.
 *
 * THOSE TWO NUMBERS ARE WHY THIS TASK CANNOT CLOSE ON A BYTE COMPARE the way
 * 11.2, 11.4 and 11.7 did. They are measured in 3ds/tests/pica3d_vtx.c and
 * pinned there as a regression guard, not as a verdict -- whether they are
 * acceptable is a pixel diff on real scenes, and that is the rest of (b2).
 *
 * THAT MAKES THE DEPTH TEST A PER-FRAME REGISTER, and the survey is what says
 * whether it can be: a frame carrying both kinds against one depth buffer has
 * no single test that is right. `gx-mixed-depth-frames` counts them.
 *
 * WHAT THIS FILE IS NOT. It touches no GPU and includes no libctru, for the
 * reason 11.9(b1) is its own file: the arithmetic is checkable on a build
 * machine against the software renderer, and the register writing is not.
 * 3ds/tests/pica3d_vtx.c is that check.
 */

#ifndef POKEPLATINUM_3DS_PICA3D_H
#define POKEPLATINUM_3DS_PICA3D_H

#include <stdint.h>

struct PcGxPolygon;

/*
 * One vertex, in the form the vertex program consumes. Clip space: the PICA
 * divides x, y and z by w. Colour and texture coordinates are already
 * normalized, because the attribute loader hands over floats and doing it here
 * keeps the shader to a matrix multiply.
 */
struct pica3d_vertex {
    float x, y, z, w;
    float r, g, b, a;
    float u, v;
};

/*
 * The state a draw would have to change. Two polygons with equal state and
 * equal texture are one draw; anything else is a new one. The polygon's ALPHA
 * and its ID are deliberately not here -- alpha rides in the vertex colour and
 * costs nothing, and keying on it would put a draw call between almost every
 * pair of polygons, since every value 1-31 appears in this game.
 */
/*
 * THERE IS NO CULL MODE HERE, AND THAT IS NOT AN OMISSION. The DS's PolygonAttr
 * carries two bits saying which facings to keep, and it is tempting to hand
 * them to the PICA inverted -- it names the facings to throw away. That would
 * cull twice: pc_gpu3d.c applies those bits itself when it builds the polygon
 * (a failing polygon is dropped and never reaches the list), so everything the
 * renderer sees has already survived. Culling again removes an arbitrary
 * subset, because the surviving winding is whatever the geometry engine left
 * and not normalised to either direction. On hardware that read as the
 * buildings drawing and the ground not.
 */
/*
 * THE POLYGON ID IS IN THE KEY AND ITS ALPHA IS NOT, AND THE SURVEY IS WHAT
 * SETTLED THE DIFFERENCE. Edge marking compares the ID of a pixel with the ID
 * of its neighbour, and the only place a PICA can carry an ID is the stencil
 * buffer, whose reference value is per DRAW -- so the ID has to split batches
 * or it cannot be used at all. `gx-opaque-ids-per-frame max 7 mean 6.22` says
 * what that costs: a frame uses seven of the sixty-four, and they follow
 * objects, so the split lands on boundaries the texture already forced. Alpha
 * is the opposite case and stays out: every value from 1 to 31 appears, and
 * keying on it would put a draw call between almost every pair of polygons.
 */
struct pica3d_state {
    uint32_t texkey;        /* TexParam's image bits, 0 when untextured   */
    uint32_t texpal;
    uint8_t  shading;       /* Attr bits 4-5: 0 modulation, 1 decal, ...  */
    uint8_t  blend;         /* the polygon is translucent                  */
    uint8_t  depthWrite;    /* a translucent polygon may or may not        */
    uint8_t  depthEqual;    /* Attr bit 14: the test is "equal", not "less"*/
    uint8_t  wbuffer;
    uint8_t  polyid;        /* Attr bits 24-29, for edge marking's stencil */
};

void pica3d_state_of(const struct PcGxPolygon *p, int textured,
                     struct pica3d_state *out);
int  pica3d_state_eq(const struct pica3d_state *a,
                     const struct pica3d_state *b);

/*
 * Whether this polygon's depth runs backwards on the PICA, which is exactly
 * "is it a W-buffer polygon" -- 1/W decreases where W increases. The renderer
 * sets one depth test for the frame from this; a frame that disagreed with
 * itself is what `gx-mixed-depth-frames` is counting.
 */
int pica3d_depth_reversed(const struct PcGxPolygon *p);

/*
 * ...AND WHICH END OF THE PICA's DEPTH BUFFER THAT PUTS THE NEAR PLANE ON,
 * which is a separate question and got the opposite answer for a whole task.
 *
 * The transform below writes NDC z in [-1, 0], near at -1, because that is the
 * range the PICA requires and the range citro3d's own projection matrices
 * produce. citro3d's default depth map is C3D_DepthMap(true, -1.0f, 0.0f), so
 * the WINDOW value is -z: the near plane is 1.0 and the far plane is 0.0. A
 * buffer cleared to 0xFFFFFFFF and tested with GPU_LESS -- the habit every
 * desktop API teaches -- therefore keeps the FARTHEST surface of every pair.
 * It did, for as long as the only thing drawn was one model against the rear
 * plane, where back-face culling hides the difference; an interior drew as a
 * house with nothing in it.
 *
 * So the rule lives here, next to the transform it follows from, rather than
 * in the renderer where nothing on a build machine can reach it:
 *
 *   pica3d_depth_keeps_greater()  1 = the test keeps the larger window value
 *   pica3d_depth_clear()          ...and what the buffer is cleared to, which
 *                                 is always the far end
 *
 * `reversed` is pica3d_depth_reversed() for the frame. A W-buffer frame is fed
 * 1/W, which is largest at the near plane, so it comes out on the other end of
 * the window range and takes the other test.
 */
int pica3d_depth_keeps_greater(int reversed);
uint32_t pica3d_depth_clear(int reversed);

/*
 * THE FRAME'S 1/W SPAN, AND WHY A W-BUFFER FRAME CANNOT BE DRAWN WITHOUT ONE.
 *
 * The transform below sends the PICA a clip-space z of (depth - 1) * w and the
 * hardware divides it back out. That division happens in the PICA's own 24-bit
 * float -- 16 significand bits -- so z and w are only distinguishable while
 * they differ by more than one unit in the last place of their magnitude.
 *
 * A W-buffer frame fed the raw 1/W breaks that rule outright. This game's
 * renormalized W runs to about 1.8 million, so 1/W is around 5e-7, depth sits
 * a couple of ten-millionths off the far plane and z comes out equal to -w to
 * the last bit. MEASURED on the console's own vertex dump: thirty-six vertices
 * carrying thirty-six distinct depths in the emulator's 32-bit float collapse
 * to TWO on hardware. A model whose front must hide its own back then draws as
 * scattered triangles, which is the fault that cost this port five days.
 *
 * 1/W is linear in screen space, so ANY increasing affine map of it is equally
 * correct to interpolate and orders exactly the same -- the freedom is free.
 * So the renderer measures the frame's own 1/W range and hands it over here,
 * and the range is spread across the depth buffer instead of a millionth of
 * it. Near stays at the end the transform resolves best: z is smallest there,
 * and a small z keeps all sixteen of its significand bits.
 *
 * PICA3D_DEPTH_BASE keeps the far end just inside the cleared value, so the
 * farthest surface in the frame still passes against the rear plane.
 *
 * Set it per frame, before converting that frame's vertices. Without one --
 * every host check, and any Z-buffer frame -- the raw value goes out as it
 * always did.
 */
#define PICA3D_DEPTH_BASE (1.0 / 1024.0)

/* Both modes go through it: a Z-buffer frame whose geometry sits in a narrow
 * band of the DS's 24 bits has the same problem for the same reason, and the
 * map is only ever an affine one over a screen-linear quantity. */

void pica3d_depth_span(double lo, double hi);
void pica3d_depth_span_reset(void);

/*
 * What a vertex contributes to that range: the depth this transform would have
 * sent before the range existed -- 1/W for a W-buffer polygon, the normalized
 * Z for the other -- in 0 to 1, and increasing away from the viewer in neither
 * case, since the two modes disagree about which end is near.
 */
double pica3d_depth_raw(const struct PcGxPolygon *p, unsigned i);

/* The window value the PICA would store for a vertex this file produced,
 * following that same depth map. The hardware does this; it is here so the
 * rule above can be CHECKED against the transform rather than asserted
 * beside it. */
double pica3d_depth_window(const struct pica3d_vertex *v);

/* The same window value with z and w first rounded to the PICA's 24-bit
 * float, which is the only form that shows a frame whose depths differ below
 * the sixteenth significand bit. */
double pica3d_window_f24(const struct pica3d_vertex *v);

/*
 * THE SAMPLE POINT, IN DS PIXELS, ADDED TO EVERY VERTEX POSITION. The DS asks
 * a span what colour it is at the integer corner (x, y); a PICA asks at the
 * pixel centre (x + 0.5, y + 0.5). Half a pixel of geometry puts the two grids
 * back together -- see the note beside the constant. Settable so `half=` in
 * p3d.txt can turn it off and the pixel diff can price it.
 */
void   pica3d_set_sample_offset(double px);
double pica3d_sample_offset(void);

/*
 * THE TWO OFFSETS, AND WHY THEY ARE NOT ONE NUMBER (11.16).
 *
 * The FITTED one is 15/32, chosen by sweeping the pixel diff on Azahar's GL
 * renderer, which rasterizes in float. The DERIVED one comes from the two
 * rules a build machine can run: pc_gpu3d_soft.c's own span walker, and
 * Azahar's software rasterizer lifted below -- 12.4 fixed point, the sample
 * at the pixel centre, a -1 bias on right and flat-bottom edges. Under
 * those rules 15/32 IS one half: Fix12P4 rounds x * 16 to the nearest
 * sixteenth, so an integer vertex plus 15/32 lands on 8/16, the sample
 * point itself, on every edge -- the tie the sweep measured at 0.5 and
 * blamed on 0.5 alone. 7/16 is the largest sixteenth that is not a tie.
 *
 * What the model also says is that no single offset reproduces the DS:
 * its coverage of a full pixel matches a centre-sampled rasterizer best
 * with NO offset at all (0.3% of full pixels missed at 0, 2.3% at a half),
 * because its x-major edges fill the run the edge crosses and are then
 * anti-aliased -- while an attribute sample lands where the DS took it
 * only at a half. The fit is the compromise the colour diff found between
 * the two, and the way past it is to move the attributes without the
 * geometry (see the plan). expand_tri() is the DS's edge-run rule
 * imitated by a push, not a tie-breaker, and the model has no crack on a
 * shared diagonal at any offset.
 */
#define PICA3D_OFFSET_FITTED  (15.0 / 32.0)
#define PICA3D_OFFSET_DERIVED (7.0 / 16.0)
/*
 * 11.19: with the attributes moved to the DS's corner on their own (see
 * pica3d_shift_attributes), the geometry is free to sit where coverage
 * wants it. The model put that at 0 to 1/4; the emulator's diff, with the
 * attributes moved, put 1/4 ahead of 0 and 7/16 on differing pixels and
 * on far + wild. A sixteenth, so no tie (settled decision 41).
 */
#define PICA3D_OFFSET_COVERAGE (4.0 / 16.0)

/*
 * Azahar's rasterizer rule, lifted (src/video_core/renderer_software/
 * sw_clipper.{h,cpp} and sw_rasterizer.cpp, Citra Emulator Project /
 * Azahar Emulator Project, GPLv2 or any later version; its own comment
 * says the bias rule is the PSP's and is not known to be the 3DS's).
 * Positions are 12.4 fixed point: pica3d_fix12p4() is Fix12P4::FromFloat24,
 * pica3d_rule_covers() is ProcessTriangle's inner test for one pixel, with
 * the winding made counter-clockwise the way that function does.
 */
int pica3d_fix12p4(double v);
int pica3d_rule_covers(const int x[3], const int y[3], int px, int py);

/*
 * Vertex `i` of `p`, for a `surfW` x `surfH` render target.
 *
 * `texW`/`texH` size the texture the polygon samples, because DS texture
 * coordinates are in 1/16 texel units of a specific image and the PICA wants a
 * fraction of one. Pass 1, 1 for an untextured polygon.
 *
 * Returns 0, or -1 when the vertex cannot be expressed -- a zero W, which the
 * DS itself refuses to divide by.
 */
int pica3d_vertex(const struct PcGxPolygon *p, unsigned i,
                  int surfW, int surfH, unsigned texW, unsigned texH,
                  struct pica3d_vertex *out);

/*
 * What the PICA's own divide will make of a vertex: the screen position, and
 * the depth it writes. Exposed because it is the only way to check the
 * transform without a PICA -- the test asserts that this recovers the DS's own
 * `FinalPosition`, which is the property the whole file exists to have.
 */
void pica3d_project(const struct pica3d_vertex *v, int surfW, int surfH,
                    double *sx, double *sy, double *depth);

/*
 * THE MODULATE ENCODING (11.15). The DS multiplies a six-bit texel by a six-bit
 * vertex colour as ((t + 1) * (v + 1) - 1) >> 6 and shows the six-bit result
 * widened to eight; a PICA multiplies two bytes as (a * b + 127) / 255
 * (hwtests, on a console). No pair of bytes reproduces the first through the
 * second -- the DS's answer is quantized to 64 levels and the PICA's to 256 --
 * so the question is which bytes come closest, and it was tabulated over
 * every texel value and every vertex value on a build machine:
 *
 *   E8   the texel widened the DS's own way (five to six to eight), the
 *        vertex colour as v / 63 -- what 11.9 shipped. Worst gap 5 of 255,
 *        35 of the 2,048 pairs past one six-bit step.
 *   FIT  texel (4005 t + 3000) / 1000, vertex (406 v + 400) / 100 -- the
 *        fitted 4.005 t + 2.5 and 4.06 v + 3.5, in integers so every host
 *        agrees -- and a second stage that subtracts 2. Worst gap 3, none
 *        past a step, 3 pairs at 3. The untextured polygon takes the exact
 *        ramp (the DS shows v itself).
 *
 * pica3d_selftest() recomputes both tabulations and pins their histograms.
 * `mod=e8` / `mod=fit` in 3d.txt selects; FIT is the default on the pica path.
 */
enum {
    P3D_ENC_E8 = 0,
    P3D_ENC_FIT
};

void pica3d_set_encoding(int enc);
int pica3d_encoding(void);
const char *pica3d_encoding_name(int enc);
/* The texel byte for a five-bit texture channel, and the vertex byte for a
 * six-bit vertex channel (`textured` picks the modulate ramp over the exact
 * one). What tex3d and pica3d_vertex() write, under `enc`. */
uint8_t pica3d_texel_byte(int enc, unsigned c5);
uint8_t pica3d_vertex_byte(int enc, unsigned c6, int textured);
/* What the second stage subtracts from the modulated colour: 0 or 2. */
int pica3d_tev_bias(int enc);
/*
 * The tabulation itself: |PICA - DS| over 32 texel values by 64 vertex
 * values, as a histogram by gap (0..4 and 5+), the widest gap, and the sum.
 */
void pica3d_modulate_residual(int enc, unsigned long hist[6], int *worst,
                              unsigned long *sum);

/*
 * ATTRIBUTES WITHOUT THE GEOMETRY (11.19). 11.16's model said the two rules
 * want two offsets: the DS's coverage is matched with the geometry at little
 * or no offset, its attribute sample only with the geometry half a pixel
 * over. A PICA cannot be told where to sample, but for a planar triangle
 * 1/w, every attribute over w, and z/w are affine in screen space -- so
 * each vertex can carry the values those planes take `d` pixels away, and
 * the fragment the PICA then interpolates at screen point p carries the
 * polygon's attributes at p + d, with the geometry exactly where it was.
 *
 * `d` is in DS pixels, the same on both axes as the offset it compensates:
 * with the geometry at offset h the fragment for pixel (px, py) samples the
 * polygon at (px + 1/2 - h), and the DS sampled at px, so d = h - 1/2.
 *
 * Returns 1 when the three vertices were rewritten, 0 when they were left:
 * a sliver under a quarter of a pixel of area has no usable plane, and a
 * shift that would take 1/w to zero or past it is refused rather than
 * handed to the divide. The screen position of every vertex is unchanged
 * to the float, which the self-test asserts; what moves is w, and x, y, z
 * with it so x/w, y/w and the depth's plane stay put.
 */
int pica3d_shift_attributes(struct pica3d_vertex v[3], int surfW, int surfH,
                            double dx, double dy);

/* Self-test, the same shape every model in this port carries. */
int pica3d_selftest(int *ranOut);

#endif /* POKEPLATINUM_3DS_PICA3D_H */
