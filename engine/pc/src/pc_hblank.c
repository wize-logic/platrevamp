/*
 * The HBlank interrupt, and the per-line register writes it carries.
 * The whole account of why this exists is in pc/include/pc_hblank.h.
 *
 * THE DELIVERY IS OS_Halt'S, ONE STEP DOWN. That function models VBlank by
 * raising the IF bit and calling the handler the game registered in the OS's
 * own table, so everything downstream is the SDK's machinery rather than a
 * model of it. This is the same three lines against OS_IE_H_BLANK, 192 times,
 * and it checks the same three conditions before it will deliver anything:
 * IME set, the source enabled in IE, and a handler actually registered.
 *
 * THE LINE A CALLBACK IS WRITING FOR IS THE NEXT ONE. On hardware the
 * interrupt fires when a line has finished scanning out, so what the callback
 * writes is latched for the line after it. The game's own code says so and is
 * the oracle: ov5_021EF634 reads GX_GetVCount(), adds one, and uses that as
 * the index into its 192-entry table. So the state before any callback runs is
 * line 0's, and the state after the callback at VCount y is line y+1's.
 *
 * THE REGISTERS GO BACK THE WAY THEY WERE. On hardware they would end the
 * frame holding the last line's write, but nothing here reads them expecting
 * that and several things read them expecting the settled frame state the
 * renderer is documented to draw from. Restoring keeps this file strictly
 * additive: with no callback registered the frame is bit-for-bit what it was
 * before this existed, and with one, the only thing that sees a mid-frame
 * value is a renderer that asked for it by line.
 */

#include <nitro.h>

#include <stdio.h>
#include <string.h>

#include "pc_hblank.h"

/* The two BGxOFS blocks, engine A then engine B. Named through the SDK's own
 * address macros rather than by arithmetic on a base, because those macros are
 * how the game reaches the same registers and are therefore correct on every
 * host this port has -- including the one where guest addresses are mapped
 * rather than identical. */
static volatile u16 *const sOfsBase[2] = {
    (volatile u16 *)REG_BG0HOFS_ADDR,
    (volatile u16 *)REG_DB_BG0HOFS_ADDR,
};

/* WIN0H, WIN1H, WIN0V, WIN1V, WININ, WINOUT -- 0x040 to 0x04B, in register
 * order. Here for the same reason the scroll block is: the encounter's screen
 * slice rewrites WINOUT and the enable bits line by line, so its mask travels
 * down the screen with its displacement (ScreenSliceEffect_HBlankCallback). */
static volatile u16 *const sWinBase[2] = {
    (volatile u16 *)REG_WIN0H_ADDR,
    (volatile u16 *)REG_DB_WIN0H_ADDR,
};

/* And DISPCNT, for its three window-enable bits alone as far as this record is
 * concerned -- but recorded whole, because it is one register and a reader
 * that wanted half of it would have to know which half was true. */
static volatile u32 *const sDispcntBase[2] = {
    (volatile u32 *)REG_DISPCNT_ADDR,
    (volatile u32 *)REG_DB_DISPCNT_ADDR,
};

static u16 sLine[2][PC_HBLANK_LINES][PC_HBLANK_BG_OFS];
static u16 sWin[2][PC_HBLANK_LINES][PC_HBLANK_WIN];
static u32 sDispcnt[2][PC_HBLANK_LINES];
/* BG2PA..BG3Y as each line has it, when a DMA writes the block every line. */
static u16 sAffine[2][PC_HBLANK_LINES][16];
static int sAffineLines[2];
static int sActive;
static int sCurrent = -1;

int pc_hblank_line(void)
{
    return sCurrent;
}

int pc_hblank_active(void)
{
    return sActive;
}

uint16_t pc_hblank_bg_ofs(int engine, int index, int line)
{
    if (engine < 0 || engine > 1 || index < 0 || index >= PC_HBLANK_BG_OFS) {
        return 0;
    }
    /* Everything that is not a recorded line answers with the register, so a
     * caller never has to ask whether this frame recorded anything. */
    if (!sActive || line < 0 || line >= PC_HBLANK_LINES) {
        return sOfsBase[engine][index];
    }
    return sLine[engine][line][index];
}

uint16_t pc_hblank_win(int engine, int index, int line)
{
    if (engine < 0 || engine > 1 || index < 0 || index >= PC_HBLANK_WIN) {
        return 0;
    }
    if (!sActive || line < 0 || line >= PC_HBLANK_LINES) {
        return sWinBase[engine][index];
    }
    return sWin[engine][line][index];
}

uint32_t pc_hblank_dispcnt(int engine, int line)
{
    if (engine < 0 || engine > 1) {
        return 0;
    }
    if (!sActive || line < 0 || line >= PC_HBLANK_LINES) {
        return sDispcntBase[engine][0];
    }
    return sDispcnt[engine][line];
}

void (*pc_hblank_on_row)(int line);

static void on_row(int line)
{
    if (pc_hblank_on_row != NULL) {
        pc_hblank_on_row(line);
    }
}

static volatile u16 *const sAffineBase[2] = {
    (volatile u16 *)REG_BG2PA_ADDR,
    (volatile u16 *)REG_DB_BG2PA_ADDR,
};

int pc_hblank_affine(int engine, int bg, int line, int32_t out[6])
{
    const u16 *r;
    int i;

    /* Line 0 comes before the first copy, so it has the frame's own. */
    if (engine < 0 || engine > 1 || !sActive || !sAffineLines[engine]
        || line < 1 || line >= PC_HBLANK_LINES) {
        return 0;
    }
    r = &sAffine[engine][line][bg * 8];
    for (i = 0; i < 4; i++) {
        out[i] = (s16)r[i];
    }
    for (i = 0; i < 2; i++) {
        u32 at = r[4 + i * 2] | (u32)r[5 + i * 2] << 16;
        out[4 + i] = (s32)(at << 4) >> 4;
    }
    return 1;
}

/*
 * A channel armed by MI_HBlankDmaCopy16/32: the source runs on from line to
 * line and the destination starts over. The registers are plain memory here,
 * so arming one was all that ever happened and nothing was copied.
 */
static vu32 *const sDma = (vu32 *)REG_DMA0SAD_ADDR;

static int dma_armed(int ch)
{
    const u32 want = MI_DMA_ENABLE | MI_DMA_TIMING_H_BLANK;

    return (sDma[ch * 3 + 2] & (MI_DMA_ENABLE | MI_DMA_TIMING_MASK)) == want;
}

static u32 dma_bytes(int ch)
{
    u32 cnt = sDma[ch * 3 + 2];

    return (cnt & 0x1FFFFF) * (cnt & MI_DMA_32BIT_BUS ? 4 : 2);
}

static int any_dma_armed(void)
{
    return dma_armed(0) || dma_armed(1) || dma_armed(2) || dma_armed(3);
}

static void run_dmas(int line)
{
    int ch;

    for (ch = 0; ch < 4; ch++) {
        if (dma_armed(ch)) {
            u32 bytes = dma_bytes(ch), at = sDma[ch * 3 + 1];

            memcpy((void *)(uintptr_t)at,
                   (const void *)(uintptr_t)(sDma[ch * 3] + line * bytes), bytes);
        }
    }
}

/* Whether a channel rewrites the whole of BG2's block, and so its start. */
static int affine_by_line(int e)
{
    u32 base = (u32)(uintptr_t)sAffineBase[e];
    int ch;

    for (ch = 0; ch < 4; ch++) {
        if (dma_armed(ch) && sDma[ch * 3 + 1] == base && dma_bytes(ch) >= 32) {
            return 1;
        }
    }
    return 0;
}

static void capture(int line)
{
    int e, i;

    for (e = 0; e < 2; e++) {
        for (i = 0; i < PC_HBLANK_BG_OFS; i++) {
            sLine[e][line][i] = sOfsBase[e][i];
        }
        for (i = 0; i < PC_HBLANK_WIN; i++) {
            sWin[e][line][i] = sWinBase[e][i];
        }
        sDispcnt[e][line] = sDispcntBase[e][0];
        for (i = 0; i < 16 && sAffineLines[e]; i++) {
            sAffine[e][line][i] = sAffineBase[e][i];
        }
    }
}

/*
 * One frame's worth of delivery, with `fn` as the handler. Split out so the
 * frame entry below and pc_hblank_drive() are the same code rather than two
 * spellings of it: what a test drives has to BE the pass, or it proves
 * something the game never runs.
 */
static void hblank_pass(void (*fn)(void))
{
    u16 saved[2][PC_HBLANK_BG_OFS];
    u16 savedWin[2][PC_HBLANK_WIN];
    u32 savedDispcnt[2];
    u16 savedAffine[2][16];
    u16 savedStat, savedVCount;
    int y, e, i;

    sActive = 0;
    on_row(PC_HBLANK_BEGIN);

    for (e = 0; e < 2; e++) {
        sAffineLines[e] = affine_by_line(e);
        for (i = 0; i < 16; i++) {
            savedAffine[e][i] = sAffineBase[e][i];
        }
        for (i = 0; i < PC_HBLANK_BG_OFS; i++) {
            saved[e][i] = sOfsBase[e][i];
        }
        for (i = 0; i < PC_HBLANK_WIN; i++) {
            savedWin[e][i] = sWinBase[e][i];
        }
        savedDispcnt[e] = sDispcntBase[e][0];
    }
    savedStat = reg_GX_DISPSTAT;
    savedVCount = reg_GX_VCOUNT;

    /* Line 0 is drawn from the state the VBlank handler left, since no
     * callback has run yet when the first line is scanned. */
    capture(0);

    for (y = 0; y < PC_HBLANK_LINES; y++) {
        /* What the callback reads while it runs: its own line number, and an
         * HBlank flag, because a callback may test GX_IsHBlank() before it
         * writes anything -- the poison ripple does exactly that. */
        sCurrent = y;
        reg_GX_VCOUNT = (u16)y;
        reg_GX_DISPSTAT = (u16)(savedStat | REG_GX_DISPSTAT_HBLK_MASK);

        /* Mirrored from OS_Halt, and OR rather than assigned so delivering an
         * HBlank does not clear the VBlank bit beside it. The same
         * write-1-to-clear modeling gap OS_Halt records applies: the IO window
         * is plain RAM, so an ack-write sets the bit here instead of clearing
         * it. Nothing reads IF yet. */
        reg_OS_IF |= OS_IE_H_BLANK;

        on_row(y);
        run_dmas(y);
        if (fn != NULL) {
            fn();
        }

        if (y + 1 < PC_HBLANK_LINES) {
            capture(y + 1);
        }
    }

    sCurrent = -1;
    reg_GX_DISPSTAT = savedStat;
    reg_GX_VCOUNT = savedVCount;

    /* Did any line actually end up different from the frame's own state? A
     * callback that writes the same value every line, or writes nothing at
     * all, leaves the renderer with nothing to look up and is told apart here
     * rather than 192 times in the per-pixel path. */
    for (e = 0; e < 2 && !sActive; e++) {
        sActive = sAffineLines[e];
        for (y = 0; y < PC_HBLANK_LINES && !sActive; y++) {
            if (sDispcnt[e][y] != savedDispcnt[e]) {
                sActive = 1;
                break;
            }
            for (i = 0; i < PC_HBLANK_BG_OFS; i++) {
                if (sLine[e][y][i] != saved[e][i]) {
                    sActive = 1;
                    break;
                }
            }
            for (i = 0; i < PC_HBLANK_WIN && !sActive; i++) {
                if (sWin[e][y][i] != savedWin[e][i]) {
                    sActive = 1;
                    break;
                }
            }
        }
    }

    for (e = 0; e < 2; e++) {
        for (i = 0; i < PC_HBLANK_BG_OFS; i++) {
            sOfsBase[e][i] = saved[e][i];
        }
        for (i = 0; i < PC_HBLANK_WIN; i++) {
            sWinBase[e][i] = savedWin[e][i];
        }
        sDispcntBase[e][0] = savedDispcnt[e];
        for (i = 0; i < 16; i++) {
            sAffineBase[e][i] = savedAffine[e][i];
        }
    }
    on_row(PC_HBLANK_END);
}

void pc_hblank_frame(void)
{
    OSIrqFunction fn = NULL;

    /* The same gate OS_Halt applies to VBlank. A game that has not armed the
     * source is not owed an interrupt, and asking for the handler first keeps
     * the ordinary frame -- which is every frame that is not playing one of
     * these effects -- at one load and two tests. */
    if ((reg_OS_IME & 1) && (reg_OS_IE & OS_IE_H_BLANK)) {
        fn = OS_GetIrqFunction(OS_IE_H_BLANK);
    }
    if (fn == NULL && !any_dma_armed()) {
        sActive = 0;
        on_row(PC_HBLANK_NONE);
        return;
    }
    hblank_pass(fn);
}

void pc_hblank_drive(void (*isr)(void))
{
    if (isr == NULL) {
        sActive = 0;
        return;
    }
    hblank_pass(isr);
}

/* ------------------------------------------------------------------ */
/* The selftest                                                        */
/* ------------------------------------------------------------------ */

/*
 * What this proves, and it is the whole contract the renderers rely on:
 *
 *  - the callback runs once per visible line, with its own line number in
 *    VCount and the HBlank flag set, because a real one reads both before it
 *    writes anything (ov5_021EF634 does exactly that);
 *  - a write lands on the NEXT line, which is the hardware's latch and the
 *    convention the game's own table indexing assumes;
 *  - line 0 keeps the state the frame began with, since no callback has run
 *    when the first line is scanned;
 *  - a register nobody wrote reads the same on every line;
 *  - both engines are recorded, not just the main one;
 *  - the registers are left exactly as they were found;
 *  - and a frame with no callback armed records nothing and answers every
 *    read with the live register, which is the fast path every ordinary frame
 *    takes.
 *
 * Runs from --selftest, before any guest code, and puts back everything it
 * touches: the two registers, IME/IE, and the handler slot.
 */

#define PROBE_A_OFS 0   /* engine A, BG0HOFS -- the 3D layer's scroll */
#define PROBE_B_OFS 2   /* engine B, BG1HOFS -- an ordinary text layer */
#define PROBE_WINOUT 5  /* engine A, WINOUT -- what the screen slice rewrites */

static u16 sProbeVCount[PC_HBLANK_LINES];
static u8 sProbeFlag[PC_HBLANK_LINES];
static int sProbeCalls;

static void probe_isr(void)
{
    int y = (int)GX_GetVCount();

    if (sProbeCalls >= 0 && sProbeCalls < PC_HBLANK_LINES) {
        sProbeVCount[sProbeCalls] = (u16)y;
        sProbeFlag[sProbeCalls] = GX_IsHBlank() ? 1u : 0u;
    }
    sProbeCalls++;

    /* Write for the line after this one, the way the ripple does -- and the
     * window block beside it, the way the screen slice does. */
    if (y + 1 < PC_HBLANK_LINES) {
        sOfsBase[0][PROBE_A_OFS] = (u16)((y + 1) & 0x01FF);
        sOfsBase[1][PROBE_B_OFS] = (u16)(0x0100 | ((y + 1) & 0x7F));
        sWinBase[0][PROBE_WINOUT] = (u16)(0x0200 | ((y + 1) & 0x3F));
        sDispcntBase[0][0] = (sDispcntBase[0][0] & ~0xE000u)
                           | (((y + 1) & 1) ? 0x2000u : 0u);
    }
}

int pc_hblank_selftest(void)
{
    OSIrqFunction savedFn = OS_GetIrqFunction(OS_IE_H_BLANK);
    u16 savedIme = (u16)reg_OS_IME;
    u32 savedIe = reg_OS_IE;
    u16 savedStat = reg_GX_DISPSTAT;
    u16 savedVCount = reg_GX_VCOUNT;
    u16 saved[2][PC_HBLANK_BG_OFS];
    u16 savedWin[2][PC_HBLANK_WIN];
    u32 savedDispcnt[2];
    const u16 base_a = 0x01F5, base_b = 0x0037, untouched = 0x0049;
    const u16 base_w = 0x02AA;
    int bad = 0, y, e, i;

    for (e = 0; e < 2; e++) {
        for (i = 0; i < PC_HBLANK_BG_OFS; i++) {
            saved[e][i] = sOfsBase[e][i];
        }
        for (i = 0; i < PC_HBLANK_WIN; i++) {
            savedWin[e][i] = sWinBase[e][i];
        }
        savedDispcnt[e] = sDispcntBase[e][0];
    }

    /* A frame with nothing armed records nothing and reads through. */
    OS_SetIrqFunction(OS_IE_H_BLANK, NULL);
    reg_OS_IME = 1;
    reg_OS_IE = savedIe | OS_IE_H_BLANK;
    sOfsBase[0][PROBE_A_OFS] = base_a;
    pc_hblank_frame();
    if (pc_hblank_active() != 0) {
        fprintf(stderr, "pc-hblank: a frame with no handler recorded a line\n");
        bad++;
    }
    if (pc_hblank_bg_ofs(0, PROBE_A_OFS, 96) != base_a) {
        fprintf(stderr, "pc-hblank: an unrecorded frame did not read through "
                        "to the register\n");
        bad++;
    }

    /* And one that is armed. */
    sOfsBase[0][PROBE_A_OFS] = base_a;
    sOfsBase[1][PROBE_B_OFS] = base_b;
    sOfsBase[0][1] = untouched;
    sWinBase[0][PROBE_WINOUT] = base_w;
    sDispcntBase[0][0] &= ~0xE000u;
    sProbeCalls = 0;
    memset(sProbeVCount, 0, sizeof sProbeVCount);
    memset(sProbeFlag, 0, sizeof sProbeFlag);
    OS_SetIrqFunction(OS_IE_H_BLANK, probe_isr);
    pc_hblank_frame();

    if (sProbeCalls != PC_HBLANK_LINES) {
        fprintf(stderr, "pc-hblank: the callback ran %d times, expected %d\n",
                sProbeCalls, PC_HBLANK_LINES);
        bad++;
    }
    for (y = 0; y < PC_HBLANK_LINES && y < sProbeCalls; y++) {
        if (sProbeVCount[y] != (u16)y) {
            fprintf(stderr, "pc-hblank: call %d saw VCount %u\n", y,
                    (unsigned)sProbeVCount[y]);
            bad++;
            break;
        }
        if (!sProbeFlag[y]) {
            fprintf(stderr, "pc-hblank: GX_IsHBlank() was false on line %d, so "
                            "a callback that guards on it writes nothing\n", y);
            bad++;
            break;
        }
    }
    if (!pc_hblank_active()) {
        fprintf(stderr, "pc-hblank: 192 differing lines were not reported as "
                        "active\n");
        bad++;
    }
    if (pc_hblank_bg_ofs(0, PROBE_A_OFS, 0) != base_a) {
        fprintf(stderr, "pc-hblank: line 0 is not the state the frame began "
                        "with\n");
        bad++;
    }
    for (y = 1; y < PC_HBLANK_LINES; y++) {
        u16 want_a = (u16)(y & 0x01FF);
        u16 want_b = (u16)(0x0100 | (y & 0x7F));

        if (pc_hblank_bg_ofs(0, PROBE_A_OFS, y) != want_a) {
            fprintf(stderr, "pc-hblank: engine A line %d is %u, expected %u -- "
                            "a write lands on the line after the callback\n", y,
                    (unsigned)pc_hblank_bg_ofs(0, PROBE_A_OFS, y),
                    (unsigned)want_a);
            bad++;
            break;
        }
        if (pc_hblank_bg_ofs(1, PROBE_B_OFS, y) != want_b) {
            fprintf(stderr, "pc-hblank: engine B line %d is %u, expected %u\n",
                    y, (unsigned)pc_hblank_bg_ofs(1, PROBE_B_OFS, y),
                    (unsigned)want_b);
            bad++;
            break;
        }
        if (pc_hblank_bg_ofs(0, 1, y) != untouched) {
            fprintf(stderr, "pc-hblank: a register no callback wrote moved on "
                            "line %d\n", y);
            bad++;
            break;
        }
        if (pc_hblank_win(0, PROBE_WINOUT, y) != (u16)(0x0200 | (y & 0x3F))) {
            fprintf(stderr, "pc-hblank: WINOUT on line %d is %u, so the screen "
                            "slice's mask would not travel with it\n", y,
                    (unsigned)pc_hblank_win(0, PROBE_WINOUT, y));
            bad++;
            break;
        }
        if ((pc_hblank_dispcnt(0, y) & 0xE000u) != ((y & 1) ? 0x2000u : 0u)) {
            fprintf(stderr, "pc-hblank: the window-enable bits on line %d are "
                            "%04X, so a callback turning a window on and off "
                            "down the screen does nothing\n", y,
                    (unsigned)(pc_hblank_dispcnt(0, y) & 0xE000u));
            bad++;
            break;
        }
    }
    if (sWinBase[0][PROBE_WINOUT] != base_w) {
        fprintf(stderr, "pc-hblank: the pass did not restore the window "
                        "block\n");
        bad++;
    }
    if (sOfsBase[0][PROBE_A_OFS] != base_a
        || sOfsBase[1][PROBE_B_OFS] != base_b) {
        fprintf(stderr, "pc-hblank: the pass left the registers where the last "
                        "line put them instead of restoring them\n");
        bad++;
    }

    /* A table copied a row at a time, with no callback: the wave before a water
     * battle. Its first entry is line 1's, and stopping it stops it. */
    {
        static u32 table[PC_HBLANK_LINES];

        for (y = 0; y < PC_HBLANK_LINES; y++) {
            table[y] = (u32)(3 * y & 0x1FF);
        }
        OS_SetIrqFunction(OS_IE_H_BLANK, NULL);
        sDma[3] = (u32)(uintptr_t)table;
        sDma[4] = (u32)(uintptr_t)&sOfsBase[0][PROBE_A_OFS];
        sDma[5] = MI_CNT_HBCOPY32(4);
        pc_hblank_frame();
        for (y = 0; y < PC_HBLANK_LINES; y++) {
            u16 want = y == 0 ? base_a : (u16)table[y - 1];

            if (pc_hblank_bg_ofs(0, PROBE_A_OFS, y) != want) {
                fprintf(stderr, "pc-hblank: line %d of a copied table is %u, "
                                "expected %u\n", y,
                        (unsigned)pc_hblank_bg_ofs(0, PROBE_A_OFS, y),
                        (unsigned)want);
                bad++;
                break;
            }
        }
        MI_StopDma(1);
        pc_hblank_frame();
        if (pc_hblank_active()) {
            fprintf(stderr, "pc-hblank: a stopped table is still copied\n");
            bad++;
        }
    }

    OS_SetIrqFunction(OS_IE_H_BLANK, savedFn);
    reg_OS_IME = savedIme;
    reg_OS_IE = savedIe;
    reg_GX_DISPSTAT = savedStat;
    reg_GX_VCOUNT = savedVCount;
    for (e = 0; e < 2; e++) {
        for (i = 0; i < PC_HBLANK_BG_OFS; i++) {
            sOfsBase[e][i] = saved[e][i];
        }
        for (i = 0; i < PC_HBLANK_WIN; i++) {
            sWinBase[e][i] = savedWin[e][i];
        }
        sDispcntBase[e][0] = savedDispcnt[e];
    }
    sActive = 0;
    return bad == 0;
}
