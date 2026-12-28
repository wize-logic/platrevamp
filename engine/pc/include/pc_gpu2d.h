/*
 * The 2D engines' background and sprite layers.
 *
 * This is the renderer pc/include/pc_video.h reserves a slot for. It reads
 * guest state only -- the two register blocks at 0x04000000 and 0x04001000,
 * palette RAM, and VRAM through the windows 3.1's model puts it in -- and
 * writes the two surfaces pc_video_surface() hands out. Nothing here is
 * reachable from the game: the game writes registers, and this reads them.
 *
 * WHAT IT COVERS AND WHAT IT DOES NOT. Backgrounds: text, affine, extended
 * (mixed, 256-colour bitmap, direct-colour bitmap) and the large bitmap, at
 * every size, with the scroll registers, the character and screen bases, the
 * 4bpp/8bpp split, the extended palettes and priority. Sprites: 128 read out
 * of OAM per scanline, both character mappings and all four 1D boundaries, all
 * sixteen shape/size pairs, 16- and 256-colour tiles with standard and
 * extended palettes, the three bitmap-sprite mappings and the reserved fourth,
 * rotation and scaling with the double-size box, both flips, and priority
 * against both the other sprites and the backgrounds -- the OBJ layer is
 * interleaved *between* the backgrounds at each priority rather than composed
 * on top of them.
 *
 * The window, blend and mosaic units are all here now, and so is the 3D layer:
 * BLDCNT and MOSAIC are read, DISPCNT's three window-enable bits gate a real
 * window unit, the OBJ-window mask feeds it, and BG0-as-3D draws the
 * rasterizer's output. The composite keeps the second-from-top layer blending
 * needs, because that costs one store and saves a rewrite.
 *
 * The window registers and the four BG scroll registers are read ONE LINE AT A
 * TIME, because those are what an HBlank callback rewrites between scanlines
 * and two effects in this game do: the overworld's poison ripple shifts the 3D
 * layer, and the encounter's screen slice moves its window and flips the enable
 * bits down the screen (pc/include/pc_hblank.h). The rest of DISPCNT is still
 * settled once a frame -- the display mode, the VRAM block and the two bases
 * decide things engine_begin() caches, and nothing asks for those to move
 * mid-frame.
 *
 * ONE FRAME AT A TIME, WHICH IS 2.6.3's CONTRACT AND ALSO A LIMIT. The
 * renderer runs once per frame, at VBlank, and sees one register state, so a
 * game that changes a scroll register on an HBlank interrupt gets the value it
 * ended the frame with rather than a different one per scanline. The scanline
 * structure is still here -- the affine reference points advance by BGxPB and
 * BGxPD per line exactly as the hardware's do -- so what is missing is only the
 * mid-frame *write*, and it is the next thing to want.
 *
 * WHAT TRAPS RATHER THAN GUESSING. DISPCNT's main-memory display mode (3) has
 * no display FIFO behind it here, and its BG0-as-3D bit has no 3D engine, so
 * both abort with a message naming the register rather than drawing something
 * plausible. A wrong picture that looks right is the expensive kind of defect;
 * see MIi_UncompressBackward, which this follows.
 */

#ifndef POKEDIAMOND_PC_GPU2D_H
#define POKEDIAMOND_PC_GPU2D_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Install the renderer with pc_video_set_renderer(). Called from pc_main.c
 * after armrec_mem_init(), because reading a register before guest memory
 * exists is a fault rather than a zero.
 */
void pc_gpu2d_install(void);

/*
 * Render one frame into the two surfaces. This is what gets installed; it is
 * exposed so a test can drive it without a frame loop, which is how
 * pc/tests/test_bg.c replays melonDS's sweep.
 */
void pc_gpu2d_render(uint64_t frame);

/*
 * The last two steps this engine applies to every pixel it shows: the
 * MASTER_BRIGHT fade for the engine whose register is passed, then the
 * six-to-eight-bit expansion. Exposed for the wide margins, which are drawn
 * by the rasterizer rather than composed here and must end up on the same
 * curve — a fade has to dim the whole width or the seam appears the moment
 * the screen fades. `bgr6` is a rasterizer pixel, six bits a channel with
 * blue high; the result is 0x00RRGGBB.
 */
uint32_t pc_gpu2d_present_px(uint32_t bgr6, uint16_t master_bright_reg);

/*
 * The presenter's word for a frame whose 3D layer a shader composes (keep
 * mode, pc_gpu3d_combine.h): MASTER_BRIGHT in bits 0-15 as the register
 * holds it, and with PC_VIEW_DEPTH=8 bit 31 set and the fade's brightness in
 * 1/128ths, plus 2048, in bits 16-27 -- the value pc_gpu2d_present_px fades
 * by. Without depth 8 it is the register alone, so a shader reading only the
 * low half draws exactly what it drew before.
 */
uint32_t pc_gpu2d_present_word(uint16_t master_bright_reg);

/*
 * The brightness a screen fade means this frame, finer than the register can
 * say. A fade (own/compat/screen_fade_funcs.c) keeps its brightness in
 * 1/128ths and writes only the integer to MASTER_BRIGHT, holding each step
 * for framesPerStep frames; it calls this every frame
 * with that value leaned toward the next step's, so each written value lands
 * on exactly the frame the game writes it and the fade lasts as long as it
 * did. `engine` is 0 for the main engine (GX_), 1 for the sub (GXS_);
 * brightness is the register's -16..16 times 128: `written` the value the
 * task last truncated into the register, `shown` the one to draw. Used only
 * with PC_VIEW_DEPTH=8, and only on a frame whose register still holds
 * `written`'s integer -- anything else that writes the register wins.
 */
void pc_gpu2d_fade_hint(int engine, int written, int shown);

/*
 * The high-resolution 3D path's way in -- pc/src/pc_view.c's compose.
 *
 * pc_gpu2d_set_hd() arms the recording: at a scale above 1 this engine writes
 * down, per native pixel of engine A, whether the 3D layer is what shows
 * there and the two-deep stack the blend unit had under it. Off, nothing is
 * recorded and nothing is paid.
 *
 * pc_gpu2d_hd3d_covers() answers the first question for a native pixel.
 * pc_gpu2d_hd3d_row() answers the second for a whole rendered row of the
 * panel: `src` is the rasterizer's row at S samples per native pixel, `dst`
 * already holds the replicated native pixels, and every sub-pixel the 3D
 * layer is showing at is overwritten with what the DS's blend unit and
 * master brightness would have made of it -- including the ones no polygon
 * reaches, which come out as the 2D stack composed with BG0 off. Everything
 * else is left as the caller replicated it. Valid until the next frame is
 * composed.
 */
void pc_gpu2d_set_hd(int scale);

/* The next frame will not be shown: do not compose it, unless it captures. */
void pc_gpu2d_skip_next(void);

/*
 * Called for each engine (0 is A) whose layers were just composed to its
 * screen, before the guest runs again. pc_gpu2d_layers() then draws the same
 * frame without its sprites: 256 x 192 of 0x00RRGGBB, brightness and all.
 * engine/own/compat/ds_check.c holds the 2D renderer to that.
 */
typedef void (*pc_gpu2d_observer_fn)(int engine);
void pc_gpu2d_set_observer(pc_gpu2d_observer_fn fn);
void pc_gpu2d_layers(int engine, uint32_t *out);

/*
 * Asked to draw each engine's screen before this renderer does: 1 when it put
 * the finished picture in `out`, 256 x 192 of 0x00RRGGBB, or 0 to leave it to
 * this one. `brightness` is the screen's, -2048 black to 2048 white, as fine as
 * PC_VIEW_DEPTH asks. Not called for a screen that is being captured.
 */
typedef int (*pc_gpu2d_drawer_fn)(int engine, int brightness, uint32_t *out);
void pc_gpu2d_set_drawer(pc_gpu2d_drawer_fn fn);

int pc_gpu2d_hd3d_covers(int x, int y);
void pc_gpu2d_hd3d_row(int y, int s, const uint32_t *src, uint32_t *dst,
                       uint16_t mb);

/*
 * The recording handed out whole, for a presenter that runs the blend unit
 * itself (pc_gpu3d_gl.h keep mode). pc_gpu2d_hd3d_record(1) arms the
 * recording whatever the scale; pc_gpu2d_hd3d_export() copies it out after
 * a frame is composed: per native pixel of engine A the two layers under
 * the 3D (u1, u2: 0x00BBGGRR at six bits with the flag byte, 192*256 each),
 * the status byte (bit 0: the 3D layer is on top; bit 1: the window admits
 * colour effects), and per line the blend registers as four words
 * (blendcnt, eva, evb, evy; 192*4). 0 when nothing is recorded.
 */
void pc_gpu2d_hd3d_record(int on);
int pc_gpu2d_hd3d_export(uint32_t *u1, uint32_t *u2, uint8_t *st,
                         uint32_t *bl);

/* The recording for a drawer to fill in, for every pixel: u1, u2 and st as the
 * export has them. The blend registers are written down here. 0 when nothing
 * is being recorded. */
int pc_gpu2d_hd3d_open(uint32_t **u1, uint32_t **u2, uint8_t **st);

/* The five ways a 3D pixel can win or lose its native pixel, built by hand
 * because a played game reaches three of them almost never. Runs from
 * --selftest; 1 is pass. */
int pc_gpu2d_hd3d_selftest(void);

#ifdef __cplusplus
}
#endif

#endif /* POKEDIAMOND_PC_GPU2D_H */
