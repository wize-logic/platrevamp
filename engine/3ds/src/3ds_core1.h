/*
 * 3ds/src/3ds_core1.h -- what core 1 is worth (12.1): the rule, the probe,
 * and the line in the report.
 *
 * THE RULE. Every guest thread runs on one host thread (3ds_cpu.c), and that
 * does not change here: the second core runs no guest code. What this file
 * adds is the ONE place in the port allowed to ask libctru for a thread --
 * 3ds/tests/one_cpu.py names it, and still fails on any other -- and a
 * measurement of what that thread gets: processor 1 is the system core, and
 * APT_SetAppCpuTimeLimit is what says how much of it an application may
 * have (libctru: "it is possible to create a single thread on this core").
 *
 * THE PROBE. One thread on core 1 at the lowest priority runs a fixed integer
 * loop and counts completions. The main thread ran the same loop once,
 * alone, for one VBlank interval, so `core1-share` is how much of a full
 * core's VBlank interval the second core gave the port, as a percentage of
 * what core 0 does in the same time -- measured, not read from a limit.
 * A console fills it in; the emulator writes what it saw, which is a host
 * core and means nothing about hardware.
 */
#ifndef POKEPLATINUM_3DS_CORE1_H
#define POKEPLATINUM_3DS_CORE1_H

#include <stdio.h>

/* Ask for the ceiling, calibrate on core 0, start the probe. Returns 0, or
 * -1 when no thread could be had -- which is reported, not fatal. */
int core1_init(void);

/* One frame: samples the probe's counter. Called from the frame boundary. */
void core1_frame(void);

/*
 * 12.2: THE SPU MIX, ON THIS THREAD, ONE FRAME BEHIND. The frame boundary
 * registers an offload with pc_audio.c that runs its three steps in this
 * order: wait for the mix posted last frame and commit it to the ring;
 * latch this frame's registers on the guest's thread; post this frame's mix
 * to core 1 and return, so the mix runs while the game computes the next
 * frame. Latch and mix therefore alternate exactly as they did on one
 * thread -- the samples are the same by construction, and the PCM hash says
 * so -- and the ring is touched by the guest's thread alone. The wait is
 * measured; on a core that keeps up it is zero. OFF BY DEFAULT: the ship
 * build reserves no share of core 1 and starts no thread. `core1.txt` on
 * the card: `mix` starts the thread and mixes on it, `probe` starts it
 * counting its loop while idle (the 12.1 measurement; it burns the
 * reservation, which the manual says the system cannot reclaim anyway),
 * `nothread` / `nomix` turn either off again.
 *
 * THE RESERVATION IS THE COST, NOT THE THREAD. The manual (System 9.1.1)
 * allows 5 to 30 percent of the system core, in slices of every 2 ms, and
 * the system loses that slice whether or not the application uses it. The
 * mix took 9.5 ms of core-1 time a frame on the console, which at 30
 * percent is 32 ms of wall time -- the whole of a 30 fps frame.
 */

/* The lines for the perf report. */
void core1_report(FILE *f);

/* Stop the probe and free its thread; before the services go down. */
void core1_exit(void);

/* Self-test: the loop is deterministic and the share arithmetic is
 * integer; the same shape every model carries. */
int core1_selftest(int *ranOut);

#endif /* POKEPLATINUM_3DS_CORE1_H */
