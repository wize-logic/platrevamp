/*
 * pc_hblank.h -- the register writes a frame makes BETWEEN its scanlines.
 *
 * The renderer composes a frame once, at VBlank, from one register state
 * (the note at the top of pc/hw/pc_gpu2d.c). A game that
 * changes a scroll register on an HBlank interrupt therefore got the value it
 * ended the frame with on every line, and every effect built that way drew
 * nothing at all: the poison ripple in the overworld
 * (src/overlay005/ov5_021EF4BC.c), the encounter's screen slice
 * (src/overlay005/encounter_effect.c), and the HBlank half of the screen fades.
 *
 * What was missing was never the write. reg_GX_DISPSTAT and reg_GX_VCOUNT are
 * plain memory here and the SDK's GX_HBlankIntr/GX_IsHBlank/GX_GetVCount are
 * inline reads of them, so arming the interrupt already "worked" -- but no
 * interrupt was ever delivered, so the callback that does the per-line writes
 * never ran, and the only value the renderer could see was the one the VBlank
 * handler left. This file delivers that interrupt and records what each line's
 * callback wrote, and the renderer reads the record instead of the register.
 *
 * WHY A RECORD AND NOT A MID-FRAME RENDER. Composing 192 times a frame would
 * be the other way to do it and is the wrong trade here: the renderer's cost is
 * per frame by design, the effects that want this write one small register
 * block, and a record keeps the whole mechanism out of the per-pixel path. The
 * cost of a frame with no HBlank callback registered is one predictable branch.
 */

#ifndef POKEPLATINUM_PC_HBLANK_H
#define POKEPLATINUM_PC_HBLANK_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The eight u16 of one engine's BGxOFS block, in register order:
 * BG0HOFS, BG0VOFS, BG1HOFS, BG1VOFS, BG2HOFS, ... BG3VOFS. The index a
 * caller wants is the one its own address arithmetic already names --
 * (0x010 + bg * 4) is index bg * 2, and (0x012 + bg * 4) is bg * 2 + 1. */
#define PC_HBLANK_BG_OFS 8

/* WIN0H, WIN1H, WIN0V, WIN1V, WININ, WINOUT -- 0x040 to 0x04B, six u16 in
 * register order, so (0x040 + n * 2) is index n. */
#define PC_HBLANK_WIN 6

/* Visible scanlines. The callbacks run for every one of them. */
#define PC_HBLANK_LINES 192

/*
 * Deliver one frame's HBlank interrupts and record what they wrote.
 *
 * Called at the frame boundary, AFTER the VBlank handler and BEFORE the
 * render, which is where the port's frame already is (pc/src/pc_os_lite.c):
 * the handler has settled the state the frame is drawn from, and this adds the
 * per-line writes on top of it the way the scan-out would have.
 *
 * Does nothing, and records nothing, unless the game has a handler registered
 * and both IME and the HBlank bit of IE are set -- the same three conditions
 * OS_Halt checks before delivering a VBlank -- or has a DMA channel armed to
 * copy at every HBlank (MI_HBlankDmaCopy16/32, until MI_StopDma), which is how
 * the battle's waves and shakes scroll a layer.
 */
void pc_hblank_frame(void);

/*
 * Whether the frame just recorded holds any line that differs from the
 * registers as they stood before the pass. A renderer can skip its per-line
 * lookups entirely when this is 0, which is every frame of ordinary play.
 */
int pc_hblank_active(void);

/*
 * One BGxOFS value on one line. `engine` is 0 for A (the main screen) and 1
 * for B, `index` is 0..PC_HBLANK_BG_OFS-1 as described above, `line` is
 * 0..PC_HBLANK_LINES-1.
 *
 * The fallback is the live register, so a caller that does not know whether a
 * frame recorded anything still reads the right value and needs no branch: an
 * out-of-range line, an inactive frame and a line no callback touched all give
 * exactly what the register holds.
 */
uint16_t pc_hblank_bg_ofs(int engine, int index, int line);

/*
 * One window register on one line, and DISPCNT on one line. Same contract as
 * the scroll reader above, including the read-through fallback: the encounter's
 * screen slice moves its window and flips the enable bits line by line, so a
 * window unit that read them once a frame would mask the whole screen with
 * whichever line happened to be last.
 */
uint16_t pc_hblank_win(int engine, int index, int line);
uint32_t pc_hblank_dispcnt(int engine, int line);

/*
 * One line's own BG2/BG3 matrix and start, when a table copied at every HBlank
 * gives each line one: PA, PB, PC, PD, X, Y. `bg` is 0 for BG2, 1 for BG3.
 * Returns 0, and leaves `out` alone, on every other frame: the start is then
 * the frame's, stepped by PB and PD.
 */
int pc_hblank_affine(int engine, int bg, int line, int32_t out[6]);

/*
 * Called with each line's number before what follows that line runs, so with
 * the state that line is drawn from; and with the three below, which are no
 * line's number. For engine/own, whose scene is asked for beside the registers.
 */
#define PC_HBLANK_BEGIN (-1)
#define PC_HBLANK_END (-2)
#define PC_HBLANK_NONE (-3) /* the frame has nothing to deliver */
extern void (*pc_hblank_on_row)(int line);

/*
 * --selftest: the delivery and the record against the contract the renderers
 * read them through. Puts back every register, mask and handler it touches.
 */
int pc_hblank_selftest(void);

/*
 * Run one pass with `isr` in place of the game's handler and record what it
 * writes, skipping the IME/IE gate. It is the same pass the frame entry runs,
 * which is the point: a test that drove a copy would be proving something the
 * game never executes. Used by the renderers' own selftests, which need a
 * known per-line record and have no business reaching into the OS tables.
 */
void pc_hblank_drive(void (*isr)(void));

/*
 * The line the pass is delivering right now, or -1 outside one. GX_GetVCount()
 * says the same thing and is what a game reads; this is for a callback that is
 * not on the SDK's include chain, which is every one written inside the port.
 */
int pc_hblank_line(void);

#ifdef __cplusplus
}
#endif

#endif /* POKEPLATINUM_PC_HBLANK_H */
