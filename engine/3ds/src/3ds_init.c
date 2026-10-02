/*
 * 3ds/src/3ds_init.c -- the host models, in pc_main.c's order.
 *
 * WHY THERE IS A FILE FOR THIS AT ALL. Every model named in 7.7 already
 * exists as portable C: pc_pxi.c is the FIFO with no ARM7 behind it, pc_pm.c
 * is the power IC as a register file, and pc_rtc.c / pc_wvr.c / pc_snd.c are
 * the three devices that answer on a FIFO tag. None of them needed rewriting
 * for this console and none of them was rewritten -- 3ds/tests/pc_src_class.py
 * classifies all five as port files and they compile on the ARM chain
 * unchanged. What was missing is the thing pc_main.c has and this port did
 * not: the ORDER, in one place, with a failure that names itself.
 *
 * THE ORDER, AND WHAT IS LOAD-BEARING IN IT. pc/src/pc_main.c runs
 *
 *     armrec_mem_init -> rom -> input -> view -> rtc -> wvr -> snd -> gpu
 *
 * and this file is the middle of that line. armrec_mem_init() is the crt's
 * (3ds_main.c calls it long before this file exists in the picture) and the
 * ends belong to other phases: `view` is the PC viewer's shared-memory
 * channel, which this console answers with two LCDs instead (8.2), and the 3D
 * installer is 8.6's. The 2D one is here as of 8.1. What holds the order is
 * three constraints:
 *
 *   - rom before everything, because pc_rom_init() is what puts the cartridge
 *     header at HW_ROM_HEADER_BUF, and the 160 bytes above that buffer are the
 *     PXI signal words and the button halfword. A step that wrote them first
 *     would have them overwritten by the header copy.
 *   - input after rom for exactly that reason: HW_BUTTON_XY_BUF is inside
 *     those 160 bytes. 6.3 measured the overrun that used to eat them.
 *   - rtc, wvr and snd in any order among themselves -- they claim three
 *     different FIFO tags (5, 15, 7) and share nothing -- but all three after
 *     the slab, because pc_arm7snd_init() allocates out of the port window.
 *     They are kept in pc_main.c's order anyway, and run.sh fails if the two
 *     files ever disagree, because "the two ports do the same thing in the
 *     same order" is worth more than the freedom to reorder three lines.
 *
 * WHY PXI AND PM HAVE NO STEP. Neither has an initialiser to call, and that
 * is a finding rather than an omission.
 *
 * PM is eight registers in .data with the reset values a booted console has
 * (both backlights on, sound amp enabled). There is nothing to do at start-up
 * that the loader has not already done by placing .data.
 *
 * PXI is the interesting one. The game calls PXI_Init() itself, from inside
 * NitroMain, and PXI_InitFifo() clears every ARM9 receive callback. The three
 * steps below run BEFORE that -- so if PXI_InitFifo() also cleared the
 * responder table, this whole file would be registering into a table the game
 * is about to wipe, and tags 5, 15 and 7 would go back to being dropped words.
 * It does not: pc_pxi.c keeps sRecvCallback and sResponder as two separate
 * arrays and PXI_InitFifo() touches only the first. That separation is the
 * reason a responder may be registered before NitroMain, it is not obvious
 * from either file alone, and 3ds/tests/run.sh checks it in pc_pxi.c's source
 * so that a later edit to the SDK-facing half cannot quietly break it.
 *
 * WHY THE STEPS ARE WEAK REFERENCES. Two binaries link this file. The game
 * (5.5) has all of pc/src and every step is present. The self-test .3dsx links
 * 3ds/src alone -- 7.6's pc_tp entry points are weak for the same reason -- so
 * four of the five names do not exist there. A weak reference makes that a
 * skip with a count rather than a link error, and it means the crt can call
 * host_init() unconditionally instead of guarding it with an #ifdef nobody
 * would maintain. pc_input_init() is not weak: 3ds/src/3ds_input.c defines it
 * and both binaries have it.
 *
 * THE TWO RETURN CONVENTIONS ARE NOT NORMALISED. pc_rom_init(),
 * pc_rtc_init(), pc_wvr_init() and pc_snd_init() return 0 for success;
 * pc_input_init() returns 1. That is pc_main.c's shape (`!= 0` for four of
 * them and `!` for the fifth) and wrapping either one to agree with the other
 * would put a lie in whichever file did the wrapping. The table carries the
 * convention instead.
 */

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "3ds_init.h"
#include "3ds_input.h"

/*
 * pc/src's four. Weak, so the self-test binary links; see the head comment.
 * Declared here rather than through pc/src headers because those are the DS
 * SDK's include chain and this is a port file compiled against libctru's.
 */
extern int pc_rom_init(void) __attribute__((weak));
extern int pc_rtc_init(void) __attribute__((weak));
extern int pc_wvr_init(void) __attribute__((weak));
extern int pc_snd_init(void) __attribute__((weak));

/*
 * The 2D engines. Not an `_init` and not weak in the same shape as the four
 * above: pc/hw/pc_gpu2d.c returns nothing, because installing a renderer
 * cannot fail -- it hands pc_video.c a function pointer and a name. The
 * wrapper below is what puts it in the table with the rest, so the sequence
 * stays one list rather than a list and an afterthought. 8.1.
 */
extern void pc_gpu2d_install(void) __attribute__((weak));
extern void pc_gpu3d_install(void) __attribute__((weak));

static int gpu2d_step(void)
{
    if (pc_gpu2d_install != NULL) {
        pc_gpu2d_install();
    }
    return 0;
}

/*
 * And the geometry engine, in pc_main.c's order: 2D first, because the 3D
 * layer is a background of engine A and the compositor has to exist before
 * anything can be composited into it.
 *
 * UNTIL THIS RAN, EVERY GEOMETRY COMMAND WAS DISCARDED. armrec_gx_port()
 * answers an uninstalled engine out of a scratch buffer -- it cannot answer
 * out of the I/O page, which at those addresses is the ARM7's sound registers
 * -- so the game was issuing matrices and vertices into nothing.
 */
static int gpu3d_step(void)
{
    if (pc_gpu3d_install != NULL) {
        pc_gpu3d_install();
    }
    return 0;
}

/*
 * THE CLOCK PIN, FROM THE CARD (11.18). pc_rtc_init() pins the RTC to
 * PC_RTC="YYYY-MM-DD HH:MM:SS" through getenv(), and a console booted from
 * hbmenu has no environment -- so the clock free-ran, and a frame comparison
 * against the desktop diverged from frame 17 on a twelve-frame cycle (11.12).
 * sdmc:/3ds/pokeplatinum/rtc.txt carries the same string, the way every
 * other console knob is a file beside 3d.txt, and it goes into the
 * environment here so pc_rtc.c reads it exactly as it reads the desktop's:
 * one parser, one error message, pc/src untouched. An absent file is the
 * free-running clock the console had; a malformed one is pc_rtc_init()'s
 * refusal, which stops the boot the way a bad PC_RTC stops the desktop.
 */
#define RTC_PATH "sdmc:/3ds/pokeplatinum/rtc.txt"

static int rtc_file_step(void)
{
    FILE *f = fopen(RTC_PATH, "r");
    char line[32];

    if (f == NULL) {
        return 0;
    }
    if (fgets(line, sizeof line, f) != NULL) {
        size_t n = strlen(line);

        while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r'
                         || line[n - 1] == ' ')) {
            line[--n] = '\0';
        }
        if (n > 0) {
            setenv("PC_RTC", line, 1);
        }
    }
    fclose(f);
    return 0;
}

/*
 * ok_is_zero says which of the two conventions above a step uses. It is one
 * bit and it exists so neither side has to be wrapped.
 */
struct host_step {
    const char *name;
    int (*fn)(void);
    int ok_is_zero;
};

static const struct host_step kSteps[] = {
    { "rom",   pc_rom_init,   1 },
    { "input", pc_input_init, 0 },
    { "rtcfile", rtc_file_step, 1 },
    { "rtc",   pc_rtc_init,   1 },
    { "wvr",   pc_wvr_init,   1 },
    { "snd",   pc_snd_init,   1 },
    { "gpu2d", gpu2d_step,    1 },
    { "gpu3d", gpu3d_step,    1 },
};

#define HOST_STEP_COUNT ((int)(sizeof kSteps / sizeof kSteps[0]))

static const char *sFailed;
static int sRan;
static int sSkipped;

int host_init(void)
{
    int i;

    sFailed = NULL;
    sRan = 0;
    sSkipped = 0;

    for (i = 0; i < HOST_STEP_COUNT; i++) {
        int rc;

        if (kSteps[i].fn == NULL) {
            /* Not in this link. Counted, not silent: a game binary that
             * skipped a step would mean the weak reference outlived the
             * file that was meant to satisfy it, and the count is what
             * says so. */
            sSkipped++;
            continue;
        }
        rc = kSteps[i].fn();
        sRan++;
        if (kSteps[i].ok_is_zero ? (rc != 0) : (rc == 0)) {
            sFailed = kSteps[i].name;
            fprintf(stderr, "3ds_init: %s failed (returned %d)\n",
                    kSteps[i].name, rc);
            return -1;
        }
    }
    return 0;
}

const char *host_init_failed(void)
{
    return sFailed;
}

int host_init_ran(void)
{
    return sRan;
}

int host_init_skipped(void)
{
    return sSkipped;
}
