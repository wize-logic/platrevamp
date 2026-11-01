/*
 * pc/include/pc_gpu3d_gl.h -- the 3D layer's second producer (PERF_3D.md
 * Phase 5), behind the seam pc_gpu3d_soft_defer() already cut.
 *
 * THE SEAM IS A QUESTION, NOT AN UPLOAD, the same shape the 3DS port proved
 * on real silicon (3ds/src/3ds_layer3d.h): vblank records that a frame is
 * due, and whichever producer is selected answers the line reads. The
 * consumers -- pc_gpu3d_soft_line()'s native point-sample and the HD
 * compose's fine grid -- must not know which renderer answered, so a GPU
 * producer renders offscreen IN THIS PROCESS and lands the same pixels in
 * the same buffers. Nothing crosses the view channel that did not before.
 *
 * WHICH PRODUCER ANSWERS is PC_GPU3D (--gpu3d), read once at start-up:
 *
 *   soft   pc/hw/pc_gpu3d_soft.c rasterizes -- the default, the oracle,
 *          and the ship path on every host, forever (a settled
 *          decision: "any PC" includes machines whose driver is the problem)
 *   gl     the offscreen GPU path -- a spike with kill criteria chosen in
 *          PERF_3D.md 5.5 before it existed. Refused, with a printed line
 *          and the run staying soft, whenever the context cannot be had.
 *
 * The selection is start-up-only on purpose: the rasterizer's buffers, the
 * page shape and every instrument's assumptions are fixed before guest code
 * runs, and a mid-run producer swap is a class of bug nothing here needs.
 */

#ifndef POKEPLATINUM_PC_GPU3D_GL_H
#define POKEPLATINUM_PC_GPU3D_GL_H

#include <stdint.h>

struct PcGxPolygon;

/*
 * Read PC_GPU3D and try to bring the selected producer up. Returns 0 when
 * the run stays soft (unset, "soft", or "gl" refused -- the refusal prints
 * its reason once), 1 when the gl producer is live, and -1 when the value
 * is not a producer at all (the caller owns the usage error, the way it
 * does for --hd3d).
 */
int pc_gpu3d_gl_select(void);

/* Whether the gl producer answers this run's frames. */
int pc_gpu3d_gl_active(void);

/*
 * Draw one latched frame with the gl producer and land its pixels in the
 * rasterizer's own rows. Called from render_frame_now() after the latch,
 * with the published polygon list. Returns the polygon count drawn (>= 0)
 * -- the frame is landed and the software rasterizer must NOT run -- or
 * -1 for a frame this renderer refuses (shadow polygons, a non-modulate
 * shading mode, fog, the clear image, mixed depth modes, a texture past
 * the converter, overflow): the caller rasterizes in software, which is
 * the fallback's whole design, and the refusal is counted for the exit
 * report.
 */
int pc_gpu3d_gl_frame(struct PcGxPolygon **polys, int npolys);

/*
 * The landing strip, owned by pc_gpu3d_soft.c because the buffers are its
 * statics: visible row `y` of the render grid, mutable, and the grid's
 * size (width includes the wide margins, both axes carry the HD scale).
 * Valid between the frame's latch and its end -- the same window every
 * other producer-facing export keeps.
 */
uint32_t *pc_gpu3d_gl_row(int y);
int pc_gpu3d_gl_grid_w(void);
int pc_gpu3d_gl_grid_h(void);

/*
 * KEEP MODE: THE PICTURE STAYS ON THE GPU. The contract above lands every
 * frame in the rows, and on a phone that landing is the frame: at 4x the
 * readback is 21 ms of wall clock with the CPU idle (RG556, 2026-09-12),
 * so a producer that draws for nothing still loses half its frames. A
 * presenter in THIS process -- the Android app's window, on the same EGL
 * display -- can opt out of the landing before the producer's first frame:
 *
 *   pc_gpu3d_gl_keep(1)
 *
 * From then on a frame the producer draws is not read back. It lives in
 * one of three textures, each exported once as an EGLImage the presenter
 * binds in its own context, and a fence per frame orders the producer's
 * draw before the presenter's sampling; the presenter gives a slot back
 * with a fence of its own so the producer never draws into a texture
 * still on screen. For such a frame the rasterizer's rows are EMPTY --
 * every native reader sees a 3D layer that drew nothing -- the 2D engine
 * records what the blend unit would have needed (pc_gpu2d_hd3d_export),
 * and the presenter runs the blend unit itself, in a shader.
 *
 * A frame goes back to the rows, today's path exactly, when the producer
 * refuses it and when DISPCAPCNT captures it (the capture reads the native
 * 3D line), which is why pc_gpu3d_gl_kept() answers PER FRAME: the slot
 * the frame just rendered lives in, or -1 for a frame in the rows. Keep is
 * refused, with a line, on a display without the image and sync
 * extensions, and beside the diff instrument, which needs the rows.
 */
int pc_gpu3d_gl_keep(int on);
int pc_gpu3d_gl_kept(void);

struct pc_gpu3d_gl_kept {
    int slot, w, h;          /* the slot and the grid ITS frame was drawn at */
    void *image;             /* EGLImageKHR of the slot's texture         */
    void *fence;             /* EGLSyncKHR: the draw is done when it fires */
    unsigned serial;         /* moves when the images were remade (grid)   */
    unsigned frame;          /* the producer's count of the frame it holds */
};

/*
 * A GRID THAT MOVES DOES NOT EMPTY THE RING. The images for a new grid are
 * made beside the old ones, and the old frames stay acquirable -- with the
 * old grid in w and h and the old serial -- until the first frame at the new
 * grid is published, so a presenter never asks in between and gets nothing.
 * w and h are therefore the acquired frame's own, never "the grid now": a
 * presenter derives its scale from them (h / 192 is exact) rather than from
 * a page that may have been composed at the other grid.
 *
 * The serial of the frame this one kept, for the page to carry beside
 * pc_gpu3d_gl_kept()'s slot, so acquire_slot() can name it; 0 for a frame in
 * the rows.
 */
unsigned pc_gpu3d_gl_kept_serial(void);

/*
 * The presenter's half, callable from its own thread: take the latest kept
 * frame -- the producer will not draw into that slot until it is given
 * back -- and give it back with a fence the presenter created after its
 * last use (or NULL to trust the producer's own ordering). 0 from acquire
 * means nothing is kept: the frame is in the rows, take the other path.
 * The display both sides share is the producer's.
 */
int pc_gpu3d_gl_acquire(struct pc_gpu3d_gl_kept *out);
/* The same for the slot a page names (its hd3d_slot, with the serial the
 * page carried): 1 and held while that slot still holds that frame, 0 when
 * the producer has moved on -- take the latest then. The presenter that
 * combines a page with the latest frame instead shows a map one frame
 * ahead of the sprites whenever the producer publishes first. */
int pc_gpu3d_gl_acquire_slot(int slot, unsigned serial,
                             struct pc_gpu3d_gl_kept *out);
void pc_gpu3d_gl_release(int slot, void *fence);
void *pc_gpu3d_gl_display(void);

/*
 * THE CHECK (PC_GPU3D_KEEP_CHECK=1, with keep): every kept frame is ALSO
 * landed in the rows, so the CPU compose still has its oracle, and the
 * presenter's combine shader (pc_gpu3d_combine.h) is drawn here, in the
 * producer's own context, from the same page block the presenter would
 * read; the two pictures are compared byte for byte and the tally printed
 * every 300 frames and at exit. pc_gpu3d_gl_kept_landed() says the rows
 * are valid for a kept frame (only under the check). The publisher calls
 * the check after it has composed the oracle; `oracle` is pw*rs x 192*rs
 * words of 0x00RRGGBB, the rest is the page's kept-3D block and pix[0].
 */
int pc_gpu3d_gl_kept_landed(void);

/*
 * BACKGROUND: the app's window is not on screen (the activity is paused) but
 * the run goes on -- an online session keeps its game logic ticking. While
 * on, the producer draws nothing on the GPU: no shadow pass, no frame drawn
 * and none published. Each frame is still ANSWERED as drawn, so the
 * software rasterizer does not take the work over on the CPU; the rows keep
 * whatever they last held and, in keep mode, the frame names the last
 * published slot, so a presenter that comes back before the next real frame
 * shows the last picture rather than none. Off draws again from the next
 * frame. Callable from any thread; the producer reads it once a frame. A run
 * that never calls it is unchanged.
 */
void pc_gpu3d_gl_set_background(int on);

void pc_gpu3d_gl_combine_check(const uint32_t *pix, unsigned pw,
                               const uint32_t *u1, const uint32_t *u2,
                               const uint8_t *st, const uint32_t *bl,
                               const uint32_t *ofs, unsigned mb,
                               const uint32_t *oracle);

#endif /* POKEPLATINUM_PC_GPU3D_GL_H */
