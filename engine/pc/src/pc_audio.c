/*
 * The port's audio output surface (carried for 4.1).
 *
 * This file is the port's own code, not melonDS's: pc/hw/pc_spu.c is the device
 * and this is where its samples go. PC_DUMP_AUDIO=path writes the WAV. The split is the one Phase 3 insisted on
 * for the renderer and the argument is the same one -- "the model must produce
 * an in-memory buffer, with the file dump and any host audio device as two
 * independent consumers of it" -- because retrofitting headless behind an
 * already-written SDL path is a refactor of the whole output chain.
 *
 * WHAT DRIVES IT (pokeplatinum): OS_Halt's frame boundary calls
 * pc_audio_advance() with one frame of guest cycles right after the sound
 * driver's pump (pc_arm7snd.c), and that is the only clock involved: the
 * port has no host clock call anywhere, so the sample rate here is exactly
 * guest cycles over the mixer's step -- 1024 of them, the console's, unless
 * PC_AUDIO_RATE asks the SPU for a finer one (pc_spu_set_output) -- and a
 * run's audio is as reproducible as its guest memory. A slow host produces
 * the same samples, later. The file itself is pokediamond's
 * pc/src/pc_audio.c, carried whole.
 *
 * WHY THE RING NEVER BLOCKS. Same contract as pc/src/pc_view.c: the port must
 * not wait for a consumer, or a listener would change the timing of a run and
 * --state-digest would stop being a function of the command line. A reader that
 * falls behind loses the oldest frames and pc_audio_overruns() counts them.
 */

#include "pc_bench.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pc_spu.h"

/* Two seconds at the console's rate and 1.4 at 48,000 Hz, which is more than
 * a run can plausibly get ahead of a consumer between two frames. */
#define RING_FRAMES 65536u

static int16_t  ring[RING_FRAMES * 2];
static unsigned ring_write;
static unsigned ring_read;
static unsigned ring_level;

static uint64_t audio_frames;
static uint64_t audio_overruns;

/*
 * 12.2 (3DS): THE MIX CAN RUN ON ANOTHER CORE, ONE FRAME BEHIND. The frame
 * boundary is split into three steps a caller may run on two threads --
 * prepare (the registers: configure and latch, on the guest's thread), mix
 * (samples into a buffer, anywhere), commit (the buffer into the ring and
 * the WAV, on the guest's thread) -- and an offload hook that owns the
 * order. Without one, pc_audio_advance() runs the three in a row and the
 * ring and the WAV get exactly the samples they always did.
 *
 * The PCM hash is over every sample in MIX order and is published at
 * commit, so what a report reads covers exactly the frames the ring has;
 * two runs, one thread and two, must publish the same hash over the same
 * frames -- that is the gate a second core has to pass.
 */
#define AUDIO_STAGE 4096u
static int16_t stage[AUDIO_STAGE * 2];
static void (*audio_offload)(uint64_t cycles);
static uint64_t pcm_hash_mixing = 0xcbf29ce484222325ull;   /* FNV-1a 64 */
static uint64_t pcm_hash_published = 0xcbf29ce484222325ull;
static uint64_t audio_mixed;

static FILE    *wav;
static uint32_t wav_frames;

/* ------------------------------------------------------------------ */
/* The ring                                                            */
/* ------------------------------------------------------------------ */

static void ring_push(int16_t l, int16_t r)
{
    ring[ring_write * 2 + 0] = l;
    ring[ring_write * 2 + 1] = r;
    ring_write = (ring_write + 1) % RING_FRAMES;

    if (ring_level == RING_FRAMES) {
        ring_read = (ring_read + 1) % RING_FRAMES;
        audio_overruns++;
    } else {
        ring_level++;
    }
}

unsigned pc_audio_read(int16_t *dst, unsigned frames)
{
    unsigned n = 0;

    while (n < frames && ring_level > 0) {
        dst[n * 2 + 0] = ring[ring_read * 2 + 0];
        dst[n * 2 + 1] = ring[ring_read * 2 + 1];
        ring_read = (ring_read + 1) % RING_FRAMES;
        ring_level--;
        n++;
    }
    return n;
}

uint64_t pc_audio_frames(void)   { return audio_frames; }
uint64_t pc_audio_overruns(void) { return audio_overruns; }
uint64_t pc_audio_mixed(void)    { return audio_mixed; }
uint64_t pc_audio_pcm_hash(void) { return pcm_hash_published; }

void pc_audio_set_offload(void (*fn)(uint64_t cycles))
{
    audio_offload = fn;
}

/* ------------------------------------------------------------------ */
/* The WAV file                                                        */
/* ------------------------------------------------------------------ */

/*
 * RIFF/WAVE, 16-bit stereo little-endian. The two length fields are written
 * again at close, so a run killed by a signal still leaves a header claiming
 * zero frames rather than a plausible wrong number -- and every media player
 * and Python's own `wave` module will read what is there anyway.
 *
 * The rate is the mixer's, pc_spu_rate(). By default that is the guest's:
 * 33,513,982 / 1024 = 32,728 Hz, not the 32,768 Hz the DS is usually said to
 * run at. That figure is what the port's own VBlank spacing gives
 * (pc/src/pc_irq.c), and writing 32,768 there would make a dump play 0.1%
 * fast for the sake of a rounder number.
 */

/*
 * THE OUTPUT MODE, FROM THE ENVIRONMENT, ONCE. PC_AUDIO_RATE=HZ and
 * PC_AUDIO_INTERP=none|linear|cosine|cubic (pc_spu_set_output). Read on the
 * first call of either entry point below rather than at a fixed init, because
 * the WAV header wants the rate at open and the mixer wants it before its
 * first step, and which of those comes first depends on the boot. Unset is
 * the console, exactly; a value the SPU refuses is said on stderr and the
 * console's answer stands, since a port that went silent over a typo would be
 * worse than one that ignored it.
 */
static void audio_configure(void)
{
    static int done;
    static const char *const names[] = { "none", "linear", "cosine", "cubic" };
    const char *rate = getenv("PC_AUDIO_RATE");
    const char *interp = getenv("PC_AUDIO_INTERP");
    uint32_t hz = 0;
    enum pc_spu_interp mode = PC_SPU_INTERP_NONE;
    unsigned i;

    if (done) {
        return;
    }
    done = 1;
    if (rate != NULL && rate[0] != '\0') {
        hz = (uint32_t)strtoul(rate, NULL, 10);
    }
    if (interp != NULL && interp[0] != '\0') {
        for (i = 0; i < sizeof names / sizeof names[0]; i++) {
            if (strcmp(interp, names[i]) == 0) {
                mode = (enum pc_spu_interp)i;
                break;
            }
        }
        if (i == sizeof names / sizeof names[0]) {
            fprintf(stderr, "pc-audio: PC_AUDIO_INTERP=%s is not none, "
                            "linear, cosine or cubic; the console's hold "
                            "stands\n", interp);
        }
    }
    if (pc_spu_set_output(hz, mode) != 0) {
        fprintf(stderr, "pc-audio: PC_AUDIO_RATE=%s is outside 8000..192000; "
                        "the console's rate stands\n", rate);
        (void)pc_spu_set_output(0, mode);
    }
}

static void wr32(FILE *f, uint32_t v)
{
    unsigned char b[4] = { (unsigned char)v, (unsigned char)(v >> 8),
                           (unsigned char)(v >> 16), (unsigned char)(v >> 24) };
    (void)fwrite(b, 1, 4, f);
}

static void wr16(FILE *f, uint32_t v)
{
    unsigned char b[2] = { (unsigned char)v, (unsigned char)(v >> 8) };
    (void)fwrite(b, 1, 2, f);
}

int pc_audio_open_dump(const char *path)
{
    extern int atexit(void (*)(void));
    static int armed;

    if (wav != NULL) {
        return -1;
    }
    audio_configure();
    /* The run this port has ends in exit() from the frame limit;
     * pokediamond closed the WAV from its CLI teardown, this port from
     * atexit, so the header's length fields are real either way. */
    if (!armed) {
        armed = 1;
        (void)atexit(pc_audio_close);
    }
    wav = fopen(path, "wb");
    if (wav == NULL) {
        fprintf(stderr, "pc-audio: cannot write %s\n", path);
        return -1;
    }
    wav_frames = 0;

    (void)fwrite("RIFF", 1, 4, wav);
    wr32(wav, 36);                      /* fixed up at close */
    (void)fwrite("WAVEfmt ", 1, 8, wav);
    wr32(wav, 16);                      /* PCM fmt chunk size */
    wr16(wav, 1);                       /* PCM */
    wr16(wav, 2);                       /* stereo */
    wr32(wav, pc_spu_rate());
    wr32(wav, pc_spu_rate() * 4);       /* byte rate */
    wr16(wav, 4);                       /* block align */
    wr16(wav, 16);                      /* bits */
    (void)fwrite("data", 1, 4, wav);
    wr32(wav, 0);                       /* fixed up at close */
    /*
     * Flushed here and again at every frame boundary, which is pc_video.c's
     * manifest contract for the same reason: the run this port has today ends in
     * a fatal signal, atexit() does not run, and a header left in a FILE buffer
     * is a zero-byte file rather than a file saying "no samples". A test that
     * asked whether --dump-audio wrote anything got 0 bytes before this line
     * existed.
     */
    (void)fflush(wav);
    return ferror(wav) ? -1 : 0;
}

void pc_audio_close(void)
{
    if (wav == NULL) {
        return;
    }
    if (fseek(wav, 4, SEEK_SET) == 0) {
        wr32(wav, 36 + wav_frames * 4);
        if (fseek(wav, 40, SEEK_SET) == 0) {
            wr32(wav, wav_frames * 4);
        }
    }
    (void)fclose(wav);
    wav = NULL;
}

/* ------------------------------------------------------------------ */
/* The frame boundary                                                  */
/* ------------------------------------------------------------------ */

/*
 * Where samples go the moment they exist. pc/src/pc_view.c registers its
 * shared-ring publisher here; without a viewer the sink stays NULL and the
 * internal ring is drained at the frame boundary as before. A function
 * pointer rather than a weak symbol, because the Windows link resolves weak
 * externals differently enough to have cost a night already.
 */
static void (*audio_sink)(void);

void pc_audio_set_sink(void (*sink)(void))
{
    audio_sink = sink;
}

unsigned pc_audio_prepare(uint64_t cycles)
{
    uint64_t steps;

    /*
     * The registers first, then the samples they describe. A guest that set a
     * channel up during the frame just ended should be heard in this frame's
     * samples rather than the next one's, and the latch is what carries the
     * writes across -- see pc/hw/pc_spu.c for why this is a latch and not a
     * store hook.
     */
    audio_configure();
    (void)pc_spu_latch();

    steps = pc_spu_steps_for(cycles);
    return steps > 0xFFFFFFFFull ? 0xFFFFFFFFu : (unsigned)steps;
}

void pc_audio_mix(int16_t *dst, unsigned steps)
{
    unsigned i;

    for (i = 0; i < steps; i++) {
        int16_t s[2];

        {
            PC_BENCH_BEGIN(bench_t);
            pc_spu_mix(s);
            PC_BENCH_END(PC_BENCH_AUDIO, bench_t);
        }
        dst[i * 2 + 0] = s[0];
        dst[i * 2 + 1] = s[1];
        /* Four bytes a sample frame, little-endian, whatever the host is. */
        pcm_hash_mixing = (pcm_hash_mixing ^ (uint8_t)s[0]) * 0x100000001b3ull;
        pcm_hash_mixing = (pcm_hash_mixing ^ (uint8_t)(s[0] >> 8)) * 0x100000001b3ull;
        pcm_hash_mixing = (pcm_hash_mixing ^ (uint8_t)s[1]) * 0x100000001b3ull;
        pcm_hash_mixing = (pcm_hash_mixing ^ (uint8_t)(s[1] >> 8)) * 0x100000001b3ull;
        audio_mixed++;
    }
}

static void (*audio_overlay)(int16_t *dst, unsigned frames, uint32_t rate);

void pc_audio_set_overlay(void (*fn)(int16_t *dst, unsigned frames, uint32_t rate))
{
    audio_overlay = fn;
}

void pc_audio_commit(const int16_t *src, unsigned steps)
{
    static int16_t over[AUDIO_STAGE * 2];
    static int overlaid;
    uint32_t was = wav_frames;
    unsigned i;

    /* The overlay mixes into a copy, a stage at a time, so `src` (which the
     * offload may still own) is never written; each stage then goes through
     * the ordinary commit below, ring, dump and sink alike. */
    if (audio_overlay != NULL && steps > 0 && !overlaid) {
        unsigned done = 0;

        overlaid = 1;
        while (done < steps) {
            unsigned n = steps - done < AUDIO_STAGE ? steps - done : AUDIO_STAGE;

            memcpy(over, src + done * 2, n * 2 * sizeof(int16_t));
            audio_overlay(over, n, pc_spu_rate());
            pc_audio_commit(over, n);
            done += n;
        }
        overlaid = 0;
        return;
    }

    /*
     * The SPU's own bits, published before the guest runs again. The mix is
     * where a one-shot sample reaches its end and the SPU clears bit 31; the
     * latch that used to be the only thing publishing that sits a whole frame
     * away, on the far side of the driver's next pass, so without this the
     * driver polls a channel it has already finished and reads "still
     * playing" -- then fades it, and the fade replays as a keyon. Commit runs
     * on the guest's thread (the 3DS offload splits prepare/mix/commit and
     * keeps this one there), which is what makes it the right place rather
     * than the end of pc_audio_mix.
     */
    pc_spu_publish();

    for (i = 0; i < steps; i++) {
        ring_push(src[i * 2 + 0], src[i * 2 + 1]);
        audio_frames++;

        if (wav != NULL) {
            wr16(wav, (uint32_t)(uint16_t)src[i * 2 + 0]);
            wr16(wav, (uint32_t)(uint16_t)src[i * 2 + 1]);
            wav_frames++;
        }
    }
    pcm_hash_published = pcm_hash_mixing;

    if (steps > 0 && audio_sink != NULL) {
        audio_sink();
    }

    if (wav != NULL && wav_frames != was) {
        (void)fflush(wav);
    }
}

void pc_audio_advance(uint64_t cycles)
{
    unsigned steps;

    if (audio_offload != NULL) {
        audio_offload(cycles);
        return;
    }

    steps = pc_audio_prepare(cycles);
    while (steps > 0) {
        unsigned n = steps < AUDIO_STAGE ? steps : AUDIO_STAGE;

        pc_audio_mix(stage, n);
        pc_audio_commit(stage, n);
        steps -= n;
    }
}
