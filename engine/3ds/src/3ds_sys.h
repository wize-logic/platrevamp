/*
 * 3ds/src/3ds_sys.h -- the console's own settings this port asks for at boot,
 * and the knob that turns each of 2026-09-11's levers off. 14.2, 14.3, 14.4,
 * 14.7, 14.23, 14.24.
 *
 * ONE FILE, ONE KNOB, EVERY LEVER OFF BY A WORD. The levers of that day were
 * chained into one build on purpose -- the console prices them as a set and
 * as a bisect card, not one console trip each -- and a card that holds five
 * builds holds one sys.txt for all of them, so the words are compiled in
 * with SYS_WORDS=... the way P3D_WORDS are. An absent file is the ship
 * configuration; every word takes one lever OUT, so the control build on a
 * card names them all.
 *
 * Levers this file applies itself: where the display buffers live (14.2),
 * the memory arbiter's priority (14.3), the wireless daemons (14.4). Levers
 * other files ask this one about: 3ds_frame.c's late-frame wait (14.7),
 * 3ds_gpu2d.c's blender count (14.23), 3ds_layer3d.c's fade (14.24).
 */

#ifndef POKEPLATINUM_3DS_SYS_H
#define POKEPLATINUM_3DS_SYS_H

#include <stdio.h>

enum {
    SYS_LINEARFB = 0,   /* `linearfb`: display buffers in main memory, which
                           is gfxInitDefault()'s choice and the port's
                           before 14.2                                      */
    SYS_NOPRIO,         /* `noprio`: the memory arbiter at its boot default,
                           mode 1, rather than mode 2 (14.3)                */
    SYS_DAEMONS,        /* `daemons`: the wireless daemons left running     */
    SYS_VWAIT,          /* `vwait`: a late frame still waits for the next
                           refresh (the pacer before 14.7)                  */
    SYS_L3D_NOFADE,     /* `l3dnofade`: a fade on the PICA's 3D layer
                           refuses the frame (the producer before 14.24)    */
    SYS_L3D_BLENDER,    /* `l3dblender`: an opaque 3D layer counts as an
                           alpha blender (the plan before 14.23)            */
    SYS_FLAGS
};

/*
 * Read sdmc:/3ds/pokeplatinum/sys.txt, after the compiled-in words. Called
 * before gfxInit() because the first lever is an argument to it; every other
 * reader goes through sys_flag(), which reads on first use if nobody did.
 */
void sys_words_read(void);

/*
 * Whether the word for a lever was given -- 1 means the lever is OFF. WEAK,
 * because the host oracles (3ds/tests/run.sh) compile 3ds_gpu2d.c and
 * 3ds_layer3d.c with the system compiler and without this module, and a
 * symbol this tree does not define is a nop rather than a link error
 * (settled decision 36): where nobody can turn a lever off, it is on.
 * Callers go through sys_lever_off(), which is the NULL check.
 */
int sys_flag(int which) __attribute__((weak));

static inline int sys_lever_off(int which)
{
    return sys_flag != NULL && sys_flag(which);
}

/* What gfxInit() is to be told: 1 = the framebuffers in VRAM (14.2). */
int sys_vram_framebuffers(void);

/*
 * The arbiter and the daemons, after the screens and the GSP session are
 * up. Every result is kept for the report and none is fatal: a console that
 * refuses a setting runs the way it did before the setting existed.
 */
void sys_apply(void);

/* The arbiter back to the default while the Home Menu has the console, and
 * mode 2 again when it returns. */
void sys_suspend(void);
void sys_resume(void);

/* Undo, before gfxExit(): the daemons back, the arbiter at its default. */
void sys_exit(void);

/* One line in the perf report's head: what was asked for, what was granted. */
void sys_report(FILE *f);

#endif /* POKEPLATINUM_3DS_SYS_H */
