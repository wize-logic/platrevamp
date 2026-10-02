/*
 * 3ds/src/3ds_core1.c -- what core 1 is worth (12.1). See the header.
 */
#include "3ds_core1.h"

#include <stdint.h>
#include <string.h>

#ifdef __3DS__
#include <3ds.h>
#include "3ds_cpu.h"
#include "3ds_perf.h"
/* pc/src/pc_audio.c's three steps and its hook (12.2). Weak, the way this
 * chain declares every pc/src entry: pc/include is not on its include path
 * and a binary without the game has no audio to offload. */
extern unsigned pc_audio_prepare(uint64_t cycles) __attribute__((weak));
extern void pc_audio_mix(int16_t *dst, unsigned steps) __attribute__((weak));
extern void pc_audio_commit(const int16_t *src, unsigned steps) __attribute__((weak));
extern void pc_audio_set_offload(void (*fn)(uint64_t)) __attribute__((weak));
#endif

/* The fixed loop: a linear congruential step, integer only, long enough that
 * the counter increments a few hundred times a VBlank on a 268 MHz core and
 * short enough that a share of a few percent still counts. */
#define CORE1_LOOP_STEPS 4096u
#define CORE1_LIMIT      30u        /* THE MANUAL'S CEILING. 3DS Programming Manual,
                                       System 9.1.1: an application may reserve 5 to
                                       30 percent of the system core, allotted from
                                       the start of every 2 ms cycle, and "even if no
                                       application threads are running, the system
                                       will not use the time allocated" -- so the
                                       reservation is a hard cost to gsp and the rest.
                                       Luma granted 80 on 2026-09-10 and the PICA's
                                       span went 10.7 -> 19 ms with the CPU waiting
                                       on it; 89 was refused (E0E01BF4). */
#define CORE1_STACK      4096
#define CORE1_PRIO       0x3F       /* the lowest: everything the system runs there wins */
#define CORE1_REFRESH    4481136ull /* one display refresh in ticks, 3ds_frame.h */
#define CORE1_STAGE      4096u      /* sample frames a mix may hand over; the
                                       console's frame is 547, 192 kHz's 3,208 */

static uint32_t loop_once(uint32_t seed)
{
    uint32_t x = seed;
    unsigned i;

    for (i = 0; i < CORE1_LOOP_STEPS; i++) {
        x = x * 1664525u + 1013904223u;
    }
    return x;
}

/*
 * Share arithmetic, integer: the loops the probe completed over `ticks` of
 * elapsed time against what one core completes alone in one refresh
 * (`calib`), in percent, rounded -- so a frame that takes two refreshes
 * does not read as twice the core. A first reading normalised per frame
 * said 816% on the emulator, which is what a frame that is not a refresh
 * looks like.
 */
static unsigned share_percent(unsigned long long loops, unsigned long long ticks,
                              unsigned long calib)
{
    unsigned long long num, den;

    if (ticks == 0ull || calib == 0ul) {
        return 0;
    }
    num = loops * CORE1_REFRESH * 100ull;
    den = ticks * (unsigned long long)calib;
    return (unsigned)((num + den / 2ull) / den);
}

#ifdef __3DS__
static Thread sThread;
static volatile int sRunning;
static volatile uint32_t sLoops;            /* completions, written by core 1 */

/* 12.2: the mix job. `sJob` is the handshake: the guest's thread stores 1
 * (release) after filling the stage's arguments, core 1 stores 0 (release)
 * when the stage holds the samples; every read is an acquire. One stage is
 * enough because the commit of one mix always precedes the post of the next. */
static int16_t sStage[CORE1_STAGE * 2];
static unsigned sMixSteps;
static volatile int sJob;
/* The guest's thread SLEEPS for a mix rather than spinning: one signal per
 * job from core 1, one wait per job here, so a one-shot event balances. On
 * the emulator, which runs both cores on one host thread, a spin here would
 * hold the very thread the mix needs; on a console it would burn the core
 * that has nothing else to do, which is cheaper but not free. */
static LightEvent sDone;
static int sMixPending;                      /* posted, not yet committed  */
/*
 * OFF BY DEFAULT, BOTH OF THEM. The reservation is the cost, not the thread
 * (System 9.1.1): the system loses the slice whether or not the mix uses
 * it, and at the manual's 30 percent the mix's 9.5 ms of core-1 time is
 * 32 ms of wall time -- the emulator waited on 1,218 of 3,000 frames. So
 * the ship build reserves nothing; `core1.txt` opts in with `mix` (the
 * thread and the mix on it) or `probe` (the thread counting its loop).
 */
static int sMixOn;                           /* core1.txt: mix / nomix     */
static int sProbeOn;                         /* core1.txt: mix or probe start
                                              * the thread; nothread stops */
static int sSpin;                            /* core1.txt: probe -- count the
                                              * loop while idle instead of
                                              * sleeping (a measurement, and
                                              * it burns the reservation)  */
static LightEvent sPost;                     /* a job was posted           */
static unsigned long sOffloaded, sInline, sWaits;
static u64 sWaitTicks, sWaitMax;
static u64 sMixTicks;                        /* on core 1, read after the wait */
static uint32_t sLast;                       /* ...as of the last frame        */
static unsigned long long sSum;              /* completions over the run       */
static unsigned long sFrames;                /* frames sampled                 */
static u64 sFirstTick, sLastTick;            /* the run's span, in ticks       */
static unsigned long sCalib;                 /* core 0 alone, one VBlank       */
static uint32_t sLimitGot;
static uint32_t sLimitAsked;                 /* the ask that was granted, or the last refused */
static unsigned sLimitTries;
static Result sLimitRc, sLimitReadRc;
static int sStarted;                         /* the thread is running now  */
static int sThreadRan;                       /* ...or ever did: the reports
                                              * are written after the exit */
static uint32_t sSink;

static void probe(void *arg)
{
    uint32_t x = 1u;

    (void)arg;
    while (__atomic_load_n(&sRunning, __ATOMIC_ACQUIRE)) {
        if (__atomic_load_n(&sJob, __ATOMIC_ACQUIRE)) {
            u64 t0 = svcGetSystemTick();

            pc_audio_mix(sStage, sMixSteps);
            sMixTicks += svcGetSystemTick() - t0;
            __atomic_store_n(&sJob, 0, __ATOMIC_RELEASE);
            LightEvent_Signal(&sDone);
            continue;
        }
        if (sSpin) {
            x = loop_once(x);
            sLoops++;
            continue;
        }
        /* Idle: sleep until a job is posted (or the exit wakes us). The
         * manual says the system cannot use a reserved slice anyway, but a
         * thread spinning in it is still a thread the kernel schedules,
         * and there is nothing to count unless `probe` asked for it. */
        LightEvent_Wait(&sPost);
    }
    sSink = x;
}

/* The guest's thread: the mix posted last frame, into the ring. A no-op
 * when nothing is posted, so every report and the exit can call it. */
static void mix_settle(void)
{
    u64 t0, w;

    if (!sMixPending) {
        return;
    }
    t0 = svcGetSystemTick();
    if (__atomic_load_n(&sJob, __ATOMIC_ACQUIRE)) {
        sWaits++;               /* core 1 had the whole game frame and was
                                 * still at it: the number a console answers */
    }
    LightEvent_Wait(&sDone);    /* always: it consumes this job's one signal */
    w = svcGetSystemTick() - t0;
    sWaitTicks += w;
    if (w > sWaitMax) {
        sWaitMax = w;
    }
    pc_audio_commit(sStage, sMixSteps);
    sMixPending = 0;
}

static void mix_inline(unsigned steps)
{
    while (steps > 0) {
        unsigned n = steps < CORE1_STAGE ? steps : CORE1_STAGE;

        pc_audio_mix(sStage, n);
        pc_audio_commit(sStage, n);
        steps -= n;
    }
    sInline++;
}

/* pc_audio_advance()'s body when this file owns the order (12.2). */
static void offload(uint64_t cycles)
{
    unsigned steps;

    mix_settle();
    steps = pc_audio_prepare(cycles);
    if (steps == 0) {
        return;
    }
    if (!sStarted || !sMixOn || steps > CORE1_STAGE) {
        mix_inline(steps);
        return;
    }
    sMixSteps = steps;
    sMixPending = 1;
    __atomic_store_n(&sJob, 1, __ATOMIC_RELEASE);
    LightEvent_Signal(&sPost);
    sOffloaded++;
}

static void knobs_read(void)
{
    FILE *f = fopen("sdmc:/3ds/pokeplatinum/core1.txt", "r");
    char word[16];

    while (f != NULL && fscanf(f, "%15s", word) == 1) {
        if      (!strcmp(word, "nomix"))    sMixOn = 0;
        else if (!strcmp(word, "mix"))      { sMixOn = 1; sProbeOn = 1; }
        else if (!strcmp(word, "nothread")) { sProbeOn = 0; sMixOn = 0; }
        else if (!strcmp(word, "noprobe"))  { sProbeOn = 0; sMixOn = 0; }
        else if (!strcmp(word, "probe"))    { sSpin = 1; sProbeOn = 1; }
    }
    if (f != NULL) {
        fclose(f);
    }
}

int core1_init(void)
{
    u64 t0, t1;
    uint32_t x = 1u;

    knobs_read();
    /* The order is this file's whether or not a thread comes up: with none,
     * offload() mixes inline, which is pc_audio_advance()'s own order. */
    if (pc_audio_set_offload != NULL && pc_audio_prepare != NULL
        && pc_audio_mix != NULL && pc_audio_commit != NULL) {
        pc_audio_set_offload(offload);
    }
    if (!sProbeOn) {
        return -1;
    }

    /*
     * The ask steps down from the manual's ceiling until one is granted, and
     * the report says which. Never above 30: the console granted 80 on
     * 2026-09-10 and the GPU's service thread, which lives on this core,
     * lost the reservation whether the mix used it or not.
     */
    {
        static const u32 kAsks[] = { CORE1_LIMIT, 25u, 20u, 10u, 5u };
        unsigned i;

        for (i = 0; i < sizeof kAsks / sizeof kAsks[0]; i++) {
            sLimitAsked = kAsks[i];
            sLimitTries = i + 1u;
            sLimitRc = APT_SetAppCpuTimeLimit(kAsks[i]);
            if (R_SUCCEEDED(sLimitRc)) {
                break;
            }
        }
    }
    sLimitReadRc = APT_GetAppCpuTimeLimit(&sLimitGot);

    /* Core 0, alone, for one VBlank interval: the yardstick. Measured on the
     * tick counter rather than assumed from the refresh, so a VBlank that
     * came late does not read as a faster core. */
    gspWaitForVBlank();
    t0 = svcGetSystemTick();
    sCalib = 0;
    do {
        x = loop_once(x);
        sCalib++;
        t1 = svcGetSystemTick();
    } while (t1 - t0 < 4481136ull);          /* one refresh, 3ds_frame.h */
    sSink = x;

    LightEvent_Init(&sDone, RESET_ONESHOT);
    LightEvent_Init(&sPost, RESET_ONESHOT);
    sRunning = 1;
    sThread = threadCreate(probe, NULL, CORE1_STACK, CORE1_PRIO, 1, false);
    if (sThread == NULL) {
        sRunning = 0;
        return -1;
    }
    sStarted = 1;
    sThreadRan = 1;
    {
        u32 id = 0;

        if (R_SUCCEEDED(svcGetThreadId(&id, threadGetHandle(sThread)))) {
            cpu_bind_core1(id);
        }
    }
    return 0;
}

void core1_frame(void)
{
    uint32_t now = sLoops;
    u64 tick = svcGetSystemTick();

    if (!sStarted) {
        return;
    }
    if (sFrames == 0) {
        /* The first sample opens the span; what the probe did before the
         * game's first frame is not the game's. */
        sFirstTick = tick;
        sLast = now;
    } else {
        sSum += (unsigned long long)(uint32_t)(now - sLast);
        sLast = now;
    }
    sLastTick = tick;
    sFrames++;
}

void core1_report(FILE *f)
{
    fprintf(f, "core1-share %u%% loops %llu ticks %llu frames %lu calib %lu"
               " limit %u asked %u tries %u rc %08lX read %08lX thread %d\n",
            share_percent(sSum, sLastTick - sFirstTick, sCalib), sSum,
            (unsigned long long)(sLastTick - sFirstTick), sFrames, sCalib,
            (unsigned)sLimitGot, (unsigned)sLimitAsked, sLimitTries,
            (unsigned long)sLimitRc, (unsigned long)sLimitReadRc, sThreadRan);
    /* 12.2: where the mix ran, how often the guest's thread had to wait for
     * it, and what it cost core 1 -- the mix's span per offloaded frame. */
    {
        unsigned long waitMean = sOffloaded
            ? perf_ticks_to_cms(sWaitTicks / sOffloaded) : 0ul;
        unsigned long waitMax = perf_ticks_to_cms(sWaitMax);
        unsigned long mixMean = sOffloaded
            ? perf_ticks_to_cms(sMixTicks / sOffloaded) : 0ul;

        fprintf(f, "core1-mix mode %s offloaded %lu inline %lu waits %lu"
                   " wait-ms %lu.%02lu max %lu.%02lu mix-ms %lu.%02lu\n",
                sThreadRan && sMixOn ? "core1" : "main", sOffloaded, sInline,
                sWaits, waitMean / 100, waitMean % 100, waitMax / 100,
                waitMax % 100, mixMean / 100, mixMean % 100);
    }
}

void core1_exit(void)
{
    if (!sStarted) {
        return;
    }
    /* The mix posted last frame, first: committed, so the hash and the
     * counts the reports read cover every frame that was mixed. */
    mix_settle();
    __atomic_store_n(&sRunning, 0, __ATOMIC_RELEASE);
    LightEvent_Signal(&sPost);      /* wake a sleeping thread so it can leave */
    (void)threadJoin(sThread, 1000000000ull);
    threadFree(sThread);
    sStarted = 0;
}
#else
int core1_init(void) { return -1; }
void core1_frame(void) {}
void core1_report(FILE *f)
{
    fprintf(f, "core1-share 0%% loops 0 ticks 0 frames 0 calib 0 limit 0 asked %u tries 0 rc 0 read 0 thread 0\n", (unsigned)CORE1_LIMIT);
    fprintf(f, "core1-mix mode main offloaded 0 inline 0 waits 0 wait-ms 0.00 max 0.00 mix-ms 0.00\n");
}
void core1_exit(void) {}
#endif

#define CHECK(cond)                                                          \
    do {                                                                     \
        ran++;                                                               \
        if (!(cond)) {                                                       \
            fprintf(stderr, "  3ds_core1.c:%d failed\n", __LINE__);          \
            bad++;                                                           \
        }                                                                    \
    } while (0)

int core1_selftest(int *ranOut)
{
    int ran = 0, bad = 0;

    /* The loop is a function of its seed and nothing else. */
    CHECK(loop_once(1u) == loop_once(1u));
    CHECK(loop_once(1u) != loop_once(2u));
    /* The share: a probe that completes in one refresh what one core
     * completes alone is 100%, over two refreshes 50%, and a frame twice as
     * long as a refresh does not double it; rounding is to nearest; nothing
     * divides by zero. */
    CHECK(share_percent(100ull, CORE1_REFRESH, 100ul) == 100u);
    CHECK(share_percent(100ull, 2ull * CORE1_REFRESH, 100ul) == 50u);
    CHECK(share_percent(200ull, 2ull * CORE1_REFRESH, 100ul) == 100u);
    CHECK(share_percent(333ull, 10ull * CORE1_REFRESH, 100ul) == 33u);
    CHECK(share_percent(335ull, 10ull * CORE1_REFRESH, 100ul) == 34u);
    CHECK(share_percent(1ull, 0ull, 100ul) == 0u);
    CHECK(share_percent(1ull, CORE1_REFRESH, 0ul) == 0u);

    if (ranOut != NULL) {
        *ranOut = ran;
    }
    return bad;
}
