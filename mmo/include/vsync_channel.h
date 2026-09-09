/*
 * vsync_channel.h — the display's clock, on a page of its own beside the frame
 * one, so the game can read it from a different process.
 *
 * WHAT THIS IS FOR. platform.h's vsync section says the whole of it: a game
 * paced against CLOCK_MONOTONIC and a window presenting on a panel's vsync
 * keep two clocks that never agree, the phase between them walks, and every
 * time it walks past the moment the window samples the frame page the player
 * is shown one picture twice and the next one not at all. The cure is for both
 * ends to keep the SAME clock, and where they are in one process -- an app is
 * -- they already do: the window marks each refresh into a static in
 * mmo/src/platform.c and the pacer asks that same static when the next one is
 * due.
 *
 * On the desktop they are two processes and a static reaches neither. So the
 * mark rides here instead: a small page the WINDOW creates, named after the
 * frame channel, and the game reads. A run with no window creates none and the
 * pacer keeps the console's own frame, which is the behaviour every headless
 * check and every byte-compared replay already has.
 *
 * WHY NOT THE FRAME PAGE, which is right there and which the window already
 * writes the buttons into: view_channel.h is the base engine's contract and
 * `make viewcheck` asserts our copy of it against the publisher's field for
 * field, so a word added to it is a word added to a program in a checkout this
 * project does not write. text_channel.h made the same call for the same
 * reason and this follows it.
 *
 * ONE WRITER, MANY READERS, NO LOCK -- the same odd/even seqlock the frame page
 * uses. The writer is a present that must not wait on anybody; a reader that
 * lands inside a write simply tries again. The fields either side of the seq
 * are not read atomically and do not need to be.
 *
 * ALL FIELDS ARE uint32_t, for the reason text_channel.h gives: on Linux the
 * window is a 64-bit program and the client is -m32, so nothing here may become
 * a pointer, a long, or anything whose width or alignment moves. The one value
 * that genuinely needs 64 bits -- a nanosecond timestamp -- is carried as two
 * words and put back together by the reader.
 */

#ifndef PLATREVAMP_VSYNC_CHANNEL_H
#define PLATREVAMP_VSYNC_CHANNEL_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PLATREVAMP_VSYNC_MAGIC   0x4F4D5653u /* 'OMVS' */

/*
 * Ours to bump, like the text channel's and unlike the frame channel's. A
 * reader that finds another number ignores the page and keeps its own clock,
 * which is the same thing it does when there is no page at all -- so a version
 * that has moved costs a session its display lock and never its pacing.
 */
#define PLATREVAMP_VSYNC_VERSION 1u

/* The page's name, given the frame channel's. One window, one game, one pair. */
#define PLATREVAMP_VSYNC_SUFFIX ".vsync"

struct platrevamp_vsync_shm {
    uint32_t magic;
    uint32_t version;
    /* The window that presents into this page, so a game can tell a live
     * one from a page left behind by a window that crashed. */
    volatile uint32_t writer;
    /* Odd while the four words below are being written. */
    volatile uint32_t seq;
    /* When the most recent refresh landed, on mmo_plat_mono_ns()'s clock,
     * low word first. Both ends must be reading the same clock for this to
     * mean anything: on Linux that is CLOCK_MONOTONIC in both processes, and
     * on Windows it is QueryPerformanceCounter in both, with no epoch of
     * either side's own subtracted. A reader that finds this absurdly far
     * from its own `now` is looking at a clock it does not share and must
     * fall back rather than pace against it.
     */
    volatile uint32_t last_lo;
    volatile uint32_t last_hi;
    /* The interval between refreshes, in nanoseconds, once the writer has
     * measured one it believes. Zero until then. A whole 32-bit word holds
     * every rate anyone has a panel for: 4 ms is 250 Hz and 40 ms is 25 Hz. */
    volatile uint32_t period_ns;
    /* Refreshes seen. Zero means nothing has presented yet, which is not the
     * same as a period of zero and is worth being able to tell apart. */
    volatile uint32_t marks;
};

static inline uint64_t platrevamp_vsync_join(uint32_t lo, uint32_t hi)
{
    return ((uint64_t)hi << 32) | (uint64_t)lo;
}

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_VSYNC_CHANNEL_H */
