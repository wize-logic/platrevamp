/*
 * 3ds/src/3ds_perf.h -- what a frame costs on this console, and what was in
 * it.
 *
 * WHY A REPORT AND NOT A PRINT. There is no stdout here that reaches the
 * build machine, and the letterbox belongs to the game once it is running.
 * The sound check already had this problem and solved it by leaving a text
 * file on the SD card; this is the second customer of that channel and it is
 * written the same way, so a run leaves both files side by side and a person
 * driving the emulator by hand can be watched from another window.
 *
 * WHAT ONE LINE IS. A window of PERF_WINDOW frames, closed and appended when
 * it fills: the mean and worst frame interval over the window, how many of
 * its frames drew a polygon and how many polygons the busiest one drew, and a
 * digest of the picture at the end of it. Per-frame lines were the first
 * shape tried and are the wrong one -- a boot is tens of thousands of frames,
 * the interesting quantity is a scene rather than a frame, and the card write
 * would then be part of what is being measured.
 *
 * THE INTERVAL IS IN ARM11 SYSTEM TICKS, converted to milliseconds only when
 * the line is printed. svcGetSystemTick counts at the CPU's own rate whatever
 * the emulator is doing with wall clock, so the numbers mean the same thing
 * here and on hardware -- which is the whole reason the next task can compare
 * them.
 *
 * WHAT IS DELIBERATELY NOT COUNTED. Writing the report and hashing the
 * picture both happen inside a frame, and both are this file's own cost
 * rather than the game's. Each is timed and subtracted from the interval it
 * landed in. Without that, one frame in every window reads as the worst one.
 *
 * THE DIGEST IS THE PC PORT'S. pc_video_surface_stats() hashes the two
 * published surfaces with the same FNV-1a the PC port's frame manifest uses,
 * over the same fixed 256x192 buffers -- so a digest here and a digest in a
 * PC_DUMP_FRAMES manifest are comparable, and "the console is looking at the
 * same picture the PC port was" is a string compare rather than an argument
 * about two screenshots.
 */

#ifndef POKEPLATINUM_3DS_PERF_H
#define POKEPLATINUM_3DS_PERF_H

#include <stdint.h>

#include "3ds_sdcard.h"

/* Where the console leaves it -- beside the sound report. */
#define PERF_PATH CARD_OUT "perf-report.txt"

/*
 * Frames per reported window. One second of a console keeping up.
 *
 * Overridable so a run can ask for one line per frame, which is what a
 * per-frame digest comparison against the PC port's manifest needs. Change it
 * HERE rather than passing -DPERF_WINDOW: the Makefile stamps the compile
 * flags and a flag that moves rebuilds all 1,449 translation units, while a
 * header that moves rebuilds only what includes it.
 */
#ifndef PERF_WINDOW
#define PERF_WINDOW 60u
#endif

/*
 * Windows kept, which at 60 frames each is over two hours of a console
 * running at full rate and considerably more of an emulator that is not.
 * When it fills, the last window keeps accumulating and the report says how
 * many were dropped rather than silently wrapping.
 */
#define PERF_MAX_WINDOWS 2048

/*
 * Windows between rewrites of the report. Every one, because the file is what
 * somebody watching a live run is reading: at ten it went two minutes at a
 * time without moving on this emulator, which reads exactly like a console
 * that has stopped. The whole file is rewritten rather than appended so the
 * summary can be at the top, and the write is timed and taken back out of the
 * frame it lands in -- what it still costs is real console time, about one
 * card write per second at full rate, and this is the constant to raise if
 * that ever shows up in a hardware number.
 */
#define PERF_WRITE_EVERY 1

/* ARM11 system ticks in one millisecond, times 1000 -- SYSCLOCK_ARM11 is
 * 268,111,856 Hz, so a millisecond is 268,111.856 ticks and the thousandths
 * are kept rather than rounded away over a 60-frame sum. */
#define PERF_TICKS_PER_MS_X1000 268111856ull

/*
 * WHERE THE FRAME WENT. A total frame time says a port is slow and nothing
 * about what to do next, and on this console the plausible answers are far
 * apart: the game's own code, the software renderer that composes the two DS
 * screens, the software rasterizer that draws its polygons, the blit that
 * moves both onto two LCDs of a different shape, or simply waiting for a
 * refresh that arrived long ago. Each is timed where it happens and the game's
 * share is what is left over, so the five always add up to the interval rather
 * than to an unexplained fraction of it.
 *
 * THE 3D SPAN WAS ADDED LAST AND IT MATTERS MOST. Without it the remainder is
 * labelled "game" and moves with the scene -- 4.5 ms on a screen with no
 * polygons, 83 ms on one with 450 -- which makes the single most important
 * number in the frame budget, what the game's own code costs, unreadable
 * exactly on the frames that decide it.
 */
enum {
    PERF_BLIT = 0,   /* the two surfaces onto the console's framebuffers  */
    PERF_FLUSH,      /* cache flush and buffer swap                       */
    PERF_WAIT,       /* gspWaitForVBlank -- idle, and 0 when behind       */
    PERF_GPU2D,      /* the DS's two 2D engines, in software              */
    PERF_GPU3D,      /* the DS's 3D engine: sort, latch and rasterize     */
    PERF_GPUWAIT,    /* 11.10: the CPU waiting for the PICA to finish the
                        previous frame, before it writes what the next one
                        draws from -- the one wait the overlap leaves      */
    PERF_PHASES
};

/* Add `ticks` to a phase of the frame being measured. */
void perf_phase(int phase, uint64_t ticks);

/*
 * 11.10: the PICA's own span for the frame it just finished, in
 * milliseconds, as citro3d measures it (submission to the queue's last
 * command). Not a phase: it overlaps the game's frame rather than dividing
 * it, so it is reported beside the phases as `gpu-ms` and never enters the
 * `game-ms` remainder.
 */
void perf_gpu_ms(float ms);

/*
 * One game frame. Called from the frame boundary next to the sound check, so
 * the interval it measures is present to present.
 */
void perf_frame(void);

/*
 * Ticks to leave out of the interval this frame lands in -- for work that
 * belongs to an instrument rather than to the game. perf_frame() adds its own
 * report and digest cost through this.
 */
void perf_exclude(uint64_t ticks);

/*
 * The run ended on purpose rather than being killed, which the report says as
 * `closed 1`. It matters to whoever reads the numbers: the report is rewritten
 * at every window boundary, so one from a killed run is missing up to a
 * window's frames and its last line may be a scene that never finished.
 */
void perf_mark_closed(void);

/* Write the report now, whatever the schedule says. Returns 0, or -1 if the
 * card would not take it. */
int perf_write(const char *path);

/* Windows closed so far, and frames seen. */
int perf_windows(void);
unsigned long perf_frames(void);

/* Pure arithmetic, so a build machine can check it: ticks to hundredths of a
 * millisecond. */
unsigned long perf_ticks_to_cms(uint64_t ticks);

/* Host self-test. Returns failures; *ranOut gets the number of checks. */
int perf_selftest(int *ranOut);

#endif /* POKEPLATINUM_3DS_PERF_H */
