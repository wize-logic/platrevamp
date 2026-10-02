/*
 * pc_tick.c -- the overworld at one vblank per tick.
 *
 * The game's loop (src/main.c) waits for a vblank twice per tick unless one
 * already went by during the tick's work: the vblank handler counts into
 * gSystem.frameCounter and the first wait is skipped when it is not zero.
 * That is the console's thirty ticks a second in the field, with every
 * picture shown twice on a 60 Hz panel. PC_FIELD_HZ=60 marks the counter
 * at the top of each field tick, so the loop takes one vblank and the
 * field ticks sixty times a second.
 *
 * Everything the field paces in ticks would then run twice as fast, so the
 * same tick hands out two answers. pc_tick_scale() is 2 for whatever
 * integrates a distance per tick: a step halves its distance and doubles
 * its tick count, exact in fx32. pc_tick_counts() is open on every second
 * tick for whatever merely counts: fades, the sound tick, sprite frames, a
 * script's timed wait. Unset, both answer the console's numbers and no
 * path changes; battles, menus and the title keep their two waits either
 * way because only the field application asks.
 *
 * "This tick" reaches from the field's begin call to the vblank the tick's
 * own wait lands on, which is where the loop's tail (fades, the sound tick)
 * runs; a tick that never calls begin is not a fast one.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pch/global_pch.h"

#include "system.h"

#include "pc_tick.h"

extern u32 pc_os_vblank_count; /* pc_os_lite.c: one per delivered vblank */

static u32 sFastUntil; /* the vblank a fast tick's wait lands on; 0 = not fast */
static int sParity;    /* alternates per fast tick; counters advance on 0 */
static int sHold;      /* a scene that wants the console's two waits for now */
static u32 sHeldAtCount;  /* the pad's level on the last counting tick */
static u16 sTouchAtCount; /* the pen's, likewise */

/*
 * A press is an edge, and the game computes it against the level one tick
 * ago (src/system.c): at 60 that edge exists on exactly one tick, and a
 * task that runs on every second tick would miss half of them -- measured
 * on the Super Rod station, whose scripted A landed on the wrong tick and
 * read `away`. So on a fast tick the edge is re-derived here, after the
 * read and before anything in the field consumes it: a counting tick's
 * edge is against the level on the LAST counting tick, two vblanks ago,
 * which is the console's own arithmetic, and a non-counting tick carries
 * no edge at all. The held level stays per tick, which is what walking
 * reads. What ran before this point this tick (the comm pump) saw the
 * raw one-tick edge once, as it always did.
 */
static void input_edges(int counting)
{
    if (!counting) {
        gSystem.pressedKeys = 0;
        gSystem.pressedKeysRepeatable = 0;
        gSystem.touchPressed = 0;
        return;
    }
    gSystem.pressedKeys = gSystem.heldKeys & ~sHeldAtCount;
    gSystem.pressedKeysRepeatable |= gSystem.pressedKeys;
    gSystem.touchPressed = gSystem.touchHeld & ~sTouchAtCount;
    sHeldAtCount = gSystem.heldKeys;
    sTouchAtCount = gSystem.touchHeld;
}

int pc_tick_field_hz(void)
{
    static int cached;

    if (cached == 0) {
        const char *v = getenv("PC_FIELD_HZ");

        cached = 30;
        if (v != NULL && v[0] != '\0') {
            if (strcmp(v, "60") == 0) {
                cached = 60;
            } else if (strcmp(v, "30") != 0) {
                fprintf(stderr, "pc-tick: PC_FIELD_HZ=%s is not 30 or 60; using 30\n", v);
            }
        }
    }
    return cached;
}

void pc_tick_hold(int on)
{
    sHold = on ? 1 : 0;
}

void pc_tick_field_begin(int fieldRunning)
{
    static int said;

    if (!fieldRunning) {
        sHold = 0; /* the map that asked is gone */
    }
    if (pc_tick_field_hz() != 60 || !fieldRunning || sHold) {
        sFastUntil = 0;
        sHeldAtCount = gSystem.heldKeys;
        sTouchAtCount = gSystem.touchHeld;
        return;
    }

    /* The loop reads this after the application's work and skips its first
     * wait when a vblank has already passed; here one is claimed to have. */
    gSystem.frameCounter = 1;
    if (!said) {
        said = 1;
        fprintf(stderr, "pc-tick: the overworld ticks once a vblank from frame %u\n",
                (unsigned)pc_os_vblank_count);
    }
    sFastUntil = pc_os_vblank_count + 1;
    sParity ^= 1;
    input_edges(sParity == 0);
}

static int fast_now(void)
{
    return sFastUntil != 0 && (u32)(sFastUntil - pc_os_vblank_count) <= 1u;
}

int pc_tick_scale(void)
{
    return fast_now() ? 2 : 1;
}

int pc_tick_counts(void)
{
    return !fast_now() || sParity == 0;
}
