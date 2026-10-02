/*
 * 3ds/src/3ds_sys.c -- see 3ds_sys.h.
 *
 * THE THREE SETTINGS, AND THE DOCUMENT BEHIND EACH (3ds/study/README.md, tier
 * A; the sections are cited in 3ds/HARDWARE.md):
 *
 *   14.2  The display buffers in VRAM. gfxInitDefault() is gfxInit(..., false)
 *         and puts them in main memory, which the LCD controller then reads
 *         every refresh across the bus a CPU-bound frame is starved on; the
 *         SDK puts them in VRAM, and mode 2 below is documented as unsafe with
 *         them anywhere else (vertical line noise while the CPU hammers
 *         memory). One argument.
 *
 *   14.3  Memory-access priority mode 2. The arbiter's boot default is mode 1
 *         (CPU priority, 0x205); mode 2 (0x203) is "CPU high priority". The
 *         SDK's SetMemAccessPrioMode ends in GSP command 0x10, one word, sent
 *         through the session gfxInit() opened -- read out of the SDK's own
 *         gxlow_GpuClient.o (r1 = 0x10, r2 = 1, r3 = 0 into the header
 *         builder), and libctru's perf-log call is 0x11, so 0x10 is exactly
 *         the gap in its numbering. The result word comes back in cmd[1].
 *
 *   14.4  The wireless daemons suspended. Guidelines 2.22.6: the background
 *         daemons (StreetPass, SpotPass, the friend list) raise CPU load and
 *         ndm stops them for the run; libctru binds ndmuInit,
 *         NDMU_SuspendDaemons and NDMU_SuspendScheduler. Resumed at exit.
 *
 * NOTHING HERE IS FATAL. A homebrew title may find a service refused that a
 * CIA is granted; each result is kept and printed, and a refusal leaves the
 * console exactly as it was.
 */

#include "3ds_sys.h"

#include <3ds.h>
#include <stdio.h>
#include <string.h>

#ifndef SYS_BUILTIN_WORDS
#define SYS_BUILTIN_WORDS ""
#endif

#define SYS_PATH "sdmc:/3ds/pokeplatinum/sys.txt"

/* gx_Misc.h's MEM_ACCESS_PRIO_MODE_1 and _2: the literal words GSP takes. */
#define AXI_QOS_MODE_1 0x00000205u      /* CPU priority, the boot default   */
#define AXI_QOS_MODE_2 0x00000203u      /* CPU high priority                */

static const char *const kWord[SYS_FLAGS] = {
    "linearfb", "noprio", "daemons", "vwait", "l3dnofade", "l3dblender"
};

static int sFlag[SYS_FLAGS];
static int sRead;
/* `prio=N`, N 0..4: the arbiter mode to ask for outright, whatever the
 * display buffers' placement -- the LCD-noise bisect of 2026-09-11. -1 is
 * "not given" and the two-mode rule below applies. */
static int sPrioWord = -1;

/* gx_Misc.h's five modes, in order: equal; CPU; CPU high; CPU or GPU over
 * other devices; GPU. The display controller is one of the "other devices". */
static const u32 kAxiMode[5] = { 0x000u, 0x205u, 0x203u, 0x305u, 0x105u };

/* What was granted. A result of 1 is "never asked" -- a real Result is
 * negative on failure and 0 on success. */
static Result sPrioRc = 1;
static Result sNdmRc = 1;
static Result sDaemonsRc = 1;
static Result sSchedulerRc = 1;
static int sPrioOn;                 /* mode 2 is in force right now         */
static int sPrioWanted;             /* ...and is to be put back on resume   */
static int sNdmUp;                  /* ndmuInit succeeded                   */
static int sDaemonsOff;

void sys_words_read(void)
{
    FILE *f;
    char word[16];
    const char *builtin = SYS_BUILTIN_WORDS;
    int n = 0;
    int i;

    if (sRead) {
        return;
    }
    sRead = 1;
    f = fopen(SYS_PATH, "r");
    /* The compiled-in words first, then the card's -- 3ds_pica3d_gpu.c's
     * loop, word for word. */
    for (;;) {
        if (builtin != NULL) {
            if (sscanf(builtin, "%15s%n", word, &n) != 1) {
                builtin = NULL;
                continue;
            }
            builtin += n;
        } else if (f == NULL || fscanf(f, "%15s", word) != 1) {
            break;
        }
        if (strncmp(word, "prio=", 5) == 0 && word[5] >= '0' && word[5] <= '4'
            && word[6] == '\0') {
            sPrioWord = word[5] - '0';
            continue;
        }
        for (i = 0; i < SYS_FLAGS; i++) {
            if (strcmp(word, kWord[i]) == 0) {
                sFlag[i] = 1;
                break;
            }
        }
        if (i == SYS_FLAGS) {
            fprintf(stderr, "3ds-sys: sys.txt says \"%s\", ignored\n", word);
        }
    }
    if (f != NULL) {
        fclose(f);
    }
}

int sys_flag(int which)
{
    if (!sRead) {
        sys_words_read();
    }
    return (which >= 0 && which < SYS_FLAGS) ? sFlag[which] : 0;
}

int sys_vram_framebuffers(void)
{
    return !sys_flag(SYS_LINEARFB);
}

/* GSP command 0x10, SetAxiConfigQoSMode: one normal word, the mode. */
static Result axi_qos_mode(u32 mode)
{
    u32 *cmd = getThreadCommandBuffer();
    Result rc;

    cmd[0] = IPC_MakeHeader(0x10, 1, 0);
    cmd[1] = mode;
    rc = svcSendSyncRequest(*gspGetSessionHandle());
    if (R_FAILED(rc)) {
        return rc;
    }
    return (Result)cmd[1];
}

void sys_apply(void)
{
    sys_words_read();

    /*
     * Mode 2 only over VRAM display buffers: the one documented failure of
     * mode 2 is the LCD controller starved of a main-memory buffer, so the
     * two levers are one decision and `linearfb` turns both off.
     */
    if (sPrioWord >= 0) {
        /* The bisect's word wins: that mode, and it stays through Home. */
        sPrioRc = axi_qos_mode(kAxiMode[sPrioWord]);
    } else if (!sys_flag(SYS_NOPRIO) && sys_vram_framebuffers()) {
        sPrioRc = axi_qos_mode(AXI_QOS_MODE_2);
        sPrioOn = R_SUCCEEDED(sPrioRc);
        sPrioWanted = sPrioOn;
    } else {
        /*
         * THE MODE IS THE CONSOLE'S, NOT THIS PROCESS'S. GSP keeps it across
         * launches, and a build that set mode 2 and did not get to its exit
         * path leaves it set for whatever boots next -- which, with its
         * display buffers in main memory, is the documented line-noise
         * hazard. 2026-09-11's levers card showed vertical lines on every
         * main-memory build after the one build that wrote no report. So a
         * build that does not want mode 2 says so, rather than inheriting.
         */
        sPrioRc = axi_qos_mode(AXI_QOS_MODE_1);
    }

    if (!sys_flag(SYS_DAEMONS)) {
        sNdmRc = ndmuInit();
        if (R_SUCCEEDED(sNdmRc)) {
            sNdmUp = 1;
            sDaemonsRc = NDMU_SuspendDaemons(NDM_DAEMON_MASK_ALL);
            /* 0: wait for the scheduler to stop rather than let it stop in
             * the background under the first frames. */
            sSchedulerRc = NDMU_SuspendScheduler(0);
            sDaemonsOff = R_SUCCEEDED(sDaemonsRc);
        }
    }
}

void sys_suspend(void)
{
    if (sPrioOn) {
        (void)axi_qos_mode(AXI_QOS_MODE_1);
        sPrioOn = 0;
    }
}

void sys_resume(void)
{
    if (sPrioWanted && !sPrioOn) {
        sPrioOn = R_SUCCEEDED(axi_qos_mode(AXI_QOS_MODE_2));
    }
}

void sys_exit(void)
{
    if (sNdmUp) {
        if (sDaemonsOff) {
            (void)NDMU_ResumeScheduler();
            (void)NDMU_ResumeDaemons(NDM_DAEMON_MASK_ALL);
            sDaemonsOff = 0;
        }
        ndmuExit();
        sNdmUp = 0;
    }
    sPrioWanted = 0;
    sys_suspend();
}

void sys_report(FILE *f)
{
    /* `rc` is 1 where a setting was never asked for, so a reader can tell
     * "off by the knob" from "refused by the console" -- the priority is
     * always asked for since the leftover-mode finding, mode 1 or mode 2. */
    fprintf(f, "sys fbvram %d prio2 %d prio-word %d rc %08lX daemons-off %d"
               " rc %08lX %08lX %08lX vwait %d l3dfade %d l3dblender %d\n",
            sys_vram_framebuffers(), sPrioWanted, sPrioWord,
            (unsigned long)sPrioRc,
            sDaemonsOff, (unsigned long)sNdmRc, (unsigned long)sDaemonsRc,
            (unsigned long)sSchedulerRc, sys_flag(SYS_VWAIT),
            !sys_flag(SYS_L3D_NOFADE), sys_flag(SYS_L3D_BLENDER));
}
