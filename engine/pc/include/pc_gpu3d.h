/*
 * The geometry engine.
 *
 * The DS's 3D pipeline is two units. This is the front one: it takes a stream
 * of geometry commands, keeps four matrix stacks, transforms and lights
 * vertices, assembles them into polygons, clips those against the view volume
 * and leaves the survivors in polygon and vertex RAM. The back one -- the
 * rasterizer that turns that list into pixels -- is 5.2 and is not here.
 * pc_gpu3d_render_polygons() is the seam between them, and it is the same seam
 * the hardware has: a double-buffered polygon list that SWAP_BUFFERS flips.
 *
 * WHERE COMMANDS COME FROM, WHICH IS THE PART THAT IS NOT MELONDS'S PROBLEM.
 * On hardware every write to 0x04000400-0x040005CB pushes a command or a
 * parameter. Identity mapping (settled decision 1) makes those addresses plain
 * memory here, so a store to one lands in the mapped I/O page and the next
 * store to the same address overwrites it -- which is exactly what a FIFO must
 * not do. Three producers therefore route into pc_gpu3d_write32() instead:
 *
 *   - recompiled assembly, through ARM_ST32/16/8's ARMREC_GX_HOOK form. Total
 *     and exact, because the store carries both the address and the value.
 *     This is the path the game's 22,000 untranslated functions take.
 *   - decompiled C, through pc/include/registers.h's redefinition of the
 *     reg_G3_* macros. A macro cannot run code *after* an assignment through
 *     it (the same wall 3.1's VRAMCNT hook hit and 2.6.8 recorded), so the
 *     pointer these hand back is a staging word and the command is committed
 *     by the *next* access -- see armrec_gx_port() in tools/armrec/armrec_rt.h.
 *   - DMA with 0x04000400 as its destination, which is how the SDK's
 *     MI_dma_gxcommand.c sends a display list. pc/src/pc_dma.c routes it.
 *
 * The staging word costs one thing and it is worth knowing about: a caller
 * that takes the port's *address* and stores through it repeatedly stages one
 * word and loses the rest. Six functions in the SDK do exactly that, all in
 * arm9/lib/NitroSDK/src/GX_g3_util.c, and the case cannot be hooked in C at
 * all. Two things follow, and 7.0.1 is where the second was paid for:
 *
 *   - it is made loud rather than silent -- a parameter arriving for a
 *     different command while a multi-parameter one is still incomplete
 *     aborts by name, which is what found this at frame 1122;
 *   - and those six are supplied by pc/src/pc_gx_g3_util.c instead, through
 *     PC_OVERRIDES, with each store routed by pc_gx_store() below.
 *
 * The list of files that take a port's address at all is re-derived every run
 * by test_gpu3d in pc/tests/run_tests.py (KNOWN_CACHED), which is where it has
 * always lived: this comment and the one in pc/include/registers.h both said
 * "pc/Makefile's GX_CACHED_PORT_SRCS" from 5.1 to 7.0.1 and no such variable
 * was ever added.
 *
 * SYNCHRONOUS, WHICH IS SETTLED DECISION 35 AND IS ALSO WHAT 2.10 DID FOR DMA.
 * A command executes when its last parameter is written, in full, before the
 * store returns. There is no cycle model, so the FIFO is never full and the
 * engine is never busy: GXSTAT reads back "empty, idle" and the SDK's
 * `while (reg_G3X_GXSTAT & 0x8000000)` spins exit at once. What that gives up
 * is the FIFO interrupt and the "less than half full" DMA trigger; both are
 * modelled as "always ready", which is the only answer a machine with no
 * timing has.
 *
 * WHAT IS MODELLED AND WHAT IS NOT. Modelled: MTX_MODE and all four stacks
 * with their push/pop/store/restore/identity/load/mult/scale/translate and the
 * overflow bit; the clip matrix and its result window; BEGIN/END_VTXS, all six
 * vertex forms, strips and quads with their vertex reuse; NORMAL, TEXCOORD and
 * the three texture-coordinate transform modes; the four lights, the material
 * colours, the shininess table and the whole lighting sum; culling; clipping
 * against all six planes; the viewport transform, the W-normalisation, the
 * depth and the zero-dot-W rejection; POS_TEST, VEC_TEST and BOX_TEST; and
 * SWAP_BUFFERS with the translucent split and the Y-sort. Not modelled:
 * anything the rasterizer owns -- textures, fog, edge marking, the clear
 * image, toon and the alpha test -- which stay plain memory until 5.2.
 *
 * DERIVED FROM MELONDS. See pc/hw/pc_gpu3d.c's header and pc/hw/README.md;
 * settled decision 31 says why it is C here rather than their C++ linked in.
 */

#ifndef POKEDIAMOND_PC_GPU3D_H
#define POKEDIAMOND_PC_GPU3D_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The command window. 0x04000400-0x0400043F is the packed FIFO port and
 * 0x04000440-0x040005CB is one address per command; the status and result
 * registers run to 0x040006A3. One window covers all of it because the hook
 * that has to see a store is the same hook either way. */
#define PC_GX_IO_BASE   0x04000400u
#define PC_GX_IO_END    0x040006A4u

#define PC_GX_FIFO_BASE 0x04000400u
#define PC_GX_FIFO_END  0x04000440u
#define PC_GX_CMD_BASE  0x04000440u
#define PC_GX_CMD_END   0x040005CCu

/* Vertex and polygon RAM, as the hardware sizes them. */
#define PC_GX_MAX_VERTICES 6144
#define PC_GX_MAX_POLYGONS 2048

/*
 * A vertex as the geometry engine leaves it. `Position` is the clip-space
 * coordinate the clipper worked in; `FinalPosition` is the screen pixel the
 * viewport transform produced; `FinalColor` is the 6-bit-per-channel colour
 * 5.2 interpolates. Field names follow melonDS's so that the two can be
 * compared field by field without a translation table in the middle.
 */
typedef struct PcGxVertex {
    int32_t  Position[4];
    int32_t  Color[3];
    int16_t  TexCoords[2];
    uint8_t  Clipped;
    int32_t  FinalPosition[2];
    int32_t  FinalColor[3];
    /* For a lighting pass in a producer (pc_gpu3d_gl.c): the vertex after
     * the position matrix (view space, fx32), the normal after the
     * direction matrix (view space, 1.9 fixed), and whether the colour
     * above came from the lighting equation or from a COLOR command. The
     * rasterizer never reads these. */
    int32_t  ViewPos[3];
    int16_t  Normal[3];
    uint8_t  Lit;
} PcGxVertex;

typedef struct PcGxPolygon {
    PcGxVertex *Vertices[10];
    uint32_t NumVertices;

    int32_t  FinalZ[10];
    int32_t  FinalW[10];
    uint8_t  WBuffer;

    uint32_t Attr;
    uint32_t TexParam;
    uint32_t TexPalette;

    uint8_t  Degenerate;
    uint8_t  FacingView;
    uint8_t  Translucent;
    uint8_t  IsShadowMask;
    uint8_t  IsShadow;

    int      Type;                /* 0 = polygon, 1 = line */

    uint32_t VTop, VBottom;
    int32_t  YTop, YBottom;
    int32_t  XTop, XBottom;
    uint32_t SortKey;

    /* The material and the four lights as they stood when the polygon was
     * submitted, five bits each; the light directions are view-space, 1.9
     * fixed, and point at the light. Attr bits 0..3 say which lights are
     * on. For a lighting pass; the rasterizer never reads them. */
    uint8_t  MatDiffuse[3];
    uint8_t  MatAmbient[3];
    uint8_t  MatSpecular[3];
    uint8_t  MatEmission[3];
    uint8_t  UseShininess;
    int16_t  LightDir[4][3];
    uint8_t  LightColor[4][3];
    uint8_t  Lamp;            /* pc_gpu3d_lamp_material's kind at submit */
} PcGxPolygon;

/*
 * The rendering registers, as they stood when the last frame started.
 *
 * These live outside the command window, so identity mapping leaves them as
 * plain guest memory and no store to one is hooked -- see settled decision 36.
 * pc_gpu3d_vblank() reads them out of guest memory and applies the masks the
 * hardware applies at write time, at the same point upstream latches its own
 * `Render*` shadows; the rasterizer reads only this copy, so a store made
 * halfway through a frame takes effect at the next frame like hardware's.
 *
 * `FogOffset` is already multiplied by 0x200 and `FogDensityTable` is already
 * the 34-entry form the interpolation indexes, both as upstream leaves them.
 */
typedef struct PcGxRenderRegs {
    uint32_t DispCnt;
    uint32_t AlphaRef;
    uint16_t ToonTable[32];
    uint16_t EdgeTable[8];
    uint32_t FogColor;
    uint32_t FogOffset;
    uint32_t FogShift;
    uint8_t  FogDensityTable[34];
    uint32_t ClearAttr1;
    uint32_t ClearAttr2;
} PcGxRenderRegs;

const PcGxRenderRegs *pc_gpu3d_render_regs(void);

/* Put the engine in its power-on state. Called from pc_gpu3d_install(). */
void pc_gpu3d_reset(void);

/*
 * Wide rendering: widen the horizontal field of view so `width` columns
 * carry real world instead of 256, leaving the centre 256 pixel-identical
 * to a native render. 0 or 256 returns to native. Set once at startup,
 * before guest code runs; the rasterizer picks the width up through
 * pc_gpu3d_soft_set_width(), and only the viewer channel ever shows the
 * margins -- every instrument (frame dumps, the differential trace) reads
 * the native centre.
 */
/* Draw every polygon from both sides (shadow volumes excepted) while on;
 * for a camera the maps were not authored for. */
void pc_gpu3d_two_sided(int on);
/* Stand the maps' leant-back see-through cards upright, facing the eye;
 * (southX, southZ) is world south in the camera's level view space and
 * (pitchSin, pitchCos) the camera's look up from level, all 1.0 = 4096. */
void pc_gpu3d_stand_cards(int on, int32_t southX, int32_t southZ, int32_t pitchSin, int32_t pitchCos);
void pc_gpu3d_set_wide(int width);
int  pc_gpu3d_wide_width(void);

/* True high-resolution 3D: rasterize at `scale` times the pixels on both
 * axes, field of view unchanged, nothing game-visible changed. The
 * rasterizer picks it up through pc_gpu3d_soft_set_scale(); anything outside
 * 1..PC_GPU3D_HD_MAX is refused back to native rather than clamped, because
 * a scale the rasterizer will not honour is a picture the two halves
 * disagree about. The same ceiling is spelled PC_VIEW_HD_MAX on the channel
 * side, where it also sizes the published page. */
/*
 * 4. Two things had to be sized from the surface rather than from the DS
 * before this could move off 2: the coordinate fields (hd_masks(), in
 * pc_gpu3d.c) and the polygon sort key (submit_polygon(), same file). The
 * second is the one that bit -- eight bits of Y with the translucent flag
 * above them, which at 4x let a Y overrun the flag and sorted translucent
 * polygons in among the opaque ones, so the ground painted over every
 * character's drop shadow.
 *
 * What holds it at 4 now is fill rate: the rasterizer does N^2 the pixel
 * work, and no machine this has run on holds 60 fps past it.
 */
#define PC_GPU3D_HD_MAX 4
void pc_gpu3d_set_hd(int scale);
int  pc_gpu3d_hd_scale(void);
/* The scale the current render list was projected at: pc_gpu3d_hd_scale()
 * as it stood when that list was swapped in, 0 before any swap. Differs
 * from the live scale only after a runtime change, until the game's next
 * SWAP_BUFFERS brings a list projected at the new one. */
int  pc_gpu3d_render_hd(void);

/*
 * Install the engine: reset it and arm the hook the recompiled and decompiled
 * halves reach it through. Called from pc_main.c after armrec_mem_init(),
 * because the model reads POWCNT1 out of guest memory and doing that before
 * the mapping exists is a fault rather than a zero.
 */
void pc_gpu3d_install(void);

/* Whether pc_gpu3d_install() has run. The hook is a no-op before it does, so
 * a test that drives registers without the engine gets plain memory. */
int pc_gpu3d_installed(void);

/* A store into the command window. `size` is 1, 2 or 4 bytes. */
void pc_gpu3d_write(uint32_t addr, uint32_t val, int size);

/* A load from the status or result window. Returns the value; `*handled` is
 * set to 0 for an address the engine does not own, which reads as memory. */
uint32_t pc_gpu3d_read(uint32_t addr, int size, int *handled);

/*
 * Commit the words staged by armrec_gx_port(). Every other entry point calls
 * this first; it is exposed because pc_video.c calls it at the frame boundary,
 * where there may be no further access to trigger it.
 */
void pc_gpu3d_flush(void);

/* The two halves of the decompiled-C path, reached through armrec_gx_port()
 * and armrec_gx_reg(); armrec_rt.c has weak no-ops so a build without this
 * file still links. */
uint32_t *pc_gpu3d_stage(uint32_t addr);
void pc_gpu3d_refresh_regs(void);

/* A store through a pointer armrec_gx_port() handed out, for pc/src/pc_gx.c's
 * transcriptions of the SDK's assembly FIFO senders. 0 if `dst` is neither the
 * staging buffer nor the command window. */
int pc_gpu3d_store_through(void *dst, uint32_t v);

/*
 * ...and the store that goes with it, spelled once so that pc/src/pc_gx.c and
 * pc/src/pc_gx_g3_util.c cannot disagree about it. A destination that is
 * neither the staging buffer nor the command window is an ordinary store,
 * which is what pc/tests/test_cp_gx.c drives these with: ordinary buffers, so
 * the fixed-destination behaviour is observed rather than absorbed.
 */
static inline void pc_gx_store(volatile uint32_t *dst, uint32_t v) {
    if (!pc_gpu3d_store_through((void *)dst, v)) *dst = v;
}

/*
 * The frame boundary. SWAP_BUFFERS does not take effect when it is executed --
 * on hardware it waits for VBlank -- so this is where the polygon list becomes
 * the one the renderer sees and the geometry side starts a fresh bank.
 */
void pc_gpu3d_vblank(void);

/*
 * What the rasterizer has cost this run, in nanoseconds, timed whether or not
 * --bench asked. The pacer reads it: dropping a picture saves exactly this
 * plus the publish, and a frame that went over for some other reason is not
 * one a dropped picture can rescue. See pc_view.c.
 */
unsigned long long pc_gpu3d_render_ns(void);

/* The list 5.2 will draw: the polygons SWAP_BUFFERS published, in render
 * order (opaque first, then translucent, Y-sorted per SWAP_BUFFERS' flags). */
PcGxPolygon **pc_gpu3d_render_polygons(uint32_t *count);

/*
 * Shadow casters: every polygon the game submitted this frame, as it stood
 * BEFORE the clipper and the facing test -- the view-space corners, the
 * texel coordinates, the texture and the attribute word. A shadow pass
 * needs the whole scene, not the part of it inside the frustum: a building
 * just off the screen's edge casts across the street in view, and a
 * polygon the clipper cut at the frustum would cast a shadow that ends in
 * a straight line moving with the screen. Kept only while a producer has
 * asked (pc_gpu3d_casters), banked and published beside the polygon list;
 * the rasterizer never reads them and the vanilla frame is unchanged.
 */
#define PC_GX_MAX_CASTERS 12288

typedef struct PcGxCaster {
    int32_t  ViewPos[4][3];   /* view space, fx32 */
    int16_t  Tex[4][2];       /* 1/16 texel */
    uint32_t TexParam;
    uint32_t TexPalette;
    uint32_t Attr;
    uint8_t  N;               /* 3 or 4 */
    uint8_t  Lamp;            /* pc_gpu3d_lamp_material's kind at submit;
                                 also on PcGxPolygon, appended, for a
                                 producer's material atlas view */
} PcGxCaster;

void pc_gpu3d_casters(int on);
const PcGxCaster *pc_gpu3d_render_casters(uint32_t *count);

/*
 * The frame's anchor: the translation of the first matrix the game LOADED
 * into the position matrix after the last swap -- the field's camera, so
 * the world origin in view space. A shadow map fitted in view space slides
 * under the world as the camera walks; a producer snaps its fit to texel
 * steps against this so shadow edges hold still on the ground. Returns 0
 * when the frame loaded no such matrix.
 */
int pc_gpu3d_render_anchor(int32_t out[3]);

/*
 * The frame's camera: the whole of that first position matrix, fx32, 16
 * words in column order as the hardware holds them (its translation is the
 * anchor above). A producer maps a world position into view space with it.
 * Returns 0 when the frame loaded no such matrix.
 */
int pc_gpu3d_render_camera(int32_t out[16]);

/*
 * Whether the frame being rendered carries a NEW list. A frame with no
 * flush redraws the one before it, and the field draws at half the vblank
 * rate -- measured walking Jubilife, the list was new on 145 of 300
 * rendered frames -- so anything a producer paces in frames of its own
 * (a light held over the frames after it stops being drawn) counts twice
 * per step of the game unless it asks.
 */
int pc_gpu3d_render_fresh(void);

/*
 * A lamp among the polygons, for a producer's night (pc/src/pc_gpu3d_gl.c).
 * The town's street lamps are not props but part of the map chunk's own
 * model, under a material named for what it is (Jubilife's c1_lamp01, a
 * cave's dun_light, the Center's door light_a); the field watches those
 * names as a model draws (pc/src/pc_map_lamps.c, an NNS G3D material
 * callback set on every map and prop render object) and says here which
 * kind the polygons that follow belong to: 0 none, 1 a lamp lit by night,
 * 2 a light lit at every hour, 3 a lit window, 4 water, 5 a tree's crown
 * and 6 tall grass (the last two for the wind). Every polygon
 * submitted while a kind is set
 * carries it on its caster (PcGxCaster.Lamp); a material bind of any kind
 * clears it, so a model drawn without the watch never inherits one. The
 * rasterizer never reads it and the vanilla frame is unchanged.
 */
void pc_gpu3d_lamp_material(int kind);
/* The same kind held over a whole draw call that sends its own materials
 * and runs no callback (MapPropManager_RenderUsing1Mat1Shp): set before,
 * cleared after, it stands in for the material bind's answer. */
void pc_gpu3d_lamp_hold(int kind);

/*
 * Whether the scene on screen is under the sky. The field says so at each
 * map load (pc/patches/src/overlay005/fieldmap.c: an outdoor map header)
 * and takes it back when the map is torn down; a producer's sun shadow
 * (PC_GPU3D_LIGHT=full) is drawn on nothing else -- not a room, a cave, a
 * battle or the title. Nothing until the field speaks. Lives here rather
 * than in the producer because every build has this file and not every
 * build has a producer.
 */
void pc_gpu3d_scene(int sunlit);
int pc_gpu3d_scene_sunlit(void);

/*
 * The field's weather, as the game holds it (an OVERWORLD_WEATHER_* id,
 * include/constants/overworld_weather.h, already resolved from a map's
 * yearly table): the field says it every frame and 0 when it is torn
 * down, so a producer can lay what the weather does onto the ground under
 * it (PC_GPU3D_WEATHER). Clear (0) until the field speaks.
 */
void pc_gpu3d_weather(int weather);
int pc_gpu3d_scene_weather(void);

/*
 * The world's colour grade: what the host asks a producer to lay over the
 * 3D layer, before the 2D engine composes the screen over it -- so the
 * field takes it and the text and menus never do. Four numbers: g[0]
 * temperature (+ warm, - cool), g[1] tint (+ green, - magenta), both
 * holding the pixel's brightness; g[2] saturation (1 as drawn); g[3] lift
 * toward white (0 as drawn). NULL is none.
 *
 * The host says it every frame it wants one (platrevamp: the season and the
 * place, mods/platrevamp/src/platrevamp_grade.c), and the value is taken with
 * the polygon list at the swap, so a grade never lands on the frame before
 * the scene it was chosen for. The game itself never grades: with no host
 * this is none for ever. Only the gl producer draws it, with lighting on
 * (pc/src/pc_gpu3d_gl.c, PC_GPU3D_GRADE).
 */
void pc_gpu3d_grade(const float g[4]);
/* The grade the rendered list was taken with: 1 and the four numbers, or 0
 * for none. *spoke says whether any host has ever set one. */
int pc_gpu3d_render_grade(float out[4], int *spoke);

/* Live geometry-side counts, i.e. what RAM_COUNT reports. */
uint32_t pc_gpu3d_num_polygons(void);
uint32_t pc_gpu3d_num_vertices(void);

/*
 * Read-only views of the engine's own state, for tests. The matrices are 16
 * fixed-point words in column order, as the hardware holds them.
 */
const int32_t *pc_gpu3d_matrix(int which);   /* 0 proj, 1 pos, 2 vec, 3 tex */
const int32_t *pc_gpu3d_clip_matrix(void);
uint32_t pc_gpu3d_gxstat(void);

#ifdef __cplusplus
}
#endif

#endif /* POKEDIAMOND_PC_GPU3D_H */
