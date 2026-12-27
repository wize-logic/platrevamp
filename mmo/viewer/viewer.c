/*
 * viewer.c — platrevamp-view, the window this project owns.
 *
 * The game process is 32-bit (its struct layouts are the console's) and the
 * host's SDL2 is a 64-bit ELF, so the two cannot meet in a link: the game
 * publishes frames into a shared page and this program presents them.
 * include/view_channel.h is that page and is the only thing the two sides agree
 * on — `make viewcheck` compares it to the publisher's own header, so nothing
 * here needs the engine checkout to build or to run.
 *
 *   $ PC_VIEW=platrevamp ./build/fused/pokeplatinum &
 *   $ ./build/platrevamp-view platrevamp
 *
 * Derived from the base engine's pc/sdl/pcview.c (GPLv3): its seqlock read, its
 * audio cushion, its layouts and its scalers are carried as code rather than
 * re-derived, because they have an oracle we can run. What is ours is the shape
 * around them — this window is platrevamp's, it opens before the channel exists
 * rather than after, and it says what is wrong ON SCREEN, where a player is
 * looking, instead of on a stderr nobody sees.
 *
 * origin: engine | viewer_size_to_frame — the seqlock read, the audio cushion,
 * the layouts and the scalers from pc/sdl/pcview.c; see ORIGINS.md
 *
 * Presentation, sound and the guard live here; what the player does with a
 * keyboard, a mouse or a gamepad lives in view_input.c, and typed characters
 * travel on a page of their own (text_channel.h says why).
 */

#include <SDL.h>

#include <errno.h>
#include <stdarg.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "platform.h"
#include "view_channel.h"
#include "view_hd3d.h"
#include "view_font.h"
#include "view_geom.h"
#include "view_hud.h"
#include "view_input.h"
#include "view_status.h"
#include "view_ui.h"
#include "view_ui_bar.h"
#include "view_ui_chat.h"
#include "view_ui_draw.h"
#include "view_ui_game.h"
#include "view_ui_party.h"
#include "view_ui_wins.h"

#define VIEW_NAME    "Platinum Revamped"
#define VIEW_DEFAULT_CHANNEL "platrevamp"

/* ------------------------------------------------------------------ */
/* Options                                                             */
/* ------------------------------------------------------------------ */

struct view_opts {
    const char *name;         /* the shm channel the game's PC_VIEW= names */
    int scale;                /* 0 = auto (display table); else 1..8 x composed */
    int win_w, win_h;         /* --size WxH, 0 = not set */
    int layout;
    int rs;                   /* render scale, 1..4 */
    int filter;
    int integer;              /* scale by whole source pixels only */
    int aspect;
    int fullscreen;
    int no_audio;
    int offline;              /* no server behind the window: no chat, and no
                               * bar button that would have to ask one */
    const char *audio_device;
    const char *shot;         /* write one composed frame here and exit */
    const char *record;       /* --record PATH: every game frame, composed, raw */
    const char *clicks;       /* --clicks PATH: scripted pointer presses */
    const char *shots;        /* where F12 writes; NULL means here */
    const char *bind;         /* --bind PAD=KEY[,...], applied once SDL is up */
    int wait_ms;              /* how long to wait for the game before giving up */
    int hud_dump;             /* print each hud snapshot to stderr */
    int ui_screen;            /* VIEW_UI_CANVAS_*: where the UI layer starts */
    const char *theme;        /* --theme DIR: retail's art for the UI layer */
};

/* ------------------------------------------------------------------ */
/* The channel                                                         */
/* ------------------------------------------------------------------ */

enum attach_result {
    ATTACH_OK,
    ATTACH_NO_CHANNEL,    /* nothing is published under that name yet */
    ATTACH_NO_MAGIC,      /* a page is, but it is not stamped as one of ours —
                           * not filled in yet, or not ours at all */
    ATTACH_BAD_VERSION    /* it is, and it is not the one we can read */
};

struct viewer {
    struct platrevamp_view_shm *shm;
    mmo_shm page;                /* kept mapped: the name going away is the
                                  * session ending (platform.h) */
    uint32_t their_version;      /* what a rejected page said it was */
    SDL_Window *win;
    SDL_Renderer *ren;
    /* The world's own window, on a handheld's other panel (geom.apart), or
     * NULL where one window has both screens. tex[0] and the plates are made
     * by whichever renderer draws them, which viewer_world_ren names. */
    SDL_Window *top_win;
    SDL_Renderer *top_ren;
    /* The frame textures' format: XRGB8888 where the renderer takes it as it
     * is, else ARGB8888 drawn without blending (pick_frame_format). */
    Uint32 frame_fmt;
    SDL_Texture *tex[2];         /* [0] top screen, [1] touch screen */
    SDL_Texture *msg;            /* the message screen, when there is one */
    struct view_status status;   /* where the game says its session stands */
    struct view_hud hud;         /* the game's hud page: chat, plates, state */
    SDL_Texture *plate_tex;      /* scratch for one nameplate at a time */
    int plate_tw, plate_th;
    struct view_ui_gpu ui_gpu;   /* the one glyph cache every host UI draws with */
    struct view_ui_layer ui;     /* the whole-window UI layer (view_ui.h) */
    struct view_ui_chat ui_chat; /* its first element: the chat box */
    /* Retail's in-game UI: the party strip on the right edge, the frames a
     * HUD entry raises, and the bar itself, which is registered last so its
     * popup is over everything. mmo/docs/UI.md. */
    struct view_ui_party ui_party;
    struct view_ui_wins  ui_wins;
    struct view_ui_bar   ui_bar;
    uint64_t status_changed_ms;  /* when it last said something different */
    int vsync;
    int src_w, src_h;            /* the last frame's published size */
    int sec;                     /* the smart layout's touch screen, per cent */
    int sized;                   /* the window has been sized to a real frame */
    uint64_t torn, presented;
    uint32_t *scaled[2];
    uint32_t *mid;               /* scale2x rs==4 scratch */
    /* The scale each texture's picture was uploaded at: the render scale,
     * except engine A's screen while the GPU combines its 3D layer, which
     * holds the native composite (viewer_present). */
    int tex_rs[2];
};

static void view_sleep_ms(int ms)
{
    mmo_plat_sleep_us((unsigned)ms * 1000u);
}

/*
 * One attempt, no waiting: the caller is a frame loop with a window already on
 * screen, so waiting belongs to it and not to this.
 */
static enum attach_result viewer_attach(struct viewer *vw, const char *name)
{
    struct platrevamp_view_shm *shm;

    if (vw->shm != NULL) return ATTACH_OK;
    if (mmo_shm_attach(&vw->page, name, sizeof *shm, 1) != 0)
        return ATTACH_NO_CHANNEL;
    shm = (struct platrevamp_view_shm *)vw->page.addr;

    /*
     * The page exists before it is filled in — the game creates it and then
     * writes the magic — so "no magic yet" is a wait and not a refusal. A
     * version that disagrees is a refusal: every field below it has moved, and
     * drawing anyway is the skewed picture the protocol names by name.
     */
    /* Every failure below lets the mapping go before it returns. This is a
     * frame loop: a refusal that kept its mapping would take a fresh one every
     * frame until the game published, and on Windows a section handle each
     * time with it. */
    if (shm->magic != PLATREVAMP_VIEW_MAGIC) {
        mmo_shm_close(&vw->page);
        vw->shm = NULL;
        return ATTACH_NO_MAGIC;
    }
    if (shm->version != PLATREVAMP_VIEW_VERSION) {
        vw->their_version = shm->version;
        mmo_shm_close(&vw->page);
        vw->shm = NULL;
        return ATTACH_BAD_VERSION;
    }
    /* Version 7 was not bumped when the pixel arrays grew, so a page with our
     * magic can still have keys and audio sitting past the picture we mapped.
     * The object's own size is that layout. */
    if (!mmo_shm_size_matches(&vw->page, sizeof *shm)) {
        fprintf(stderr,
                "platrevamp-view: page is %llu bytes, this window is %zu; "
                "keys and sound sit past the picture. Rebuild the game "
                "and this window together.\n",
                (unsigned long long)mmo_shm_object_size(&vw->page),
                sizeof *shm);
        vw->their_version = shm->version;
        mmo_shm_close(&vw->page);
        vw->shm = NULL;
        return ATTACH_BAD_VERSION;
    }

    vw->shm = shm;
    /* WHO IS WATCHING. The game has no window; this process holds it, so the
     * game ends its run when this one goes away. Published at attach rather
     * than at the first frame, so a viewer that dies while still opening its
     * window is noticed too. */
    shm->in_viewer_pid = (uint32_t)mmo_plat_pid();
    shm->in_quit = 0;
    return ATTACH_OK;
}

/* ------------------------------------------------------------------ */
/* Sound                                                               */
/* ------------------------------------------------------------------ */

/*
 * The sound path's own log, because this window's stderr goes nowhere a
 * player can read on Windows. One file per run, in `logs/` beside the
 * install with the game's own log and everything else this client writes
 * (platform.h; PLATREVAMP_VIEW_LOG_DIR still overrides just this one). What
 * goes in it is the ring's arithmetic — backlog, drops, starves, trims —
 * which is exactly the part of "the sound is late" that a shot cannot show.
 */
static FILE *audio_log;

static void view_audio_log_open(void)
{
    const char *dir = getenv("PLATREVAMP_VIEW_LOG_DIR");
    char resolved[1024];
    char path[1200];

    if (dir == NULL || dir[0] == '\0') {
        if (mmo_plat_log_dir(resolved, sizeof resolved) != 0) return;
        dir = resolved;
    }
    snprintf(path, sizeof path, "%s%splatrevamp-view.log", dir, mmo_plat_sep());
    /* The previous run's ledger is kept as .1, the way the game's own log
     * keeps platrevamp.log.1: a session that ended badly is the one whose
     * ledger is wanted, and it used to be the one this fopen destroyed --
     * three runs' worth of it on 2026-09-12, at the three resolutions the
     * question was about. Windows will not rename over a file, so the old
     * .1 goes first; neither call's failure matters. */
    {
        char prev[sizeof path + 4];

        snprintf(prev, sizeof prev, "%s.1", path);
        remove(prev);
        rename(path, prev);
    }
    audio_log = fopen(path, "w");
    /* Line buffering is a POSIX promise and mingw's runtime does not keep it:
     * _IOLBF there means fully buffered, so the whole ledger sat in a 4 KB
     * buffer and died with the process every time the front door stopped the
     * window. Two Windows sessions' worth of it were zero bytes when a pitch
     * report needed reading (2026-09-08). Ask for no buffering at all and
     * flush besides -- a line a second is not worth a cleverer answer. */
    if (audio_log != NULL) setvbuf(audio_log, NULL, _IONBF, 0);
}

static void view_audio_logf(const char *fmt, ...)
{
    va_list ap;

    if (audio_log == NULL) return;
    fprintf(audio_log, "%8llu ", (unsigned long long)SDL_GetTicks64());
    va_start(ap, fmt);
    vfprintf(audio_log, fmt, ap);
    va_end(ap);
    fputc('\n', audio_log);
    fflush(audio_log);
}

/*
 * The game mixes into the shared ring; this end hands it to SDL. The callback
 * must ALWAYS fill its buffer: a run momentarily behind gets silence, not a
 * fragment of the last second. The tail is ours and the game never reads it, so
 * a viewer stopped in a debugger costs the game nothing.
 */
struct view_audio {
    const struct platrevamp_view_shm *v;
    uint32_t tail;             /* the ring frame the read head sits on */
    uint32_t frac;             /* how far past it, in 1/65536ths of a frame */
    uint32_t step;             /* ring frames per output frame, 16.16 */
    /*
     * ONE RING FRAME PER OUTPUT FRAME IS AN ASSUMPTION, and when it is wrong
     * every sound in the game is at the wrong pitch. `base` is the honest
     * ratio -- the rate the game says it mixes at over the rate the device
     * actually took, 16.16 -- and `step` is that ratio with the governor's
     * trim riding on it. They are the same number only when the device gave
     * us exactly what we asked for.
     *
     * This is what makes the pitch self-correcting rather than lucky. SDL is
     * allowed to hand back a rate of its own choosing (the frequency-change
     * retry in view_audio_open), the game can change its mixer's rate after
     * the window is up, and neither has to be caught in the act: the ratio is
     * recomputed from the page every pass, so the pitch follows the game
     * whatever either end does.
     */
    uint32_t base;             /* ring frames per output frame, 16.16 */
    uint32_t dev_rate;         /* what the device actually opened at */
    const int16_t *sinc;       /* (VIEW_SINC_PHASES + 1) x VIEW_SINC_TAPS, Q14 */
    long integral;             /* the governor's learned rate difference,
                                * 16.16 either side of base */
    long backlog_avg;          /* the backlog the governor steers by: a
                                * four-second average, 0 until started */
    uint64_t dropped;
    uint64_t starved;
    uint64_t trimmed;
};

/* One ring frame per output frame in the step's fixed point, and how far
 * either side of it the governor below may go. Half a per cent is eight cents
 * of pitch at the very ends of the range, and the mismatches it has to absorb
 * are a third of that: wider would buy nothing and could be heard. */
#define VIEW_STEP_ONE   65536u
#define VIEW_STEP_SWING   328u          /* 0.5 % */
/* How far the step may move per pass of the governor, which runs once a
 * second -- and it has to actually run once a second for this to mean what
 * it says. It ran every frame until 2026-09-10, so the walk below was
 * sixty times faster than written: measured on the RG556, the rate went
 * from +0.29% to the -0.50% clamp inside a second of a stall, an eight-cent
 * bend the ear reads as the music sagging. A rate that jumps is a pitch
 * that jumps; at one pass a second this walks out a drift of a third of a
 * per cent in about six seconds, which no ear follows, and a stall is the
 * pacer's to make up (it does, now), not this reader's. */
#define VIEW_STEP_SLEW     32u
#define VIEW_GOVERNOR_MS 1000u

static void view_ring_frame(const struct platrevamp_view_shm *v, uint32_t i,
                            int *l, int *r)
{
    uint32_t s = v->audio[i % PLATREVAMP_VIEW_AUDIO_FRAMES];

    *l = (int16_t)(uint16_t)(s & 0xFFFFu);
    *r = (int16_t)(uint16_t)(s >> 16);
}

/*
 * THE RING IS READ AT A RATE, NOT A FRAME AT A TIME, and that is half of the
 * governor further down.
 *
 * The game and the audio device share no clock. The game mixes one frame's
 * audio per simulated frame, so what it makes in a wall second is its frame
 * rate times a constant; the device drains its own crystal's idea of 48,000.
 * The two are never equal, and the difference used to be taken out by DROPPING
 * whole frames a few at a time -- sixty seams a second in the waveform, heard
 * as a 60 Hz graininess over every held note and measured as exactly that.
 *
 * Reading with a fractional step spends the same difference as a pitch offset
 * instead. Half a per cent is eight cents; the mismatches actually seen are a
 * third of that, and no seam is left in the waveform at all.
 *
 * HOW THE FRAME BETWEEN TWO FRAMES IS MADE MATTERS, and leaning linearly
 * between the two neighbours -- what this did until 2026-09-11 -- was
 * reasoned to be a sub-sample delay with an error under an LSB. It is not.
 * A lean at fraction a reads a sinusoid at cos(pi f a / fs) of its height:
 * at the midpoint that is -0.7 dB at 6 kHz, -2 dB at 10 kHz and -5 dB at
 * 15 kHz. At a step of one and a fraction that never moves that is a fixed
 * treble shade nobody hears. At the handheld's +0.29 per cent the fraction
 * sweeps the whole way round 140 times a second, so every bright note
 * carried a 140 Hz tremolo of the treble, sidebands 140 Hz either side of
 * each partial -- a fine grain over sustained notes, on the one platform
 * that is display-locked and on none that is not. Which is what the owner
 * had been reporting.
 *
 * So each output frame is a windowed sinc over sixteen ring frames
 * (view_audio_sinc_build): flat to a hundredth of a decibel through 18 kHz
 * at every phase, and at phase zero the taps are exactly one and fifteen
 * zeros, so a device that took the game's rate still gets the ring's own
 * samples bit for bit. The table holds 128 phases and the taps are leaned
 * between the two nearest for the fraction's last nine bits, because a
 * phase snapped to a 128th of a frame is a delay error of up to four
 * thousandths of a frame, sawing at the sweep's harmonics and putting a
 * spur forty decibels under every treble partial; leaned, it is under
 * seventy. Thirty-two multiplies a channel a frame is nothing an audio
 * thread notices.
 *
 * THE SOUND LEANS BETWEEN FRAMES AND THE PICTURE MAY NOT. tests/pace_test.sh
 * holds the window to that, by a plain grep of this file -- see the note
 * there -- so this comment says "leaning" and means it.
 */
/* The step the callback last read the ring at and the ring frame it will
 * read next, for a tap in the same process (the handheld's shim records
 * them beside every burst) so a session's delivered stream can be
 * reproduced from the mixer's dump and compared, sample for sample. */
volatile uint32_t platrevamp_view_audio_step;
volatile uint32_t platrevamp_view_audio_tail;
volatile uint32_t platrevamp_view_audio_frac;

#define VIEW_SINC_TAPS   16
#define VIEW_SINC_PHASES 128
#define VIEW_SINC_BEFORE 7              /* frames behind the read head */
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* Bessel I0 by its series, enough for a Kaiser window. */
static double view_bessel_i0(double x)
{
    double sum = 1.0, term = 1.0, hx = x / 2.0;
    int k;

    for (k = 1; k < 40; k++) {
        term *= (hx / k) * (hx / k);
        sum += term;
        if (term < sum * 1e-12) break;
    }
    return sum;
}

/*
 * The table: sinc at the phase, under a Kaiser window (beta 6), each phase
 * scaled to sum to one so a constant passes as itself. Cutoff at the
 * Nyquist rate exactly, which is what makes phase zero the identity. Built
 * once when the device opens; 4 KB. Q14, because the identity's centre tap
 * is one and a Q15 one in sixteen bits is 32768, which is -32768: the first
 * build of this negated every frame at phase zero, a full-scale seam 140
 * times a second (measured 2026-09-11, 5,504 jumps in two minutes of the
 * title). Fourteen bits of fraction is still four times the resolution of
 * the samples.
 */
static int16_t *view_audio_sinc_build(void)
{
    /* One row past the last phase: phase 128 is phase 0 one frame on, so
     * the lean between phases 127 and 128 has a row to lean towards. */
    int16_t *tab = malloc(sizeof(int16_t) * (VIEW_SINC_PHASES + 1)
                          * VIEW_SINC_TAPS);
    const double beta = 6.0, half = VIEW_SINC_TAPS / 2.0;
    double i0b;
    int p, k;

    if (tab == NULL) return NULL;
    i0b = view_bessel_i0(beta);
    for (p = 0; p <= VIEW_SINC_PHASES; p++) {
        double h[VIEW_SINC_TAPS], sum = 0.0;
        double a = (double)p / VIEW_SINC_PHASES;
        long acc = 0;

        for (k = 0; k < VIEW_SINC_TAPS; k++) {
            double x = (double)(k - VIEW_SINC_BEFORE) - a;
            double r = x / half, w, sn;

            w = r * r < 1.0 ? view_bessel_i0(beta * sqrt(1.0 - r * r)) / i0b
                            : 0.0;
            sn = x == 0.0 ? 1.0 : sin(M_PI * x) / (M_PI * x);
            h[k] = sn * w;
            sum += h[k];
        }
        for (k = 0; k < VIEW_SINC_TAPS; k++) {
            long q = (long)floor(h[k] / sum * 16384.0 + 0.5);

            tab[p * VIEW_SINC_TAPS + k] = (int16_t)q;
            acc += q;
        }
        /* Rounding left the phase a unit or two off unity: the centre tap
         * takes the difference, so every phase sums to exactly 16384 and a
         * constant input is a constant output at every phase. */
        tab[p * VIEW_SINC_TAPS + VIEW_SINC_BEFORE] += (int16_t)(16384 - acc);
    }
    /* The one property everything above rests on, checked rather than
     * trusted: phase zero is one and fifteen zeros. */
    for (k = 0; k < VIEW_SINC_TAPS; k++) {
        int16_t want = k == VIEW_SINC_BEFORE ? 16384 : 0;

        if (tab[k] != want) {
            view_audio_logf("sinc: phase 0 tap %d is %d, not %d -- the table"
                            " is wrong and the plain lean is used", k,
                            (int)tab[k], (int)want);
            free(tab);
            return NULL;
        }
    }
    return tab;
}

static void view_audio_cb(void *arg, Uint8 *stream, int len)
{
    struct view_audio *a = (struct view_audio *)arg;
    unsigned want = (unsigned)len / (2 * sizeof(int16_t));
    int16_t *out = (int16_t *)stream;
    const struct platrevamp_view_shm *v = a->v;
    uint32_t head, frac, step;
    unsigned n = 0;

    if (v == NULL || v->magic != PLATREVAMP_VIEW_MAGIC
        || v->version != PLATREVAMP_VIEW_VERSION) {
        memset(stream, 0, (size_t)len);
        return;
    }
    head = __atomic_load_n(&v->audio_head, __ATOMIC_ACQUIRE);
    /* A reader a whole ring behind is being handed frames the writer has
     * already written over. Unsigned throughout, so this stays right across
     * the 2^32 wrap. */
    if (head - a->tail > PLATREVAMP_VIEW_AUDIO_FRAMES) {
        uint32_t lost = (head - a->tail) - PLATREVAMP_VIEW_AUDIO_FRAMES;

        a->dropped += lost;
        a->tail += lost;
        a->frac = 0;
    }
    frac = a->frac;
    step = a->step != 0 ? a->step
                        : (a->base != 0 ? a->base : VIEW_STEP_ONE);
    platrevamp_view_audio_step = step;
    platrevamp_view_audio_tail = a->tail;
    platrevamp_view_audio_frac = frac;
    /* Sixteen ring frames make one of these, seven behind the head and
     * eight from it on, so the loop stops eight short of the writer rather
     * than leaning on a frame that is not there yet. The seven behind were
     * played already and the writer is a cushion away from reaching them. */
    while (n < want && head - a->tail >= (uint32_t)(VIEW_SINC_TAPS - VIEW_SINC_BEFORE) + 1u) {
        if (a->sinc != NULL) {
            const int16_t *h0 = a->sinc
                + (frac >> (16 - 7)) * VIEW_SINC_TAPS;   /* 128 phases */
            const int16_t *h1 = h0 + VIEW_SINC_TAPS;     /* the next one */
            int32_t rem = (int32_t)(frac & 0x1FFu);      /* the last 9 bits */
            int32_t sl = 0, sr = 0;
            int l, r, k;

            for (k = 0; k < VIEW_SINC_TAPS; k++) {
                int32_t h = h0[k] + ((((int32_t)h1[k] - h0[k]) * rem) >> 9);

                view_ring_frame(v, a->tail + (uint32_t)k - VIEW_SINC_BEFORE,
                                &l, &r);
                sl += h * l;
                sr += h * r;
            }
            sl = (sl + 8192) >> 14;
            sr = (sr + 8192) >> 14;
            out[n * 2 + 0] = (int16_t)(sl > 32767 ? 32767 : sl < -32768 ? -32768 : sl);
            out[n * 2 + 1] = (int16_t)(sr > 32767 ? 32767 : sr < -32768 ? -32768 : sr);
        } else {
            /* No table (the malloc failed): the plain lean, as before. */
            int l0, r0, l1, r1;
            int w = (int)(frac >> 8);

            view_ring_frame(v, a->tail, &l0, &r0);
            view_ring_frame(v, a->tail + 1u, &l1, &r1);
            out[n * 2 + 0] = (int16_t)(l0 + (((l1 - l0) * w) >> 8));
            out[n * 2 + 1] = (int16_t)(r0 + (((r1 - r0) * w) >> 8));
        }
        n++;
        frac += step;
        a->tail += frac >> 16;
        frac &= 0xFFFFu;
    }
    a->frac = frac;
    if (n < want) {
        a->starved += want - n;
        memset(out + n * 2, 0, (size_t)(want - n) * 2 * sizeof(int16_t));
    }
}

/*
 * The ring's rate is whatever the page says: the console's 32,728 Hz, or the
 * finer rate the game's mixer was asked for (PC_AUDIO_RATE, 48,000 through
 * the launcher). The cushion and the governor's thresholds below were tuned
 * as frame counts at the console's rate, so they scale with it -- the same
 * milliseconds of latency whatever the stream.
 */
static uint32_t view_audio_rate(const struct platrevamp_view_shm *v)
{
    return v != NULL && v->audio_rate ? v->audio_rate : PLATREVAMP_VIEW_AUDIO_RATE;
}

static uint32_t view_audio_scaled(const struct platrevamp_view_shm *v,
                                  uint32_t frames_at_console)
{
    return (uint32_t)((uint64_t)frames_at_console * view_audio_rate(v)
                      / PLATREVAMP_VIEW_AUDIO_RATE);
}

/*
 * The ratio, from whatever the page says now over whatever the device took.
 * Answers 1.0 while either is unknown, which is the old assumption and the
 * only safe guess before there is anything better.
 */
static void view_audio_rebase(struct view_audio *a)
{
    uint32_t page = (a->v != NULL) ? a->v->audio_rate : 0;
    uint32_t was = a->base;

    if (page == 0 || a->dev_rate == 0) {
        a->base = VIEW_STEP_ONE;
    } else {
        a->base = (uint32_t)(((uint64_t)page << 16) / a->dev_rate);
    }
    if (a->base != was && was != 0) {
        view_audio_logf("rate: the game mixes at %u Hz into a %u Hz device, so "
                        "%u ring frames per output frame (was %u)",
                        (unsigned)page, (unsigned)a->dev_rate,
                        (unsigned)a->base, (unsigned)was);
    }
}

/*
 * Opened at the game's own rate with no SDL resampling allowed; a device that
 * cannot take it -- 32,728 Hz is the console's, and few devices take that as
 * it is -- fails and we retry letting SDL pick, the one case where it
 * resamples. Failure is never fatal: a window with no sound beats no window.
 * Returned paused — started once the ring holds a cushion.
 */
static SDL_AudioDeviceID view_audio_open(struct view_audio *a,
                                         const char *device)
{
    SDL_AudioSpec want, have;
    SDL_AudioDeviceID dev;

    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "platrevamp-view: no audio here (%s); the picture still "
                        "works.\n", SDL_GetError());
        return 0;
    }

    SDL_memset(&want, 0, sizeof want);
    want.freq     = (int)(a->v->audio_rate ? a->v->audio_rate
                                           : PLATREVAMP_VIEW_AUDIO_RATE);
    want.format   = AUDIO_S16SYS;
    want.channels = 2;
    /* 1024 frames is 31 ms at the console's rate and 21 ms at 48,000: short
     * enough to stay in step with the picture, long enough to ride a
     * scheduling hiccup. */
    want.samples  = 1024;
    want.callback = view_audio_cb;
    want.userdata = a;

    dev = SDL_OpenAudioDevice(device, 0, &want, &have, 0);
    if (dev == 0)
        dev = SDL_OpenAudioDevice(device, 0, &want, &have,
                                  SDL_AUDIO_ALLOW_FREQUENCY_CHANGE);
    if (dev == 0) {
        fprintf(stderr, "platrevamp-view: cannot open an audio device (%s); the "
                        "picture still works.\n", SDL_GetError());
        return 0;
    }
    a->dev_rate = (uint32_t)(have.freq > 0 ? have.freq : want.freq);
    if (a->sinc == NULL)
        a->sinc = view_audio_sinc_build();
    view_audio_rebase(a);
    fprintf(stderr, "platrevamp-view: audio at %d Hz%s%s\n", have.freq,
            device ? " on " : "", device ? device : "");
    /* The ratio at the top, because it is the one number that decides pitch:
     * 65536 is one ring frame per output frame and anything else is the
     * window correcting for a device that did not take the game's rate. A
     * pitch report is answered by this line before anything else is read. */
    view_audio_logf("open: want %d Hz have %d Hz, %u-frame device buffer, "
                    "ratio %u/65536%s%s",
                    want.freq, have.freq, (unsigned)have.samples,
                    (unsigned)a->base,
                    device ? " on " : "", device ? device : "");
    return dev;
}

static void view_list_audio_devices(void)
{
    int i, n;

    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "platrevamp-view: SDL audio: %s\n", SDL_GetError());
        return;
    }
    n = SDL_GetNumAudioDevices(0);
    for (i = 0; i < n; i++) printf("%s\n", SDL_GetAudioDeviceName(i, 0));
}

/* ------------------------------------------------------------------ */
/* Screenshots                                                         */
/* ------------------------------------------------------------------ */

/*
 * --clicks PATH: a pointer script for a window nobody is sitting at. One press
 * a line, "MS X Y" -- milliseconds after the window opened, window pixels --
 * posted as a move, a left press and a release, so the bar's keyless buttons
 * (Community, the GTL, Mail) can be raised for a capture under the dummy
 * driver. "MS wheel N" scrolls N notches where the pointer last was.
 */
#define VIEW_CLICKS_MAX 256
static struct { Uint64 at; int x, y, wheel; } view_clicks[VIEW_CLICKS_MAX];
static int view_clicks_n, view_clicks_next;

static void view_clicks_load(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[128];

    if (f == NULL) {
        fprintf(stderr, "platrevamp-view: --clicks %s: %s\n", path, strerror(errno));
        return;
    }
    while (fgets(line, sizeof line, f) != NULL && view_clicks_n < VIEW_CLICKS_MAX) {
        unsigned long long at;
        int x, y, n;

        if (sscanf(line, "%llu wheel %d", &at, &n) == 2) {
            view_clicks[view_clicks_n].at = at;
            view_clicks[view_clicks_n].wheel = n;
            view_clicks_n++;
        } else if (sscanf(line, "%llu %d %d", &at, &x, &y) == 3) {
            view_clicks[view_clicks_n].at = at;
            view_clicks[view_clicks_n].x = x;
            view_clicks[view_clicks_n].y = y;
            view_clicks[view_clicks_n].wheel = 0;
            view_clicks_n++;
        }
    }
    fclose(f);
}

static void view_clicks_post(Uint64 elapsed)
{
    static int px, py;

    while (view_clicks_next < view_clicks_n && view_clicks[view_clicks_next].at <= elapsed) {
        SDL_Event e;
        int i = view_clicks_next++;

        memset(&e, 0, sizeof e);
        if (view_clicks[i].wheel != 0) {
            e.type = SDL_MOUSEWHEEL;
            e.wheel.y = view_clicks[i].wheel;
            SDL_PushEvent(&e);
            continue;
        }
        px = view_clicks[i].x;
        py = view_clicks[i].y;
        e.type = SDL_MOUSEMOTION;
        e.motion.x = px;
        e.motion.y = py;
        SDL_PushEvent(&e);
        memset(&e, 0, sizeof e);
        e.type = SDL_MOUSEBUTTONDOWN;
        e.button.button = SDL_BUTTON_LEFT;
        e.button.state = SDL_PRESSED;
        e.button.clicks = 1;
        e.button.x = px;
        e.button.y = py;
        SDL_PushEvent(&e);
        e.type = SDL_MOUSEBUTTONUP;
        e.button.state = SDL_RELEASED;
        SDL_PushEvent(&e);
    }
}

/*
 * --record PATH: the composed window, once per GAME frame, as raw 32-bit
 * pixels (ffmpeg's bgr0) at the renderer's output size -- the picture a
 * player sees, plates, chat and bar included, for capture and trailers.
 * A game frame this loop did not get round to presenting is written as the
 * last picture again, so the stream runs at the game's own clock whatever
 * the window's rate was; a gap of more than half a second is not padded.
 * PATH may be a FIFO feeding an encoder.
 */
static void view_record_frame(SDL_Renderer *ren, const struct platrevamp_view_shm *shm,
                              const char *path)
{
    static FILE *rf;
    static SDL_Surface *sf;
    static uint32_t last;
    static int have, failed;
    uint32_t frame = shm->frame_lo;
    unsigned n, i;
    int ow = 0, oh = 0;

    if (failed || (have && frame == last))
        return;
    SDL_GetRendererOutputSize(ren, &ow, &oh);
    if (sf == NULL) {
        sf = SDL_CreateRGBSurfaceWithFormat(0, ow, oh, 32, SDL_PIXELFORMAT_XRGB8888);
        rf = sf != NULL ? fopen(path, "wb") : NULL;
        if (rf == NULL) {
            fprintf(stderr, "platrevamp-view: --record %s: %s\n", path,
                    sf == NULL ? SDL_GetError() : strerror(errno));
            failed = 1;
            return;
        }
        fprintf(stderr, "platrevamp-view: recording %dx%d bgr0 to %s from game frame %u\n",
                ow, oh, path, (unsigned)frame);
    }
    if (ow != sf->w || oh != sf->h) {
        fprintf(stderr, "platrevamp-view: the window changed size; recording stops\n");
        failed = 1;
        return;
    }
    if (SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_XRGB8888,
                             sf->pixels, sf->pitch) != 0) {
        fprintf(stderr, "platrevamp-view: readback failed: %s\n", SDL_GetError());
        failed = 1;
        return;
    }
    n = have ? frame - last : 1;
    if (n == 0 || n > 30)
        n = 1;
    for (i = 0; i < n; i++) {
        int y;

        for (y = 0; y < oh; y++)
            fwrite((const char *)sf->pixels + (size_t)y * sf->pitch, 4, (size_t)ow, rf);
    }
    fflush(rf);
    last = frame;
    have = 1;
}

/*
 * The presented frame at the renderer's REAL output size, not the logical one:
 * a screenshot at the window's resolution is the picture the player is looking
 * at, upscaler and all. Binary PPM, which needs no encoder here and which the
 * headless checks read with three lines and a memcmp.
 */
static int view_write_shot(SDL_Renderer *ren, const char *path)
{
    int ow = 0, oh = 0, y, x;
    SDL_Surface *sf;
    FILE *f;

    SDL_GetRendererOutputSize(ren, &ow, &oh);
    sf = SDL_CreateRGBSurfaceWithFormat(0, ow, oh, 32, SDL_PIXELFORMAT_XRGB8888);
    if (sf == NULL ||
        SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_XRGB8888,
                             sf->pixels, sf->pitch) != 0) {
        fprintf(stderr, "platrevamp-view: readback failed: %s\n", SDL_GetError());
        if (sf != NULL) SDL_FreeSurface(sf);
        return -1;
    }
    f = fopen(path, "wb");
    if (f == NULL) {
        fprintf(stderr, "platrevamp-view: %s: %s\n", path, strerror(errno));
        SDL_FreeSurface(sf);
        return -1;
    }
    fprintf(f, "P6\n%d %d\n255\n", ow, oh);
    for (y = 0; y < oh; y++) {
        const uint32_t *row = (const uint32_t *)((char *)sf->pixels
                                                 + (size_t)y * sf->pitch);

        for (x = 0; x < ow; x++) {
            unsigned char rgb[3] = { (unsigned char)((row[x] >> 16) & 0xFF),
                                     (unsigned char)((row[x] >> 8) & 0xFF),
                                     (unsigned char)(row[x] & 0xFF) };

            fwrite(rgb, 1, 3, f);
        }
    }
    fclose(f);
    SDL_FreeSurface(sf);
    fprintf(stderr, "platrevamp-view: wrote %s\n", path);
    return 0;
}

/* ------------------------------------------------------------------ */
/* The window                                                          */
/* ------------------------------------------------------------------ */

static SDL_Renderer *viewer_world_ren(const struct viewer *vw)
{
    return vw->top_ren != NULL ? vw->top_ren : vw->ren;
}

static struct platrevamp_view_geom view_geom_of(const struct view_opts *o)
{
    struct platrevamp_view_geom g;

    g.layout = o->layout;
    g.aspect = o->aspect;
    g.integer = o->integer;
    g.overlay = 0;
    g.swapped = 0;
    g.hide_second = 0;
    g.apart = 0;
    return g;
}

/* Whether this window draws a second screen at all. Where the guest says its
 * lower screen is the Poketch, the default is that it does not — the world
 * and the UI layer are the whole picture — and the bar's Poketch button (K)
 * asks for it back. The device itself always runs in the guest, vanilla,
 * which is exactly how the guest knows to say so; a run with no hud page
 * keeps the console's own two screens.
 *
 * Offline the same button answers, because the bar is up on a settled field
 * with no server behind it too (view_ui_bar_live). It was not, once, and the
 * touch screen was then hidden for the whole of an offline session with
 * nothing on either screen able to bring it back. */
static int viewer_hides_second(const struct viewer *vw)
{
    return vw->hud.any &&
           vw->hud.snap.lower == PLATREVAMP_HUD_LOWER_POKETCH &&
           !view_ui_bar_poketch(&vw->ui_bar);
}

static int viewer_poketch(const struct viewer *vw, const struct view_opts *o)
{
    return o->layout == PLATREVAMP_LAYOUT_FILL && viewer_hides_second(vw);
}

static struct platrevamp_view_geom viewer_geom(const struct viewer *vw,
                                           const struct view_opts *o)
{
    struct platrevamp_view_geom g = view_geom_of(o);

    g.overlay = viewer_poketch(vw, o);
    g.hide_second = viewer_hides_second(vw);
    g.apart = vw->top_ren != NULL;
    /* A panel that is four DS screens each way shows each pixel as sixteen. */
    if (g.apart)
        g.integer = 1;
    /* The game says when it has handed the player the two screens the other
     * way round; the Underground is the one place it does. */
    g.swapped = (vw->status.flags & PLATREVAMP_STATUS_F_UNDERGROUND) != 0;
    return g;
}

static void view_sdl_rect(SDL_Rect *d, const struct platrevamp_rect *s)
{
    d->x = s->x; d->y = s->y; d->w = s->w; d->h = s->h;
}

/* One frame of the window as the UI layer sees it: the canvas, the world
 * rect from the same geometry the present uses, and whether a text field
 * owns the keyboard. Elements follow every layout because this is
 * recomputed rather than remembered. */
static struct view_ui_frame viewer_ui_frame(struct viewer *vw,
                                            const struct view_opts *o,
                                            int typing)
{
    struct view_ui_frame f;
    struct platrevamp_view_geom g = viewer_geom(vw, o);
    struct platrevamp_rect rects[2];
    int ww = 0, hh = 0;

    memset(&f, 0, sizeof f);
    memset(rects, 0, sizeof rects);
    SDL_GetRendererOutputSize(vw->ren, &ww, &hh);
    f.win_w = ww;
    f.win_h = hh;
    /* A frame's editfield owns the keyboard the same way the typed-line
     * page does: while either is set no element treats a letter as a
     * chord. */
    f.typing = typing || view_ui_wins_typing(&vw->ui_wins);
    platrevamp_view_screen_rects(&g, vw->src_w, vw->src_h, vw->sec, ww, hh,
                              rects);
    f.world = rects[0];
    f.touch = rects[1];
    f.canvas = view_ui_canvas(vw->ui.canvas_mode, ww, hh, &f.world, &f.touch);
    return f;
}

/* The layer, last: over the world, the plates, the panel and the status
 * caption, because it is the window's own UI and the window is on top of
 * everything it presents. */
static void viewer_draw_ui(struct viewer *vw, int win_w, int win_h,
                           const struct platrevamp_rect rects[2])
{
    struct view_ui_frame f;

    memset(&f, 0, sizeof f);
    f.win_w = win_w;
    f.win_h = win_h;
    f.typing = vw->hud.compose || view_ui_wins_typing(&vw->ui_wins);
    f.world = rects[0];
    f.touch = rects[1];
    f.canvas = view_ui_canvas(vw->ui.canvas_mode, win_w, win_h,
                              &f.world, &f.touch);
    view_ui_layer_draw(&vw->ui, vw->ren, &vw->ui_gpu, &f);
}

/*
 * Texture source rectangles. fill presents the full published top screen
 * and only crops the lower one to the 256-column panel (inset in the 3:2
 * dest). The other three layouts still present the panel on both sides, so
 * their dest sizes and screenshot pins do not move.
 *
 * Each in its own texture's pixels: `rs` is the scale each texture was
 * uploaded at (viewer.tex_rs), which is not always the window's.
 */
static void view_src_rects(const struct view_opts *o, int sw, int sh,
                           const int rs[2], SDL_Rect *src0, SDL_Rect *src1)
{
    struct platrevamp_rect panel;

    platrevamp_view_panel_src(sw, sh, rs[0], &panel);
    if (o->layout == PLATREVAMP_LAYOUT_FILL) {
        src0->x = 0;
        src0->y = 0;
        src0->w = sw * rs[0];
        src0->h = sh * rs[0];
    } else {
        view_sdl_rect(src0, &panel);
    }
    platrevamp_view_panel_src(sw, sh, rs[1], &panel);
    view_sdl_rect(src1, &panel);
}

static void viewer_claim_input(struct viewer *vw)
{
    if (vw->win == NULL)
        return;
    SDL_RaiseWindow(vw->win);
    SDL_SetWindowInputFocus(vw->win);
}

static void viewer_title_for_focus(struct viewer *vw, int stalled)
{
    Uint32 fl;

    if (vw->win == NULL)
        return;
    if (stalled) {
        SDL_SetWindowTitle(vw->win, VIEW_NAME " (stalled)");
        return;
    }
    fl = SDL_GetWindowFlags(vw->win);
    if (fl & SDL_WINDOW_INPUT_FOCUS)
        SDL_SetWindowTitle(vw->win, VIEW_NAME);
    else
        SDL_SetWindowTitle(vw->win, VIEW_NAME " (click this window)");
}


/*
 * The frames are XRGB8888 in the page, and a renderer that does not take that
 * format as it is converts every upload in software: on Windows' Direct3D 9
 * backend that conversion (SDL_blit_N.c, Blit4to4MaskAlpha) was the single
 * largest cost in the game's process over a played session, 9.6% of every
 * sample (2026-10-02, `windows/dev.sh trace hot`). ARGB8888 is the same four
 * bytes in the same order, so where XRGB8888 is not native and ARGB8888 is,
 * the frames are uploaded as that and drawn with blending off, which is what
 * makes the unused top byte mean nothing.
 */
static Uint32 pick_frame_format(const SDL_RendererInfo *ri)
{
    Uint32 i;
    int argb = 0;

    for (i = 0; i < ri->num_texture_formats; i++) {
        if (ri->texture_formats[i] == SDL_PIXELFORMAT_XRGB8888)
            return SDL_PIXELFORMAT_XRGB8888;
        if (ri->texture_formats[i] == SDL_PIXELFORMAT_ARGB8888)
            argb = 1;
    }
    return argb ? SDL_PIXELFORMAT_ARGB8888 : SDL_PIXELFORMAT_XRGB8888;
}
/*
 * A window on each of a handheld's two panels, where no compositor will lay
 * one over both: PLATREVAMP_DISPLAYS=world,touch, as SDL numbers its displays
 * (anbernic/port). The UI's window is the one everything else here calls the
 * window; the world's is only ever drawn to. This opens the first; returns 0
 * to open one as usual, or 1 plus the display viewer_open_world is for.
 */
static int viewer_open_two(struct viewer *vw)
{
#if defined(__ANDROID__)
    (void)vw;
    return 0;
#else
    const char *e = getenv("PLATREVAMP_DISPLAYS");
    int world = 0, touch = 0, n = SDL_GetNumVideoDisplays(), i;

    if (e == NULL || sscanf(e, "%d,%d", &world, &touch) != 2)
        return 0;
    for (i = 0; i < n; i++) {
        SDL_Rect r = { 0, 0, 0, 0 };

        SDL_GetDisplayBounds(i, &r);
        fprintf(stderr, "platrevamp-view: display %d: %s, %dx%d at %d,%d\n", i,
                SDL_GetDisplayName(i), r.w, r.h, r.x, r.y);
    }
    if (world < 0 || touch < 0 || world >= n || touch >= n || world == touch)
        return 0;
    vw->win = SDL_CreateWindow(VIEW_NAME,
                               SDL_WINDOWPOS_CENTERED_DISPLAY(touch),
                               SDL_WINDOWPOS_CENTERED_DISPLAY(touch), 0, 0,
                               SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_SHOWN);
    /* Nothing on a handheld moves an arrow. */
    SDL_ShowCursor(SDL_DISABLE);
    return vw->win != NULL ? world + 1 : 0;
#endif
}

/*
 * The world's, once the UI's has been on its own screen for a few frames.
 * Weston has a new window on the first screen for a moment, and SDL then
 * minimizes whatever was fullscreen there: opened the other way round, the
 * world could be gone before it was drawn.
 */
static void viewer_open_world(struct viewer *vw, int world)
{
#if defined(__ANDROID__)
    (void)vw;
    (void)world;
#else
    int i;

    for (i = 0; i < 10; i++) {
        SDL_SetRenderDrawColor(vw->ren, 0, 0, 0, 255);
        SDL_RenderClear(vw->ren);
        SDL_RenderPresent(vw->ren);
        SDL_PumpEvents();
        SDL_Delay(10);
    }
    vw->top_win = SDL_CreateWindow(VIEW_NAME " world",
                                   SDL_WINDOWPOS_CENTERED_DISPLAY(world),
                                   SDL_WINDOWPOS_CENTERED_DISPLAY(world), 0, 0,
                                   SDL_WINDOW_FULLSCREEN_DESKTOP
                                       | SDL_WINDOW_SHOWN);
    if (vw->top_win != NULL)
        vw->top_ren = SDL_CreateRenderer(vw->top_win, -1,
                                         SDL_RENDERER_ACCELERATED
                                             | SDL_RENDERER_PRESENTVSYNC);
    if (vw->top_ren != NULL) {
        int w = 0, h = 0, w2 = 0, h2 = 0;

        SDL_GetRendererOutputSize(vw->top_ren, &w, &h);
        SDL_GetRendererOutputSize(vw->ren, &w2, &h2);
        fprintf(stderr, "platrevamp-view: drawing at %dx%d and %dx%d\n",
                w, h, w2, h2);
        return;
    }
    fprintf(stderr, "platrevamp-view: one window, not two: %s\n",
            SDL_GetError());
    if (vw->top_win != NULL) SDL_DestroyWindow(vw->top_win);
    vw->top_win = NULL;
#endif
}

static int viewer_open_video(struct viewer *vw, const struct view_opts *o)
{
    int cw, ch, i, two;

    /* The window opens before anything has been published: this program's
     * first job is to be a window saying what is happening, and only then a
     * picture. --scale N is still N x the composed size; --scale auto (the
     * default) picks from the display table; --size names the pixels. */
    vw->sec = PLATREVAMP_VIEW_SEC_MIN;
    vw->src_w = PLATREVAMP_VIEW_W;
    vw->src_h = PLATREVAMP_VIEW_H;
    platrevamp_view_composed_wh(o->layout, vw->src_w, vw->src_h, vw->sec, &cw, &ch);
    two = viewer_open_two(vw);
    if (!two) {
        int ww, wh;

        if (o->win_w > 0 && o->win_h > 0) {
            ww = o->win_w;
            wh = o->win_h;
        } else if (o->scale == PLATREVAMP_VIEW_SCALE_AUTO) {
            SDL_Rect usable;

            if (SDL_GetDisplayUsableBounds(0, &usable) != 0) {
                usable.w = 1920;
                usable.h = 1080;
            }
            platrevamp_view_auto_wh(usable.w, usable.h, &ww, &wh);
        } else {
            ww = cw * o->scale;
            wh = ch * o->scale;
        }
        vw->win = SDL_CreateWindow(VIEW_NAME,
                                   SDL_WINDOWPOS_UNDEFINED,
                                   SDL_WINDOWPOS_UNDEFINED,
                                   ww, wh,
                                   SDL_WINDOW_RESIZABLE | SDL_WINDOW_INPUT_FOCUS);
    }
    if (vw->win == NULL) {
        fprintf(stderr, "platrevamp-view: cannot open a window: %s\n",
                SDL_GetError());
        return -1;
    }
    if (o->fullscreen)
        SDL_SetWindowFullscreen(vw->win, SDL_WINDOW_FULLSCREEN_DESKTOP);

    /*
     * Ask for accelerated+vsync, fall back to software, then CHECK what was
     * granted: naming PRESENTVSYNC names a property and not a driver, and a
     * backend is free to hand back a renderer that ignores it. A loop that
     * believes an unpaced renderer runs flat out.
     *
     * SDL'S OWN CHOICE OF BACKEND, ON PURPOSE. On Windows that is Direct3D 9,
     * and OpenGL measured faster to the screen: 30.6 ms from present to
     * display against 44.8 (PresentMon, 2026-10-02, GTX 1050 Ti; Direct3D 11
     * and 12 were 47.7 and 44.3). It was tried and taken back out: with the
     * lit producer on (PC_GPU3D=gl) the game holds a GL context of its own,
     * and the driver made the window's wait on it -- an 83 ms frame every
     * 25-35 s, against none in 45 s on Direct3D 9 or with the producer soft.
     * A window that does not share the game's API cannot be stalled by it.
     */
    vw->ren = SDL_CreateRenderer(vw->win, -1, SDL_RENDERER_ACCELERATED |
                                              SDL_RENDERER_PRESENTVSYNC);
    if (vw->ren == NULL)
        vw->ren = SDL_CreateRenderer(vw->win, -1, SDL_RENDERER_SOFTWARE);
    if (vw->ren == NULL) {
        fprintf(stderr, "platrevamp-view: cannot create a renderer: %s\n",
                SDL_GetError());
        return -1;
    }
    /* After the renderer, never before it: SDL may destroy the window and make
     * another to suit the renderer it picks (OpenGL ES does), and on Wayland a
     * claim still in flight then names a surface that is gone. sway 1.7 dies
     * of being handed one. */
    viewer_claim_input(vw);
    if (two)
        viewer_open_world(vw, two - 1);
    {
        SDL_RendererInfo ri;

        vw->frame_fmt = SDL_PIXELFORMAT_XRGB8888;
        if (SDL_GetRendererInfo(vw->ren, &ri) == 0) {
            vw->frame_fmt = pick_frame_format(&ri);
            vw->vsync = (ri.flags & SDL_RENDERER_PRESENTVSYNC) != 0;
            /* The software renderer reports the flag and blocks on nothing. A
             * claim of vsync from a renderer with no display link behind it is
             * not pacing, so the clock paces there whatever the flag says. */
            if (strcmp(ri.name, "software") == 0) vw->vsync = 0;
            fprintf(stderr, "platrevamp-view: video %s, renderer %s%s, frames %s\n",
                    SDL_GetCurrentVideoDriver(), ri.name,
                    vw->vsync ? ", vsync" : ", paced by the clock",
                    SDL_GetPixelFormatName(vw->frame_fmt));
        }
    }

    /* The hint is read at texture creation. Nearest keeps a source pixel a
     * square; linear over a replicated texture is sharp-bilinear. */
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,
                o->filter == PLATREVAMP_FILTER_LINEAR ? "linear" : "nearest");
    /* Sized for the widest frame the protocol allows and used a frame at a
     * time: the width can change between frames when the game follows the
     * window, and reallocating a texture mid-drag would make a resize flicker. */
    for (i = 0; i < 2; i++) {
        vw->tex[i] = SDL_CreateTexture(i == 0 ? viewer_world_ren(vw) : vw->ren,
                                       vw->frame_fmt,
                                       SDL_TEXTUREACCESS_STREAMING,
                                       (int)PLATREVAMP_VIEW_WIDE_MAX
                                         * (int)PLATREVAMP_VIEW_HD_MAX * o->rs,
                                       PLATREVAMP_VIEW_H * (int)PLATREVAMP_VIEW_HD_MAX
                                         * o->rs);
        if (vw->tex[i] != NULL)
            SDL_SetTextureBlendMode(vw->tex[i], SDL_BLENDMODE_NONE);
#if !defined(__ANDROID__)
        /* Said on the texture too: a firmware that has the hint's name in its
         * environment outranks the hint, and the picture comes out soft. */
        if (vw->tex[i] != NULL)
            SDL_SetTextureScaleMode(vw->tex[i],
                                    o->filter == PLATREVAMP_FILTER_LINEAR
                                        ? SDL_ScaleModeLinear
                                        : SDL_ScaleModeNearest);
#endif
        /* Only a real scale needs a buffer of its own. At 1 the upload reads
         * the seqlock's frame straight out (viewer_present), so this would be
         * 8.4 MB a screen -- the widest page at the highest scale -- that
         * nothing can ever read, on a handheld, twice. */
        vw->tex_rs[i] = o->rs;
        vw->scaled[i] = o->rs > 1
                        ? malloc((size_t)PLATREVAMP_VIEW_FRAME_WORDS
                                 * o->rs * o->rs * 4)
                        : NULL;
        if (vw->tex[i] == NULL || (o->rs > 1 && vw->scaled[i] == NULL)) {
            fprintf(stderr, "platrevamp-view: SDL setup: %s\n", SDL_GetError());
            return -1;
        }
    }
    vw->mid = NULL;
    if (o->rs == 4 && o->filter == PLATREVAMP_FILTER_SCALE2X) {
        vw->mid = malloc((size_t)PLATREVAMP_VIEW_FRAME_WORDS * 4 * 4);
        if (vw->mid == NULL) return -1;
    }
    return 0;
}

static void viewer_close_video(struct viewer *vw)
{
    int i;

    for (i = 0; i < 2; i++) {
        if (vw->tex[i] != NULL) SDL_DestroyTexture(vw->tex[i]);
        free(vw->scaled[i]);
        vw->tex[i] = NULL;
        vw->scaled[i] = NULL;
    }
    free(vw->mid);
    vw->mid = NULL;
    if (vw->msg != NULL) SDL_DestroyTexture(vw->msg);
    vw->msg = NULL;
    view_status_close(&vw->status);
    if (vw->plate_tex != NULL) {
        SDL_DestroyTexture(vw->plate_tex);
        vw->plate_tex = NULL;
    }
    view_ui_gpu_free(&vw->ui_gpu);
    view_hud_close(&vw->hud);
    if (vw->ren != NULL) SDL_DestroyRenderer(vw->ren);
    if (vw->win != NULL) SDL_DestroyWindow(vw->win);
    if (vw->top_ren != NULL) SDL_DestroyRenderer(vw->top_ren);
    if (vw->top_win != NULL) SDL_DestroyWindow(vw->top_win);
    vw->ren = NULL;
    vw->win = NULL;
    vw->top_ren = NULL;
    vw->top_win = NULL;
}

/* ------------------------------------------------------------------ */
/* The message screen                                                  */
/* ------------------------------------------------------------------ */

/*
 * What the window shows when there is no picture to show. The channel names one
 * failure by name — a page of the wrong version, which must be refused rather
 * than drawn — and this is where that refusal is stated. Composed as pixels and
 * fitted through the same layout code as a frame, so a message is a picture the
 * window already knows how to place.
 */
#define MSG_W 320
#define MSG_H 180

struct view_msg {
    const char *line[5];
    int n;
    uint32_t accent;
};

static void view_msg_lines(struct view_msg *m, enum attach_result st,
                           const struct viewer *vw, const struct view_opts *o,
                           char scratch[3][96])
{
    memset(m, 0, sizeof *m);
    switch (st) {
    case ATTACH_BAD_VERSION:
        snprintf(scratch[0], 96, "THE GAME PUBLISHES VERSION %u",
                 (unsigned)vw->their_version);
        snprintf(scratch[1], 96, "THIS WINDOW READS VERSION %u",
                 (unsigned)PLATREVAMP_VIEW_VERSION);
        m->line[0] = "FRAME CHANNEL VERSION MISMATCH";
        m->line[1] = scratch[0];
        m->line[2] = scratch[1];
        m->line[3] = "REBUILD WHICHEVER SIDE IS STALE";
        m->line[4] = "NOTHING IS DRAWN: THE PAGE MOVED";
        m->n = 5;
        m->accent = 0xE05050;
        break;
    /* Said as a wait, because that is what it usually is: the page exists and
     * the game has not stamped it yet. The third line is the other reading,
     * which is the one left standing if it never does. */
    case ATTACH_NO_MAGIC:
        snprintf(scratch[0], 96, "'%s' IS NOT FILLED IN", o->name);
        m->line[0] = "WAITING FOR THE GAME";
        m->line[1] = scratch[0];
        m->line[2] = "IF IT STAYS, THE NAME IS TAKEN";
        m->n = 3;
        m->accent = 0xE0A030;
        break;
    case ATTACH_NO_CHANNEL:
        /* Opened ahead of the game on purpose (launcher.c, play), so that a
         * slow card has something on the screen. */
        if (getenv("PLATREVAMP_DISPLAYS") != NULL) {
            m->line[0] = "LOADING";
            m->line[1] = "THE FIRST START TAKES THE LONGEST";
            m->n = 2;
            m->accent = 0x50A0E0;
            break;
        }
        snprintf(scratch[0], 96, "NO CHANNEL NAMED '%s'", o->name);
        snprintf(scratch[1], 96, "START THE GAME WITH PC_VIEW=%s", o->name);
        m->line[0] = "THE GAME IS NOT RUNNING";
        m->line[1] = scratch[0];
        m->line[2] = scratch[1];
        m->n = 3;
        m->accent = 0xE0A030;
        break;
    case ATTACH_OK:
        snprintf(scratch[0], 96, "CHANNEL '%s'", o->name);
        m->line[0] = "WAITING FOR THE FIRST FRAME";
        m->line[1] = scratch[0];
        m->n = 2;
        m->accent = 0x50A0E0;
        break;
    }
}

/*
 * A session that ended, on the screen the note below gives the job to. Only
 * once it is over: view_status_banner answers for live states too, and those
 * belong to the UI layer over the picture rather than to a screen that
 * replaces it. The words come from the banner so the window and the launcher
 * cannot drift into saying different things about the same page, and the
 * picture is the message screen's so it is FITTED to the window instead of
 * laid out in pixels -- PLATREVAMP_UI_SCALE divides the surface, and at 4 on a
 * phone in portrait a fixed overlay can be drawn off the glass entirely,
 * which for this message would leave a frozen game and no reason for it.
 */
static int view_msg_over(struct view_msg *m, const struct viewer *vw,
                         char scratch[3][96])
{
    int rejoining;

    if (!vw->status.any)
        return 0;
    /* A rejoin campaign takes the screen too: the world behind it is the dead
     * session's, frozen by the game, and a picture of it under a live caption
     * would say the opposite of the truth. IN_GAME means the campaign has
     * already succeeded and the flag is a frame from clearing. */
    rejoining = (vw->status.flags & PLATREVAMP_STATUS_F_REJOIN) != 0 &&
                vw->status.state != PLATREVAMP_ST_IN_GAME;
    if (!rejoining &&
        !platrevamp_status_over(vw->status.state, vw->status.flags))
        return 0;
    /* And only while the game that published it is still there to be told
     * about. The page outlives the process -- /dev/shm keeps it after the run
     * exits -- so a window opened on a page a finished run left behind would
     * otherwise replace the picture it was asked to present with a notice
     * about a session that ended before it started. That is what --shot does
     * on a parked page, and it is what `writer` is in the page for. During the
     * few seconds the game holds a dead session open, it is still publishing,
     * so this is true exactly when there is somebody to read the notice. */
    if (vw->status.page == NULL ||
        !mmo_plat_pid_alive((unsigned)vw->status.page->writer))
        return 0;
    if (!view_status_banner(&vw->status, 0, scratch[0], 96, scratch[1], 96,
                            NULL))
        return 0;
    memset(m, 0, sizeof *m);
    m->line[m->n++] = scratch[0];
    if (scratch[1][0] != '\0')
        m->line[m->n++] = scratch[1];
    /* Only for a link that BROKE and stayed broken. The character lives on
     * the server, so after a drop the way back in is the front door and not a
     * lost save. A session that never got live is the other thing entirely --
     * nothing answered, or the server declined -- and telling that player to
     * sign in again is advice that cannot work, which is exactly how it
     * wasted somebody's evening against a client pinned at the wrong host.
     * While a rejoin campaign runs, the advice is wrong the other way round:
     * the game is already doing it. */
    if (!rejoining && (vw->status.flags & PLATREVAMP_STATUS_F_WAS_LIVE))
        m->line[m->n++] = "SIGN IN AGAIN TO CARRY ON";
    /* Amber while it is being fixed, red once it could not be. */
    m->accent = rejoining ? 0xE0A030 : 0xE05050;
    return 1;
}

static void viewer_present_message(struct viewer *vw, const struct view_opts *o,
                                   const struct view_msg *m)
{
    static uint32_t px[MSG_W * MSG_H];
    struct platrevamp_rect r;
    SDL_Rect dst;
    int win_w = 0, win_h = 0, i, y;

    for (i = 0; i < MSG_W * MSG_H; i++) px[i] = 0x101418;
    for (i = 0; i < MSG_W; i++) {
        px[(size_t)44 * MSG_W + i] = m->accent;
        px[(size_t)45 * MSG_W + i] = m->accent;
    }
    platrevamp_font_draw_centred(px, MSG_W, MSG_H, MSG_W / 2, 24,
                              VIEW_NAME, 3, 0xF0F0F0);
    y = 62;
    for (i = 0; i < m->n; i++) {
        platrevamp_font_draw_centred(px, MSG_W, MSG_H, MSG_W / 2, y, m->line[i],
                                  1, i == 0 ? m->accent : 0xB8C0C8);
        y += i == 0 ? 16 : 12;
    }

    if (vw->msg == NULL)
        vw->msg = SDL_CreateTexture(vw->ren, vw->frame_fmt,
                                    SDL_TEXTUREACCESS_STREAMING, MSG_W, MSG_H);
    if (vw->msg == NULL) return;
    SDL_SetTextureBlendMode(vw->msg, SDL_BLENDMODE_NONE);
    SDL_UpdateTexture(vw->msg, NULL, px, MSG_W * 4);

    if (vw->top_ren != NULL) {
        SDL_SetRenderDrawColor(vw->top_ren, 0, 0, 0, 255);
        SDL_RenderClear(vw->top_ren);
        SDL_RenderPresent(vw->top_ren);
    }
    SDL_GetRendererOutputSize(vw->ren, &win_w, &win_h);
    /* Fitted, never stretched: the message keeps its proportions whatever the
     * player has done to the window, including --stretch, which is about the
     * game's picture and not about this. */
    r = platrevamp_view_fit(MSG_W, MSG_H, win_w, win_h, o->integer,
                         PLATREVAMP_ASPECT_NATIVE);
    view_sdl_rect(&dst, &r);
    SDL_SetRenderDrawColor(vw->ren, 0, 0, 0, 255);
    SDL_RenderClear(vw->ren);
    SDL_RenderCopy(vw->ren, vw->msg, NULL, &dst);
    SDL_RenderPresent(vw->ren);
}

/* The session-state strip is gone from the picture entirely. It was the
 * very first build's surface — CONNECTING / ONLINE / DISCONNECTED across
 * the top — and every state it named has a better home now: the launcher
 * reads the page while the session comes up, the UI layer owns the in-game
 * picture, and a session that dies takes its process with it, which is the
 * message screen's job to report. view_status still rides along for the
 * facts the window does need (the Underground's screen swap). */

/* ------------------------------------------------------------------ */
/* Presenting a frame                                                  */
/* ------------------------------------------------------------------ */

/*
 * The window's shape, reported back so a game asked for an adaptive aspect can
 * render into it. Written every frame rather than on a resize event, because it
 * is two words and that makes it correct after a fullscreen toggle, a layout
 * change and a viewer that attached late, without any of them remembering to
 * say so.
 */
static void viewer_report_aspect(struct viewer *vw, const struct view_opts *o,
                                 int win_w, int win_h)
{
    unsigned n, d;

    if (o->layout == PLATREVAMP_LAYOUT_WIDE) { n = (unsigned)win_w / 2u;
                                            d = (unsigned)win_h; }
    else if (o->layout == PLATREVAMP_LAYOUT_SMART) {
        /* The main screen's own area, which is what the game renders into; the
         * touch screen beside it is a passenger. */
        n = (unsigned)((long)win_w * 100 / (100 + vw->sec));
        d = (unsigned)win_h;
    } else if (o->layout == PLATREVAMP_LAYOUT_FILL) {
        if (viewer_poketch(vw, o)) {
            n = (unsigned)win_w;
            d = (unsigned)win_h;
        } else {
            struct platrevamp_rect panel;

            platrevamp_view_fill_split(win_w, win_h, vw->sec, &panel);
            n = (unsigned)(panel.x > 0 ? panel.x : 1);
            d = (unsigned)win_h;
        }
    } else                                { n = (unsigned)win_w;
                                            d = (unsigned)win_h / 2u; }
    if (n == 0 || d == 0) return;
    if (vw->shm->in_aspect_n == n && vw->shm->in_aspect_d == d) return;
    vw->shm->in_aspect_n = n;
    vw->shm->in_aspect_d = d;
}

/*
 * Sizing the window to the picture, once. The window opens before the channel
 * exists, so the first frame is the first time this program knows what shape
 * the game is: a higher internal resolution gets a window shaped for the
 * enlarged panel. Extra published columns (a wide 3D field) do not take
 * layout space — the 256-column panel is what is scaled. Only the first
 * frame — an adaptive game changes its width as the player drags the window,
 * and resizing back at it would be a fight.
 *
 * Never while fullscreen or maximized: there the player has said what size they
 * want. Clamped to the display, proportions kept, because a window larger than
 * the screen is one whose bottom edge cannot be reached.
 */
static void viewer_size_to_frame(struct viewer *vw, const struct view_opts *o,
                                 int sw, int sh)
{
    Uint32 fl = SDL_GetWindowFlags(vw->win);
    SDL_Rect usable;
    int cw, ch, w, h;

    if (fl & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_FULLSCREEN_DESKTOP
              | SDL_WINDOW_MAXIMIZED))
        return;
    /* fill never resizes itself: the world is the window and the panel only
     * covers more of it. --scale auto and --size already named the pixels. */
    if (o->layout == PLATREVAMP_LAYOUT_FILL ||
        o->scale == PLATREVAMP_VIEW_SCALE_AUTO ||
        (o->win_w > 0 && o->win_h > 0))
        return;
    platrevamp_view_composed_wh(o->layout, sw, sh, vw->sec, &cw, &ch);
    w = cw * o->scale;
    h = ch * o->scale;
    if (SDL_GetDisplayUsableBounds(SDL_GetWindowDisplayIndex(vw->win),
                                   &usable) == 0) {
        if (w > usable.w && w > 0) { h = (int)((long)h * usable.w / w);
                                     w = usable.w; }
        if (h > usable.h && h > 0) { w = (int)((long)w * usable.h / h);
                                     h = usable.h; }
    }
    if (w > 0 && h > 0) SDL_SetWindowSize(vw->win, w, h);
}

static void viewer_blit_guest(struct viewer *vw, const struct view_opts *o,
                              const SDL_Rect *src1, const SDL_Rect *dst1)
{
    (void)o;
    /* The Poketch is never shown: its rect stays the window's ground. The
     * bag, a battle, the lobby — anything the guest actually puts on its
     * lower screen — still gets the band. */
    if (viewer_hides_second(vw))
        return;
    SDL_RenderCopy(vw->ren, vw->tex[1], src1, dst1);
}

/* THE NAMES OVER THE PLAYERS, drawn here rather than by the game.
 *
 * The game projects them -- it is the half with the camera -- and publishes an
 * anchor and a name per visible player on the hud page. It cannot paint them
 * itself any more: from --hd3d 2 up the port re-composes the 256-column panel
 * out of the 2D engine's own state for every pixel the 3D layer is showing at,
 * which over the world is all of them, so paint on the guest surface never
 * reaches the frame it published. Drawn in window pixels it is also sharp at
 * any window size instead of a point-sampled 256x192 one.
 *
 * `src`/`dst` are the pair the world screen was just copied with, so the
 * mapping follows whatever the layout did with it -- fill, wide, stacked, a
 * widescreen frame with margins, an integer scale, all of it.
 */
static void viewer_draw_plates(struct viewer *vw, const SDL_Rect *src,
                               const SDL_Rect *dst, int sw, int sh, int rs)
{
    const struct platrevamp_hud_snap *s;
    int hd, margin, scale, i;

    if (vw == NULL || !vw->hud.any || src == NULL || dst == NULL)
        return;
    /* The guest's own window is in front of the world while it is up, and a
     * name painted after it lands on top of the menu it belongs to. The plates
     * are held rather than cleared while this is set (platrevamp_label.c), so they
     * come back over the right heads the moment the box closes. */
    if (vw->hud.snap.guest_busy)
        return;
    if (src->w <= 0 || src->h <= 0)
        return;
    s = &vw->hud.snap;
    if (s->plate_n == 0)
        return;

    hd = sh / PLATREVAMP_VIEW_H;
    if (hd < 1)
        hd = 1;
    margin = (sw - PLATREVAMP_VIEW_W * hd) / 2;   /* published columns, one side */
    scale = dst->h / PLATREVAMP_VIEW_H;           /* window pixels per DS row */
    if (scale < 1)
        scale = 1;
    if (scale > 8)
        scale = 8;

    if (vw->plate_tex == NULL) {
        vw->plate_tw = 1024;
        vw->plate_th = VIEW_HUD_PLATE_H * 8;
        vw->plate_tex = SDL_CreateTexture(viewer_world_ren(vw),
                                          SDL_PIXELFORMAT_ARGB8888,
                                          SDL_TEXTUREACCESS_STREAMING,
                                          vw->plate_tw, vw->plate_th);
        if (vw->plate_tex == NULL)
            return;
        SDL_SetTextureBlendMode(vw->plate_tex, SDL_BLENDMODE_BLEND);
    }

    for (i = 0; i < (int)s->plate_n && i < PLATREVAMP_HUD_PLATE_N; i++) {
        const struct platrevamp_hud_plate *p = &s->plate[i];
        uint32_t *px = NULL;
        SDL_Rect box, to;
        int pitch = 0, bw = 0, bh = 0, sc = scale, tx, ty;

        /* Shrink rather than clip: a long name on a huge window is still a
         * name, and a plate that fits nothing is not drawn at all. */
        while (sc > 1 && (!view_hud_plate_size(vw->hud.have_font ? &vw->hud.font : NULL,
                                               p->name, sc, &bw, &bh)
                          || bw > vw->plate_tw || bh > vw->plate_th))
            sc--;
        if (!view_hud_plate_size(vw->hud.have_font ? &vw->hud.font : NULL,
                                 p->name, sc, &bw, &bh))
            continue;
        if (bw > vw->plate_tw || bh > vw->plate_th)
            continue;

        box.x = 0; box.y = 0; box.w = bw; box.h = bh;
        if (SDL_LockTexture(vw->plate_tex, &box, (void **)&px, &pitch) != 0)
            continue;
        memset(px, 0, (size_t)pitch * (size_t)bh);
        if (!view_hud_plate_raster(px, pitch / 4, bh,
                                   vw->hud.have_font ? &vw->hud.font : NULL,
                                   p->name, sc, NULL, NULL)) {
            SDL_UnlockTexture(vw->plate_tex);
            continue;
        }
        SDL_UnlockTexture(vw->plate_tex);

        /* The anchor, from the DS's own 256x192 space into the window. */
        tx = (margin + p->x * hd) * rs;
        ty = (p->y * hd) * rs;
        to.x = dst->x + (int)(((long)(tx - src->x) * dst->w) / src->w) - bw / 2;
        to.y = dst->y + (int)(((long)(ty - src->y) * dst->h) / src->h)
               - (VIEW_HUD_PLATE_H + 1) * sc;
        to.w = bw;
        to.h = bh;
        SDL_RenderCopy(viewer_world_ren(vw), vw->plate_tex, &box, &to);
    }
}

/* The world and the names over it, and the window cleared for what goes on
 * top. Where the world has a window of its own it is finished here: both wait
 * for the same refresh, so the pair costs one. */
static void viewer_draw_world(struct viewer *vw, const SDL_Rect *src,
                              const SDL_Rect *dst, int sw, int sh)
{
    SDL_Renderer *ren = viewer_world_ren(vw);

    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);
    SDL_RenderCopy(ren, vw->tex[0], src, dst);
    viewer_draw_plates(vw, src, dst, sw, sh, vw->tex_rs[0]);
    if (vw->top_ren != NULL) {
        SDL_RenderPresent(vw->top_ren);
        SDL_SetRenderDrawColor(vw->ren, 0, 0, 0, 255);
        SDL_RenderClear(vw->ren);
    }
}

/*
 * PLATREVAMP_VIEW_TRACE=1: where a presented frame's own time goes, printed
 * every 300 presents -- the seqlock copy out of the page, the CPU prescale,
 * the texture upload, and the present with its vsync wait folded in. The
 * engine's pc-pace answers for the game; this answers for the window, which
 * is the half no engine trace can see, and the split is the point: a slow
 * `present` is the display (vsync, the compositor), the other three are this
 * process's own work and scale with the frame the page carries.
 */
static struct {
    int on;                             /* -1 until the environment is read */
    unsigned n;
    double copy, scale, upload, present, worst;
} view_trace = { -1, 0, 0.0, 0.0, 0.0, 0.0, 0.0 };

static double view_trace_ms(Uint64 from, Uint64 to)
{
    return (double)(to - from) * 1000.0 / (double)SDL_GetPerformanceFrequency();
}

/*
 * WHAT REACHED THE PANEL, which is the half no engine trace can see. pc-pace
 * answers "did the game make its frame in time"; a player saying the game
 * stutters is answering a different question -- "did a new picture arrive on
 * every refresh". The two come apart whenever the window's clock and the
 * game's clock are not the same clock, and on a vsynced window they are not:
 * the panel refreshes on its own crystal and the game paces on CLOCK_MONOTONIC.
 *
 * So every present gets a verdict, from the seq of the frame it copied:
 *
 *   fresh   exactly one new frame since the last present -- the good answer
 *   repeat  none; the player is shown the previous picture a second time
 *   skip    two or more; a frame the game drew was never put on the glass
 *
 * A window with nothing to complain about is every present fresh. The RATE is
 * the diagnosis rather than the count: a steady drip of one repeat every few
 * seconds is two clocks beating against each other, while a burst of dozens is
 * the game missing deadlines.
 *
 * PLATREVAMP_VIEW_FRAMES=1 prints the tally every five seconds.
 */
static struct {
    int on;                             /* -1 until the environment is read */
    int seen;                           /* a previous frame is on record */
    uint32_t last;                      /* seq of the last frame presented */
    Uint64 t0;                          /* when this window's tally started */
    unsigned presents, fresh, repeats, skips, lost;
    unsigned run, worst_run;            /* repeats in a row, and the worst */
} view_frames = { -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };

/*
 * One present's verdict. `seq` is the frame that went up, or 0 for a present
 * that could not read one whole and left the previous picture there -- which
 * is a repeat by any name a player would use for it.
 */
static void view_frames_note(uint32_t seq)
{
    unsigned advanced;

    if (view_frames.on < 0) {
        const char *e = getenv("PLATREVAMP_VIEW_FRAMES");

        view_frames.on = e != NULL && e[0] != '\0' && e[0] != '0';
        view_frames.t0 = SDL_GetTicks64();
    }
    if (!view_frames.on) return;
    view_frames.presents++;
    if (!view_frames.seen) {
        /* The first present has nothing to compare against and is neither. */
        if (seq != 0) {
            view_frames.seen = 1;
            view_frames.last = seq;
        }
        return;
    }
    /* The page's seq bumps TWICE a frame -- odd while the writer is inside
     * it, even when it is stable -- so the halving is what makes this count
     * frames rather than twice as many of them. */
    advanced = (seq == 0) ? 0u : (unsigned)((seq - view_frames.last) / 2u);
    if (seq != 0) view_frames.last = seq;
    if (advanced == 1u) {
        view_frames.fresh++;
        view_frames.run = 0;
    } else if (advanced == 0u) {
        view_frames.repeats++;
        if (++view_frames.run > view_frames.worst_run)
            view_frames.worst_run = view_frames.run;
    } else {
        view_frames.skips++;
        view_frames.lost += advanced - 1u;
        view_frames.run = 0;
    }
}

/* The tally, five-secondly, on the same cadence pc-pace prints its own so the
 * two lines in a log can be read against each other. */
static void view_frames_report(void)
{
    Uint64 now;
    double secs;

    if (view_frames.on <= 0) return;
    now = SDL_GetTicks64();
    if (now - view_frames.t0 < 5000u) return;
    secs = (double)(now - view_frames.t0) / 1000.0;
    fprintf(stderr, "view-frames: %u presents in %.2f s (%.1f/s) -- %u fresh,"
                    " %u repeats, %u skips (%u frames never shown),"
                    " worst run %u\n",
            view_frames.presents, secs, (double)view_frames.presents / secs,
            view_frames.fresh, view_frames.repeats, view_frames.skips,
            view_frames.lost, view_frames.worst_run);
    fflush(stderr);
    view_frames.t0 = now;
    view_frames.presents = view_frames.fresh = view_frames.repeats = 0;
    view_frames.skips = view_frames.lost = view_frames.worst_run = 0;
}

/* One frame: seqlock-copy, upscale, place, present. `frame` is the caller's
 * scratch so every path through this program shares the exact code. */
/* The presenter that combines the kept 3D layer on the GPU, when this
 * window is one (the Android shim); absent, and so NULL, on the desktop. */
extern int mmo_sdlshim_hd3d_frame(const struct view_hd3d_frame *f)
    __attribute__((weak));

#ifdef MMO_ONE_EXE
/* The game's S-times frames, handed over in this process without passing
 * through the page (the pc_view.c patch's "handoff inside one process"). A
 * take of 0 means the newest frame is the page's, read as it always was. */
extern int pc_view_inproc_claim(const char *name);
extern int pc_view_inproc_take(const uint32_t **pix0, const uint32_t **pix1,
                               uint32_t *width, uint32_t *height,
                               uint32_t *upper, uint32_t *seq);
#endif

/* A frame's size as the page or the handoff gave it, held to what the
 * buffers it is read into were sized for. */
static void viewer_clamp_size(int *sw, int *sh)
{
    if (*sw < PLATREVAMP_VIEW_W) *sw = PLATREVAMP_VIEW_W;
    if (*sw > (int)(PLATREVAMP_VIEW_WIDE_MAX * PLATREVAMP_VIEW_HD_MAX))
        *sw = (int)(PLATREVAMP_VIEW_WIDE_MAX * PLATREVAMP_VIEW_HD_MAX);
    if (*sh < PLATREVAMP_VIEW_H) *sh = PLATREVAMP_VIEW_H;
    if (*sh > (int)(PLATREVAMP_VIEW_H * PLATREVAMP_VIEW_HD_MAX))
        *sh = (int)(PLATREVAMP_VIEW_H * PLATREVAMP_VIEW_HD_MAX);
}

static void viewer_present(struct viewer *vw, const struct view_opts *o,
                           uint32_t frame[2][PLATREVAMP_VIEW_FRAME_WORDS])
{
    /* The kept 3D layer's block (view_hd3d.h), the viewer's own copy. */
    static uint32_t hd3d_u1[PLATREVAMP_VIEW_H * PLATREVAMP_VIEW_W];
    static uint32_t hd3d_u2[PLATREVAMP_VIEW_H * PLATREVAMP_VIEW_W];
    static uint32_t hd3d_st[PLATREVAMP_VIEW_H * PLATREVAMP_VIEW_W / 4];
    static uint32_t hd3d_bl[PLATREVAMP_VIEW_H * 4];
    static uint32_t hd3d_ofs[PLATREVAMP_VIEW_H];
    static struct view_hd3d_frame hd3d;
    int hd3d_on = 0;
    Uint64 tt0 = 0, tt1 = 0, tt2 = 0, tt3 = 0, tt4 = 0;
    struct platrevamp_view_geom g = viewer_geom(vw, o);
    struct platrevamp_rect rects[2];
    /* The two screens as the upload wants them: the scaled buffers when there
     * is a scale, and the seqlock's own frames when there is not. */
    const uint32_t *up[2] = { NULL, NULL };
    /* The two screens as read: the seqlock's copy, or the game's own slot
     * when the handoff gave one. */
    const uint32_t *fr[2] = { frame[0], frame[1] };
    SDL_Rect dst[2], src0, src1;
    int win_w = 0, win_h = 0, upper = 0, tries, got = 0, big;
    int sw = PLATREVAMP_VIEW_W, sh = PLATREVAMP_VIEW_H;
    uint32_t s0, s1;

    /*
     * Retries WITH A PAUSE, and none of them is worth anything without it:
     * sixteen attempts with no delay all land inside the same write, because
     * the odd-seq check costs nanoseconds and burns a try. The pause is what
     * lets the writer finish; one millisecond is sixty times shorter than a
     * frame and longer than the whole publish.
     *
     * The size is read INSIDE the lock with the pixels it describes. Reading it
     * outside would eventually pair one frame's width with another's rows,
     * which is not a stale picture but a sheared one.
     */
    if (view_trace.on < 0) {
        const char *e = getenv("PLATREVAMP_VIEW_TRACE");

        view_trace.on = e != NULL && e[0] != '\0' && e[0] != '0';
    }
    if (view_trace.on) tt0 = SDL_GetPerformanceCounter();

#ifdef MMO_ONE_EXE
    /* The game is a thread of this process: an S-times frame is uploaded
     * straight from the slot it was composed into, and only the page's own
     * frames take the seqlock below. Claimed on the first present, by the
     * channel this window attached to. */
    {
        static int claimed;
        uint32_t iw = 0, ih = 0, iu = 0, iq = 0;

        if (!claimed) {
            claimed = 1;
            (void)pc_view_inproc_claim(o->name);
        }
        if (pc_view_inproc_take(&fr[0], &fr[1], &iw, &ih, &iu, &iq)) {
            s0 = iq;            /* the frame, for the repeat tally */
            sw = (int)iw;
            sh = (int)ih;
            viewer_clamp_size(&sw, &sh);
            upper = (int)iu;
            got = 1;
        }
    }
#endif
    for (tries = 0; !got && tries < 16; tries++) {
        s0 = vw->shm->seq;
        if (s0 & 1) { if (tries >= 2) view_sleep_ms(1); continue; }
        __sync_synchronize();
        sw = (int)vw->shm->width;
        sh = (int)vw->shm->height;
        viewer_clamp_size(&sw, &sh);
        memcpy(frame[0], (const void *)vw->shm->pix[0], (size_t)sw * sh * 4);
        memcpy(frame[1], (const void *)vw->shm->pix[1], (size_t)sw * sh * 4);
        upper = (int)vw->shm->upper_engine;
        /* The kept 3D layer's block, when the game's own process presents
         * it (view_hd3d.h): copied under the same lock as the pixels it
         * belongs to. Never set on a page read from another process. */
        hd3d_on = mmo_sdlshim_hd3d_frame != NULL && vw->shm->hd3d_mode == 1u;
        if (hd3d_on) {
            hd3d.slot = vw->shm->hd3d_slot;
            hd3d.w = vw->shm->hd3d_w;
            hd3d.h = vw->shm->hd3d_h;
            hd3d.serial = vw->shm->hd3d_serial;
            hd3d.mb = vw->shm->hd3d_mb;
            memcpy(hd3d_u1, vw->shm->hd3d_u1, sizeof hd3d_u1);
            memcpy(hd3d_u2, vw->shm->hd3d_u2, sizeof hd3d_u2);
            memcpy(hd3d_st, vw->shm->hd3d_st, sizeof hd3d_st);
            memcpy(hd3d_bl, vw->shm->hd3d_bl, sizeof hd3d_bl);
            memcpy(hd3d_ofs, vw->shm->hd3d_ofs, sizeof hd3d_ofs);
        }
        __sync_synchronize();
        s1 = vw->shm->seq;
        if (s0 == s1) { got = 1; break; }
        if (tries >= 2) view_sleep_ms(1);
    }

    /*
     * A FRAME THAT COULD NOT BE READ IS NOT DRAWN. What is in the buffer after
     * sixteen failures is half of one frame and half of another, and putting
     * that on screen is a flash a person sees; keeping the last good picture
     * for one more frame is invisible. The textures already hold it, so the
     * window is still presented — skipping the present entirely leaves it to
     * the backend whether anything is on screen at all.
     */
    if (!got) {
        vw->torn++;
        SDL_GetRendererOutputSize(vw->ren, &win_w, &win_h);
        viewer_report_aspect(vw, o, win_w, win_h);
        view_src_rects(o, vw->src_w, vw->src_h, vw->tex_rs, &src0, &src1);
        platrevamp_view_screen_rects(&g, vw->src_w, vw->src_h, vw->sec,
                                  win_w, win_h, rects);
        view_sdl_rect(&dst[0], &rects[0]);
        view_sdl_rect(&dst[1], &rects[1]);
        viewer_draw_world(vw, &src0, &dst[0], vw->src_w, vw->src_h);
        viewer_blit_guest(vw, o, &src1, &dst[1]);
        viewer_draw_ui(vw, win_w, win_h, rects);
        view_frames_note(0);
        SDL_RenderPresent(vw->ren);
        return;
    }
    vw->presented++;
    if (view_trace.on) tt1 = SDL_GetPerformanceCounter();

    /*
     * Which screen the big rect gets. Normally the console's upper one, which
     * is where the game draws the world; swapped, the touch screen, because
     * that is where the world is then (see platrevamp_view_geom.swapped).
     */
    big = platrevamp_view_swaps_screens(&g) ? (upper ? 0 : 1) : (upper ? 1 : 0);
    {
        int i;

        /*
         * AT SCALE 1 THERE IS NOTHING TO SCALE, and the buffer the seqlock
         * already filled is the one to upload. platrevamp_view_upscale answers a
         * scale of 1 with a memcpy whatever the filter says, so calling it
         * here moved the whole frame a second time to arrive at the bytes we
         * were already holding. Measured on the RG556 at hd3d 3, where a
         * screen is 768x576 and there are two of them: 1.30 ms a frame of the
         * window's own 3.77 ms between two refreshes, and the frame's worst
         * scene went from 14.61% of presents repeated to 12.90%. A window
         * that overruns a refresh shows the previous picture twice, so this
         * was buying repeats with nothing.
         *
         * Scale 1 is not a corner either -- the front door picks it for every
         * filter but scale2x (mmo_frontdoor_apply), because both resolutions
         * hand over a frame that already carries the engine's own sub-pixels.
         *
         * THE SCREEN THE GPU COMBINES GOES UP NATIVE, whatever the scale.
         * With the 3D layer kept (hd3d_on) engine A's screen on the page is
         * the 2D planes alone, and the presenter's combine reads it texel for
         * texel beside the recording's own per-pixel inputs -- the layers
         * under the 3D and the status byte -- which are native too. A
         * composite prescaled for scale2x would be read rs times too far into
         * its corner, which is a quarter of the planes and no 3D map, and its
         * smoothed edges would disagree with the status byte about which
         * pixels are 3D. The combined picture comes back at the render grid,
         * past any prescale, and stands in for the whole texture, so
         * prescaling what it replaces is work nobody sees. That texture takes
         * the native frame and is cut in native pixels (tex_rs 1), which is
         * also the right picture should the presenter decline a frame. Engine
         * A is pix[0], which goes to tex[big]; the other screen keeps the
         * filter the player picked.
         */
        vw->tex_rs[0] = vw->tex_rs[1] = o->rs;
        if (hd3d_on) vw->tex_rs[big] = 1;
        for (i = 0; i < 2; i++) {
            const uint32_t *f = fr[i == 0 ? big : big ^ 1];

            if (vw->tex_rs[i] > 1) {
                platrevamp_view_upscale(f, sw, sh, vw->scaled[i], vw->mid,
                                     vw->tex_rs[i], o->filter);
                up[i] = vw->scaled[i];
            } else {
                up[i] = f;
            }
        }
    }
    if (view_trace.on) tt2 = SDL_GetPerformanceCounter();
    /* Into the corner of a texture sized for the widest frame; the rest of it
     * is stale and never drawn, because every copy names this rect. */
    {
        int i;

        for (i = 0; i < 2; i++) {
            SDL_Rect full = { 0, 0, sw * vw->tex_rs[i], sh * vw->tex_rs[i] };

            SDL_UpdateTexture(vw->tex[i], &full, up[i], full.w * 4);
        }
        view_src_rects(o, sw, sh, vw->tex_rs, &src0, &src1);
        /* The 3D layer is on the GPU: the presenter combines it with the
         * native composite just uploaded -- engine A's screen, wherever
         * that screen went. */
        if (hd3d_on) {
            hd3d.tex = vw->tex[big];
            hd3d.pw = (unsigned)sw;
            hd3d.u1 = hd3d_u1;
            hd3d.u2 = hd3d_u2;
            hd3d.st = (const uint8_t *)hd3d_st;
            hd3d.bl = hd3d_bl;
            hd3d.ofs = hd3d_ofs;
            mmo_sdlshim_hd3d_frame(&hd3d);
        }
    }
    if (view_trace.on) tt3 = SDL_GetPerformanceCounter();

    vw->src_w = sw;
    vw->src_h = sh;
    if (!vw->sized) {
        vw->sized = 1;
        viewer_size_to_frame(vw, o, sw, sh);
    }

    /*
     * THE SMART LAYOUT MAKES ROOM RATHER THAN TAKING IT. Growing the touch
     * screen inside a fixed window would shrink the game by a quarter at
     * exactly the moment a battle starts, which is the wrong way round — so the
     * window widens instead, keeping its height and keeping the main screen the
     * size it already was. It narrows again when the pen stops being wanted.
     *
     * Not while fullscreen or maximized (the player has said what size they
     * want), and not past the display's usable width — there the picture simply
     * refits and letterboxes, which is merely less good rather than wrong.
     */
    if (o->layout == PLATREVAMP_LAYOUT_SMART ||
        o->layout == PLATREVAMP_LAYOUT_FILL) {
        /* A hidden second screen never asks for room: the vanilla watch
         * samples the pen, and growing a band nobody can see for it would
         * shove the world around for nothing. */
        int want = (vw->shm->touch_wanted && !viewer_hides_second(vw))
                       ? PLATREVAMP_VIEW_SEC_MAX
                       : PLATREVAMP_VIEW_SEC_MIN;
        int was = vw->sec;

        if (vw->sec < want) vw->sec += PLATREVAMP_VIEW_SEC_STEP;
        else if (vw->sec > want) vw->sec -= PLATREVAMP_VIEW_SEC_STEP;
        if (vw->sec < PLATREVAMP_VIEW_SEC_MIN) vw->sec = PLATREVAMP_VIEW_SEC_MIN;
        if (vw->sec > PLATREVAMP_VIEW_SEC_MAX) vw->sec = PLATREVAMP_VIEW_SEC_MAX;

        /* fill grows the panel in place; the window stays put. */
        if (o->layout == PLATREVAMP_LAYOUT_SMART && vw->sec != was) {
            Uint32 fl = SDL_GetWindowFlags(vw->win);

            if (!(fl & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_FULLSCREEN_DESKTOP
                        | SDL_WINDOW_MAXIMIZED))) {
                SDL_Rect usable;
                int ww = 0, wh = 0, cw = 0, ch = 0, target;

                SDL_GetWindowSize(vw->win, &ww, &wh);
                platrevamp_view_composed_wh(o->layout, vw->src_w, vw->src_h,
                                         vw->sec, &cw, &ch);
                target = ch > 0 ? (int)(((long)wh * cw) / ch) : ww;
                if (SDL_GetDisplayUsableBounds(
                        SDL_GetWindowDisplayIndex(vw->win), &usable) != 0) {
                    usable.w = target;      /* unknown: do not second-guess */
                }
                if (target > usable.w) target = usable.w;
                if (target > 0 && target != ww)
                    SDL_SetWindowSize(vw->win, target, wh);
            }
        }
    }

    SDL_GetRendererOutputSize(vw->ren, &win_w, &win_h);
    viewer_report_aspect(vw, o, win_w, win_h);
    platrevamp_view_screen_rects(&g, sw, sh, vw->sec, win_w, win_h, rects);
    view_sdl_rect(&dst[0], &rects[0]);
    view_sdl_rect(&dst[1], &rects[1]);
    viewer_draw_world(vw, &src0, &dst[0], sw, sh);
    viewer_blit_guest(vw, o, &src1, &dst[1]);
    viewer_draw_ui(vw, win_w, win_h, rects);
    view_frames_note(s0);
    SDL_RenderPresent(vw->ren);

    if (view_trace.on) {
        double total;

        tt4 = SDL_GetPerformanceCounter();
        view_trace.copy    += view_trace_ms(tt0, tt1);
        view_trace.scale   += view_trace_ms(tt1, tt2);
        view_trace.upload  += view_trace_ms(tt2, tt3);
        view_trace.present += view_trace_ms(tt3, tt4);
        total = view_trace_ms(tt0, tt4);
        if (total > view_trace.worst) view_trace.worst = total;
        if (++view_trace.n >= 300u) {
            double n = (double)view_trace.n;

            fprintf(stderr, "platrevamp-view: %ux%u rs %d over %u presents:"
                            " copy %.2f  prescale %.2f  upload %.2f"
                            "  present %.2f ms (worst frame %.2f)\n",
                    (unsigned)sw, (unsigned)sh, o->rs, view_trace.n,
                    view_trace.copy / n, view_trace.scale / n,
                    view_trace.upload / n, view_trace.present / n,
                    view_trace.worst);
            fflush(stderr);
            view_trace.n = 0;
            view_trace.copy = view_trace.scale = 0.0;
            view_trace.upload = view_trace.present = 0.0;
            view_trace.worst = 0.0;
        }
    }
}

/* ------------------------------------------------------------------ */
/* The loop                                                            */
/* ------------------------------------------------------------------ */

/*
 * One loop for both halves of this program's life. A viewer that had to be
 * started after the game could not say "the game is not running" — the thing a
 * player most needs told — so the window comes up first and the channel is
 * attached from inside the frame loop. Every state is a picture: waiting, the
 * game, or the reason there is no game.
 */
enum view_state { VIEW_WAITING, VIEW_LIVE, VIEW_FAILED };

static int viewer_run(struct viewer *vw, const struct view_opts *o,
                      struct view_input *in)
{
    static uint32_t frame[2][PLATREVAMP_VIEW_FRAME_WORDS];
    struct view_audio audio = { 0 };
    struct view_msg msg;
    char scratch[3][96];
    SDL_AudioDeviceID adev = 0;
    enum attach_result st = ATTACH_NO_CHANNEL;
    enum view_state state = VIEW_WAITING;
    int audio_started = 0, running = 1, stalled = 0, rc = 0, focus_shown = -1;
    uint64_t starved_seen = 0;
    Uint64 governor_next = 0;       /* the governor's next pass, in ticks */
    Uint64 clock_next = 0;          /* when a held clock key may step again */
    uint32_t last_seq = 0;
    unsigned tick = 0, waited_ms = 0, shot_frames = 0;
    Uint64 next_tick = 0, t0 = SDL_GetTicks64();

    view_audio_log_open();
    view_msg_lines(&msg, ATTACH_NO_CHANNEL, vw, o, scratch);

    if (o->clicks != NULL)
        view_clicks_load(o->clicks);

    while (running) {
        SDL_Event ev;

        if (view_clicks_n > 0)
            view_clicks_post(SDL_GetTicks64() - t0);
#if !defined(__ANDROID__)
        if (vw->top_ren != NULL)
            view_input_panel(SDL_GetWindowID(vw->win));
#endif
        while (SDL_PollEvent(&ev)) {
#if !defined(__ANDROID__)
            if (vw->top_ren != NULL
                && (ev.type == SDL_FINGERDOWN || ev.type == SDL_FINGERUP
                    || ev.type == SDL_FINGERMOTION)) {
                int tw = 0, th = 0;

                SDL_GetRendererOutputSize(vw->ren, &tw, &th);
                if (!view_pointer_touch(&ev, SDL_GetWindowID(vw->top_win),
                                        tw, th))
                    continue;
            }
#endif
            /* Input first, and it says whether it took the event: while a text
             * field is open Escape cancels the field rather than ending the
             * session, and a typed line is not a chord. */
            if (view_input_event(in, &ev)) continue;
            /* Then the UI layer, in every layout: a click or a wheel an
             * element claims is the element's, never also a pen tap or a
             * window chord — that claim is what makes the top screen
             * clickable. */
            {
                struct view_ui_frame f =
                    viewer_ui_frame(vw, o, view_input_typing(in));

                /* Focus follows the click: a left press anywhere off the
                 * chat panel while a line is composing puts the field away
                 * (the guest keeps the draft), and the press still lands
                 * where it fell — a button both defocuses and acts. */
                if (ev.type == SDL_MOUSEBUTTONDOWN &&
                    ev.button.button == SDL_BUTTON_LEFT &&
                    vw->hud.any && vw->hud.snap.composing &&
                    !view_ui_chat_pointer_on(&vw->ui_chat, &f, ev.button.x,
                                             ev.button.y))
                    view_hud_push(&vw->hud, PLATREVAMP_HUD_CMD_COMPOSE, 0);

                if (view_ui_layer_event(&vw->ui, &ev, &f)) continue;
            }
            switch (ev.type) {
            case SDL_QUIT:
                running = 0;
                break;
            case SDL_WINDOWEVENT:
                if (ev.window.event == SDL_WINDOWEVENT_SHOWN
                    || ev.window.event == SDL_WINDOWEVENT_EXPOSED
                    || ev.window.event == SDL_WINDOWEVENT_FOCUS_GAINED)
                    viewer_claim_input(vw);
                viewer_title_for_focus(vw, stalled);
                break;
            case SDL_KEYDOWN:
                if (ev.key.keysym.sym == SDLK_ESCAPE) running = 0;
                if (ev.key.keysym.sym == SDLK_F11 ||
                    (ev.key.keysym.sym == SDLK_RETURN &&
                     (ev.key.keysym.mod & KMOD_ALT) != 0)) {
                    Uint32 fs = SDL_GetWindowFlags(vw->win) &
                                SDL_WINDOW_FULLSCREEN_DESKTOP;

                    SDL_SetWindowFullscreen(vw->win, fs ? 0 :
                                            SDL_WINDOW_FULLSCREEN_DESKTOP);
                }
                /*
                 * The world's clock: an hour a press, ten minutes a step
                 * while the key is held, and the step rate is this
                 * window's rather than the desktop's.
                 *
                 * THE HOLD IS WHY THE RATE IS OURS. A held key repeats at
                 * whatever rate the desktop is set to, and an hour a
                 * repeat turned one hold into thirty-two hours: that run
                 * is in the owner's own log, consecutive, the day after
                 * the key landed, which is a key that cannot be aimed
                 * (2026-09-15). Ten minutes every hundred milliseconds
                 * sweeps a whole day in about fourteen seconds and lets
                 * dusk be stopped on.
                 *
                 * The window only asks. The guest is where the key is
                 * refused outside a development build, the same way every
                 * other command on this ring is decided there.
                 */
                if (ev.key.keysym.sym == SDLK_F8 ||
                    ev.key.keysym.sym == SDLK_F9) {
                    int back = ev.key.keysym.sym == SDLK_F9;
                    Uint64 now = SDL_GetTicks64();

                    if (!ev.key.repeat) {
                        view_hud_push(&vw->hud, PLATREVAMP_HUD_CMD_TIME,
                                      back ? -60 : 60);
                        /* The sweep starts after a pause long enough for a
                         * second deliberate press to land in it. */
                        clock_next = now + 500;
                    } else if (now >= clock_next) {
                        view_hud_push(&vw->hud, PLATREVAMP_HUD_CMD_TIME,
                                      back ? -10 : 10);
                        clock_next = now + 100;
                    }
                }
                if (ev.key.keysym.sym == SDLK_F12) {
                    char stamp[64], path[1024];
                    time_t t = time(NULL);
                    struct tm *tm = localtime(&t);

                    strftime(stamp, sizeof stamp, "platrevamp-%Y%m%d-%H%M%S.ppm",
                             tm);
                    snprintf(path, sizeof path, "%s%s%s",
                             o->shots ? o->shots : "", o->shots ? "/" : "",
                             stamp);
                    view_write_shot(vw->ren, path);
                }
                break;
            }
        }

        /* Attaching, from inside the loop: ten times a second is far more
         * often than a game takes to start and far too rare to cost anything. */
        if (state == VIEW_WAITING && tick % 6 == 0) {
            st = viewer_attach(vw, o->name);
            if (st == ATTACH_OK) {
                fprintf(stderr, "platrevamp-view: attached to '%s'\n", o->name);
                if (!o->no_audio)
                    audio.v = vw->shm;
                /* The typing page is named after this one and exists for as
                 * long as the window does, so a client that opens a text field
                 * at any point in the session finds somewhere to be typed to. */
                view_input_open_text(in, o->name);
                /* And the page the game paces against, for the same span and
                 * named the same way. Only where this renderer really presents
                 * on the panel: a window paced by SDL_Delay would be
                 * publishing its OWN clock, and a game pacing to that is a
                 * loop chasing itself. platform.h says the rest. */
                if (vw->vsync) mmo_plat_vsync_publish(o->name);
                state = VIEW_LIVE;
                vw->status_changed_ms = SDL_GetTicks64();
            } else if (st == ATTACH_BAD_VERSION) {
                /* Not a wait: the page is there and we cannot read it. */
                view_msg_lines(&msg, st, vw, o, scratch);
                fprintf(stderr, "platrevamp-view: %s\n", msg.line[0]);
                state = VIEW_FAILED;
                rc = 3;
            } else if (o->wait_ms > 0 && waited_ms >= (unsigned)o->wait_ms) {
                view_msg_lines(&msg, st, vw, o, scratch);
                fprintf(stderr, "platrevamp-view: %s\n", msg.line[0]);
                state = VIEW_FAILED;
                /* Told apart on the way out: nothing there at all is a game
                 * that never started, a page without our magic is a name
                 * somebody else is holding. */
                rc = st == ATTACH_NO_MAGIC ? 3 : 2;
            } else if (st == ATTACH_NO_MAGIC) {
                /*
                 * A PAGE WITHOUT THE MAGIC IS A WAIT, NOT A REFUSAL. The game
                 * creates the page, fills the header in and stores the magic
                 * last, so a window that looks in that gap sees a page that is
                 * not one of ours yet — and refusing there kills the window of
                 * a session whose game is starting normally. Only the wait
                 * running out turns it into a failure.
                 */
                view_msg_lines(&msg, st, vw, o, scratch);
            }
        }

        if (state == VIEW_LIVE) {
            /*
             * THE DEVICE OPENS AT THE GAME'S RATE, AND NOT BEFORE IT KNOWS IT.
             *
             * `audio_rate` is 0 until the game has published once, and this
             * used to open the device the moment the page attached and fall
             * back to the console's 32,728 Hz for that 0. A window that won
             * that race played the game's 48,000 material through a 32,728
             * device for the whole session -- low pitched and glitchy -- and
             * it is opened once and never revisited, so the run never
             * recovered. Offline always won it, because the game reaches its
             * title at once while a join takes seconds; that is why it sounded
             * broken on one row and fine on the other.
             *
             * The game states its rate before the first publish now
             * (platrevamp_mixer.c), so this only has to wait for the first
             * publish rather than guess what it will say.
             */
            if (adev == 0 && !o->no_audio && vw->shm != NULL
                && vw->shm->audio_rate != 0) {
                /* Play from now, not from a ring of stale samples published
                 * before this window existed. */
                audio.tail = vw->shm->audio_head;
                audio.frac = 0;
                /* One ring frame per output frame until the governor has a
                 * cushion to steer by. */
                audio.step = audio.base != 0 ? audio.base : VIEW_STEP_ONE;
                adev = view_audio_open(&audio, o->audio_device);
            }
            /*
             * Start the sound only once there is a cushion, and re-establish it
             * after a starve. Producer and device run at the same rate by
             * construction, so the ring stays at whatever level playback starts
             * at; starting at zero makes every slightly-early callback pad
             * silence, which is a permanent crackle. 6,144 frames is 188 ms —
             * deeper than the worst measured stall, inaudible against the
             * game's own response time.
             */
            if (adev != 0 && audio_started) {
                uint64_t starved_now;

                SDL_LockAudioDevice(adev);
                starved_now = audio.starved;
                SDL_UnlockAudioDevice(adev);
                if (starved_now != starved_seen) {
                    starved_seen = starved_now;
                    SDL_PauseAudioDevice(adev, 1);
                    audio_started = 0;
                    audio.backlog_avg = 0;
                    view_audio_logf("starve: paused, %llu frames padded so far",
                                    (unsigned long long)starved_now);
                }
            }
            if (adev != 0 && !audio_started) {
                uint32_t head = __atomic_load_n(&vw->shm->audio_head,
                                                __ATOMIC_ACQUIRE);

                if (head - audio.tail >= view_audio_scaled(vw->shm, 6144u)) {
                    SDL_PauseAudioDevice(adev, 0);
                    audio_started = 1;
                    view_audio_logf("start: backlog %u frames (%llu ms)",
                                    head - audio.tail,
                                    (unsigned long long)(head - audio.tail)
                                        * 1000u / view_audio_rate(vw->shm));
                }
            }
            /*
             * The governor, and it steers a RATE now rather than cutting the
             * waveform. The game and the audio device share no clock: the game
             * mixes one frame's audio per simulated frame, so what it makes in
             * a wall second is its frame rate times a constant, and the device
             * drains its own crystal's idea of the rate. Nothing else takes
             * frames out, so the backlog between them walks -- one way until
             * it hits the ring's capacity and playback pins a whole second
             * late, the other until the ring runs dry and the starve repair
             * above re-lands it.
             *
             * It used to be answered by DROPPING a frame or a few per pass,
             * which is sixty seams a second in the waveform. Measured on the
             * handheld once the game was paced on the display: trims climbing
             * at sixty a second for as long as the game held its rate. So the
             * cushion's error steers the fractional step the callback reads
             * at instead -- proportional, slew-limited, and clamped to half a
             * per cent, which is a pitch offset nothing can hear and no seam
             * at all. Steady state leaves the backlog a little off target,
             * which is what proportional control does and costs a few
             * milliseconds of latency.
             *
             * The one cut left is for being grossly behind (a debugger, the
             * pinned state): half a per cent would take minutes to walk back a
             * second of backlog, so that one re-lands on the cushion in a
             * single move and says so in the log.
             *
             * AND IT STEERS ONLY WHERE THERE IS SOMETHING TO STEER AGAINST,
             * which is the half of this that was missing. It was written for
             * a guest paced on a display: that guest really does produce a
             * steady fraction of a per cent more audio than the device drains
             * for as long as the session lasts, and a rate is the only answer
             * that is not a seam. A guest keeping the CONSOLE'S own frame has
             * no such offset -- two free-running crystals a few parts per
             * million apart -- so proportional control on the cushion has
             * nothing to correct and spends its whole authority hunting the
             * target. Measured on this machine 2026-09-08, unlocked, over
             * 23 s: the backlog oscillated 5877..6976 around a 6144 target
             * and the rate swung +0.500% to -0.215% and back. Half a per cent
             * of WANDER is a slow vibrato, and it is far easier to hear than
             * the fixed offset the clamp was sized against.
             *
             * So: paced on the display, steer. Keeping the console's frame,
             * hold the step at the rate the page states and let the gross cut
             * be the only thing that ever moves it -- which is exactly what
             * this did before the handheld needed otherwise.
             */
            if (adev != 0 && audio_started
                && SDL_GetTicks64() >= governor_next) {
                uint32_t head = __atomic_load_n(&vw->shm->audio_head,
                                                __ATOMIC_ACQUIRE);
                /* The cushion to hold, and it is the one playback starts on
                 * and the starve repair re-lands on: steering towards any
                 * other number would quietly move the latency between a
                 * sound existing and a player hearing it. */
                uint32_t target = view_audio_scaled(vw->shm, 6144u);
                uint32_t backlog, skip = 0;
                long err, want_step, step, base;
                long long refresh = 0, refresh_period = 0;
                int steering;

                /* The same question the pacer asks, asked of the same marks:
                 * this window's own, because this window is the one that makes
                 * them. `vsync` is the condition the page is published under,
                 * so a window that only looks vsynced is not mistaken for one
                 * the game is following. ASKED BEFORE THE DEVICE LOCK: the
                 * miss path in there can open and map a page, and the audio
                 * callback must not wait behind that. */
                steering = vw->vsync
                           && mmo_plat_vsync_next(&refresh, &refresh_period) > 0;
                governor_next = SDL_GetTicks64() + VIEW_GOVERNOR_MS;

                SDL_LockAudioDevice(adev);
                backlog = head - audio.tail;
                if (backlog > view_audio_scaled(vw->shm, 16384u)) {
                    skip = backlog - view_audio_scaled(vw->shm, 6144u);
                    audio.tail += skip;
                    audio.trimmed += skip;
                    backlog -= skip;
                }
                /* Read faster than the game writes while the cushion is deep,
                 * slower while it is thin. TWO TERMS, because the two things
                 * this corrects have different shapes. The standing rate
                 * difference -- a display-locked guest making a third of a
                 * per cent more audio than the device drains, for the whole
                 * session -- is learned by the integral, slowly: a cushion's
                 * worth of error moves it a twentieth of a per cent a second,
                 * so it settles in a minute and then holds the pitch where
                 * the rates actually meet, with the backlog on its target.
                 * The proportional term is for what is left: a burst of
                 * made-up frames after a stall, a sample taken a frame early.
                 * It was one part in twenty, which asked for the whole half
                 * per cent over a fifth of a cushion, and measured on the
                 * RG556 (2026-09-10) it followed every 500-frame ripple with
                 * a quarter of a per cent of pitch, a slow four-cent glide
                 * that never settled. One part in a hundred of a four-second
                 * average asks a few hundredths of a per cent for the same
                 * ripple -- under a cent -- and the integral carries the
                 * standing part. Its gain is small on purpose: at one part
                 * in eight hundred the loop, with the average's lag in it,
                 * overshot to the clamp at start and then swung the rate a
                 * sixth of a per cent either way for the rest of the session
                 * (measured 2026-09-11); at one in two thousand it settles in
                 * about twenty seconds with nothing to hear. */
                /* The pitch first, the cushion second. The ratio is read
                 * off the page every pass, so a game that changes its mixer's
                 * rate mid-session is followed rather than played wrong for
                 * the rest of the run -- and the governor's trim is a nudge
                 * either side of THAT rather than either side of 1.0, which
                 * would be a half-per-cent correction on top of a permanent
                 * one. */
                view_audio_rebase(&audio);
                base = (long)(audio.base != 0 ? audio.base : VIEW_STEP_ONE);
                if (!steering) {
                    want_step = base;
                } else {
                    long tgt = (long)(target != 0 ? target : 1u);

                    /* THE BACKLOG IS STEERED BY ITS AVERAGE, not by the
                     * sample. The writer lands a whole frame's audio at a
                     * time and a made-up frame lands two, so any one reading
                     * is off by up to a frame or two of ring depending on
                     * where the writer was; steering the pitch by that is
                     * steering it by noise. Four seconds of averaging takes
                     * the noise out and leaves what is real -- a cushion
                     * that is actually walking -- with a delay no ear can
                     * connect to anything. NOT seeded from the display's
                     * measured period: that seed read 59.68 Hz for a 60.00
                     * panel on 2026-09-11 and started the integral a third
                     * of a per cent the wrong way, forty seconds pinned at
                     * the clamp. The period estimate is for pacing, where
                     * the marks themselves keep it honest; here only the
                     * backlog can. */
                    if (audio.backlog_avg <= 0)
                        audio.backlog_avg = (long)backlog;
                    else
                        audio.backlog_avg += ((long)backlog
                                              - audio.backlog_avg) / 4;
                    err = audio.backlog_avg - (long)target;
                    audio.integral += (err * base) / (tgt * 2000L);
                    if (audio.integral > (long)VIEW_STEP_SWING)
                        audio.integral = (long)VIEW_STEP_SWING;
                    if (audio.integral < -(long)VIEW_STEP_SWING)
                        audio.integral = -(long)VIEW_STEP_SWING;
                    want_step = base + audio.integral
                                + (err * base) / (tgt * 100L);
                    if (want_step < base - (long)VIEW_STEP_SWING)
                        want_step = base - (long)VIEW_STEP_SWING;
                    if (want_step > base + (long)VIEW_STEP_SWING)
                        want_step = base + (long)VIEW_STEP_SWING;
                }
                step = (long)(audio.step != 0 ? audio.step : (uint32_t)base);
                if (want_step > step + (long)VIEW_STEP_SLEW)
                    step += (long)VIEW_STEP_SLEW;
                else if (want_step < step - (long)VIEW_STEP_SLEW)
                    step -= (long)VIEW_STEP_SLEW;
                else
                    step = want_step;
                audio.step = (uint32_t)step;
                SDL_UnlockAudioDevice(adev);
                if (skip > view_audio_scaled(vw->shm, 6144u))
                    view_audio_logf("reskip: dropped %u frames to reland on "
                                    "the cushion", skip);
            }
            /*
             * The second-by-second ledger, and the drop alarm. `tail` and the
             * counters belong to the callback thread, so they are read under
             * the device lock; `backlog / rate` is the whole latency between a
             * sound existing and a player hearing it, minus one device buffer.
             */
            if (adev != 0) {
                static Uint64 audio_log_next, audio_say_next;
                static uint64_t dropped_seen, dropped_said, starved_said;
                Uint64 now_ms = SDL_GetTicks64();
                uint32_t head = __atomic_load_n(&vw->shm->audio_head,
                                                __ATOMIC_ACQUIRE);
                uint32_t tail_now, step_now;
                uint64_t dropped_now, starved_now, trimmed_now;

                SDL_LockAudioDevice(adev);
                tail_now = audio.tail;
                step_now = audio.step != 0 ? audio.step : VIEW_STEP_ONE;
                dropped_now = audio.dropped;
                starved_now = audio.starved;
                trimmed_now = audio.trimmed;
                SDL_UnlockAudioDevice(adev);
                if (dropped_now != dropped_seen) {
                    view_audio_logf("OVERRUN: dropped %llu frames; the ring "
                                    "now plays a full second late",
                                    (unsigned long long)(dropped_now
                                                         - dropped_seen));
                    dropped_seen = dropped_now;
                }
                if (now_ms >= audio_log_next) {
                    audio_log_next = now_ms + 1000;
                    view_audio_logf("ring: backlog %u frames (%llu ms) "
                                    "dropped %llu starved %llu trimmed %llu "
                                    "rate %+.3f%% started %d",
                                    head - tail_now,
                                    (unsigned long long)(head - tail_now)
                                        * 1000u / view_audio_rate(vw->shm),
                                    (unsigned long long)dropped_now,
                                    (unsigned long long)starved_now,
                                    (unsigned long long)trimmed_now,
                                    ((double)step_now - (double)VIEW_STEP_ONE)
                                        * 100.0 / (double)VIEW_STEP_ONE,
                                    audio_started);
                    /* The same figures to stderr every ten seconds, and at
                     * once whenever a frame was padded or dropped since the
                     * last time. On the handheld stderr is logcat, and a
                     * capture taken beside the engine's pc-pace blocks
                     * otherwise says nothing about what the player heard:
                     * the file above lives where adb cannot always reach it
                     * and is rotated by the next run. Ten seconds, because
                     * the engine already says something every five. */
                    if (now_ms >= audio_say_next
                        || starved_now != starved_said
                        || dropped_now != dropped_said) {
                        audio_say_next = now_ms + 10000;
                        starved_said = starved_now;
                        dropped_said = dropped_now;
                        fprintf(stderr, "platrevamp-view: ring backlog %llu ms,"
                                        " dropped %llu, starved %llu,"
                                        " trimmed %llu, rate %+.3f%%\n",
                                (unsigned long long)(head - tail_now)
                                    * 1000u / view_audio_rate(vw->shm),
                                (unsigned long long)dropped_now,
                                (unsigned long long)starved_now,
                                (unsigned long long)trimmed_now,
                                ((double)step_now - (double)VIEW_STEP_ONE)
                                    * 100.0 / (double)VIEW_STEP_ONE);
                    }
                }
            }

            /* What the player is doing, every frame and published only when it
             * changed. Before the picture, so a button pressed during this
             * frame's wait reaches the game's next sample rather than the one
             * after it. */
            {
                struct platrevamp_view_geom g = viewer_geom(vw, o);
                int in_w = 0, in_h = 0;

                SDL_GetRendererOutputSize(vw->ren, &in_w, &in_h);
                view_input_publish(in, vw->shm, &g, vw->src_w, vw->src_h,
                                   vw->sec, in_w, in_h);
                /* A pointer on a UI element is the element's in every
                 * layout: no pen under the chat box, even where the world
                 * rect is the touch screen (the Underground's swap). */
                {
                    struct view_ui_frame f =
                        viewer_ui_frame(vw, o, view_input_typing(in));
                    int mx = 0, my = 0;

                    view_pointer(&mx, &my);
                    if (view_ui_layer_owns_pointer(&vw->ui, &f, mx, my)) {
                        vw->shm->in_touch = 0;
                        in->sent_touch = 0;
                    }
                }
                vw->hud.compose = view_input_typing(in);
            }

            /*
             * Where the session stands. Attached from inside the loop like the
             * frame page and for the same reason: a game may start its session
             * a minute after the window opened, or never — a run with no server
             * publishes no page and simply goes uncaptioned.
             */
            if (vw->status.page == NULL && tick % 6 == 0)
                view_status_attach(&vw->status, o->name);
            if (vw->hud.page == NULL)
                view_hud_attach(&vw->hud, o->name);
            view_hud_poll(&vw->hud);
            if (view_status_poll(&vw->status)) {
                vw->status_changed_ms = SDL_GetTicks64();
                fprintf(stderr, "platrevamp-view: session %s%s%s\n",
                        platrevamp_status_caption(vw->status.state,
                                               vw->status.flags),
                        vw->status.reason[0] ? ": " : "", vw->status.reason);
            }

            /* Ahead of the picture: the game holds the session open for a
             * few seconds after the link dies precisely so this can be read,
             * and a stale last frame under it says nothing. */
            if (view_msg_over(&msg, vw, scratch))
                viewer_present_message(vw, o, &msg);
            else if (vw->shm->seq >= 2) {
                viewer_present(vw, o, frame);
                if (o->record != NULL)
                    view_record_frame(vw->ren, vw->shm, o->record);
            }
            else {
                view_msg_lines(&msg, ATTACH_OK, vw, o, scratch);
                viewer_present_message(vw, o, &msg);
            }
        } else {
            viewer_present_message(vw, o, &msg);
        }

        /*
         * THE REFRESH JUST HAPPENED. A vsynced present returns when the panel
         * has taken the buffer, so this line is the display's own clock read
         * at the one place in the program that can see it. What reads it is
         * the game's pacer, and only where the game is in this process (an
         * app): platform.h says why, and says what happens where it is not.
         *
         * Only when the renderer really is vsynced. A window paced by
         * SDL_Delay would be marking its OWN clock, and a game pacing to that
         * would be a loop chasing itself rather than the panel.
         */
        if (vw->vsync)
            mmo_plat_vsync_mark();

        /*
         * --shot: one picture and out, whichever picture this is. A shot of the
         * refusal screen is as much a thing worth checking as a shot of a
         * frame, and it is how the version guard is asserted rather than
         * described. A few frames first, so the smart layout has finished
         * making room and the backend has actually composited.
         */
        if (o->shot != NULL) {
            int settled = state != VIEW_LIVE ||
                          o->layout != PLATREVAMP_LAYOUT_SMART ||
                          vw->sec == (vw->shm->touch_wanted
                                        ? PLATREVAMP_VIEW_SEC_MAX
                                        : PLATREVAMP_VIEW_SEC_MIN);

            if (state != VIEW_WAITING && ++shot_frames >= 3 && settled) {
                if (view_write_shot(vw->ren, o->shot) != 0) rc = 1;
                break;
            }
        }

        /* Menu > Exit is the same door Esc opens: the session ends with
         * the window, and the launcher is where the player lands. */
        if (view_ui_bar_quit(&vw->ui_bar))
            running = 0;

        /*
         * The window closes on its own when the game ends. Nothing here takes
         * the channel down, so the name going away is "the session is over"; a
         * seq that stops moving with the name still there is a game that died
         * hard, said in the title rather than guessed at.
         */
        if (state == VIEW_LIVE && ++tick % 120 == 0) {
            if (mmo_shm_orphaned(&vw->page)) {
                fprintf(stderr, "platrevamp-view: the game ended; closing\n");
                running = 0;
            }
            if (vw->shm->seq == last_seq && !stalled) {
                stalled = 1;
                viewer_title_for_focus(vw, 1);
            } else if (vw->shm->seq != last_seq && stalled) {
                stalled = 0;
                viewer_title_for_focus(vw, 0);
            }
            last_seq = vw->shm->seq;
        } else {
            tick++;
        }
        if (vw->win != NULL) {
            int has = (SDL_GetWindowFlags(vw->win) & SDL_WINDOW_INPUT_FOCUS) ? 1 : 0;

            if (!stalled && !has && SDL_GetTicks64() - t0 < 4000 && tick % 8 == 0)
                viewer_claim_input(vw);
            if (!stalled && has != focus_shown) {
                focus_shown = has;
                viewer_title_for_focus(vw, 0);
            }
        }

        /*
         * Nothing blocks when the renderer is not vsynced, and a fixed
         * SDL_Delay(1) is not pacing either — it is a 400 KB copy and a full
         * present several hundred times a second. Pace to the engine's own
         * 60.000 Hz by the clock: delay whatever remains of this present's
         * 16 or 17 ms, and resynchronise rather than sprint after a stall.
         * Vsync already presents at the display rate and repeats the last
         * published frame; this is only the fallback. The game ticks on
         * VBlank either way.
         */
        if (!vw->vsync) {
            Uint64 now = SDL_GetTicks64();

            if (next_tick == 0 || now > next_tick + 100) next_tick = now;
            if (next_tick > now) SDL_Delay((Uint32)(next_tick - now));
            next_tick += platrevamp_view_pace_ms(tick);
        }
        view_frames_report();
        waited_ms += platrevamp_view_pace_ms(tick);
    }

    if (adev != 0) {
        SDL_CloseAudioDevice(adev);
        /* Said whether or not anything went wrong: a clean session's zeros
         * are the evidence a report wants, and a line that only appears on
         * failure reads as silence either way. (An app the OS kills never
         * gets here; the ten-second mirror above is what a capture has.) */
        fprintf(stderr, "platrevamp-view: audio dropped %llu, starved %llu "
                        "frames over the session\n",
                (unsigned long long)audio.dropped,
                (unsigned long long)audio.starved);
    }
    if (vw->torn != 0)
        fprintf(stderr, "platrevamp-view: %llu of %llu frames could not be read "
                        "whole and were skipped\n",
                (unsigned long long)vw->torn,
                (unsigned long long)(vw->torn + vw->presented));
    if (in->units != 0)
        fprintf(stderr, "platrevamp-view: %lu character(s) typed this session\n",
                in->units);
    if (getenv("PLATREVAMP_VIEW_PACE_REPORT") != NULL) {
        Uint64 dt = SDL_GetTicks64() - t0;

        fprintf(stderr,
                "platrevamp-view: presented %llu in %llu ms%s\n",
                (unsigned long long)vw->presented,
                (unsigned long long)dt,
                vw->vsync ? " (vsync)" : " (clock)");
    }
    /* Closing the window is a person ending the session, and the game cannot
     * see the window. Saying so lets it finish tidily rather than be noticed
     * missing a second later by the pid check. */
    if (vw->shm != NULL) vw->shm->in_quit = 1;
    view_input_close_text(in);
    mmo_plat_vsync_unpublish();
    return rc;
}

/* ------------------------------------------------------------------ */
/* main                                                                */
/* ------------------------------------------------------------------ */

static void usage(const char *argv0)
{
    printf("usage: %s [CHANNEL] [options]\n"
           "\n"
           "  CHANNEL        the page the game's PC_VIEW=NAME names\n"
           "                 (default: " VIEW_DEFAULT_CHANNEL ")\n"
           "  --scale N      initial window scale, 1..8, or auto (the default:\n"
           "                 the largest 16:9 size that fits 90 percent of the display)\n"
           "  --size WxH     initial window in pixels; overrides --scale\n"
           "  --layout MODE  fill (the default: the world is the window, other\n"
           "                 screens a band of their own), smart (the game\n"
           "                 large, the touch screen beside it), stacked (the\n"
           "                 console's own) or wide (side by side); in every\n"
           "                 layout the second screen draws as nothing while\n"
           "                 the game would show the Poketch on it, until the\n"
           "                 bar's Poketch button or K asks for it\n"
           "  --render-scale N  draw from an N-times-larger texture, 1..4\n"
           "                 (default 2)\n"
           "  --filter NAME  nearest, linear (the default; with render-scale\n"
           "                 2+ it is sharp-bilinear), or scale2x (EPX edge\n"
           "                 smoothing, render scale 2-4)\n"
           "  --integer      scale by whole source pixels only\n"
           "  --stretch      fill the window, ignoring proportions\n"
           "  --fullscreen   start fullscreen (F11 / Alt+Enter toggles)\n"
           "  --audio-device NAME  play the sound on this device\n"
           "  --list-audio-devices  print this machine's devices, exit\n"
           "  --no-audio     open no audio device (also PLATREVAMP_VIEW_NO_AUDIO=1)\n"
           "  --offline      no server behind this window: no chat box, and\n"
           "                 no Community, PvP, Trade or Mail on the bar\n"
           "  --shots DIR    where F12 screenshots go (default: here)\n"
           "  --hud-dump     print each hud-page snapshot as it arrives\n"
           "  --record PATH  write the composed window once per game frame,\n"
           "                 raw 32-bit pixels (ffmpeg -pix_fmt bgr0) at\n"
           "                 the window's size; a FIFO feeds an encoder\n"
           "  --clicks PATH  a pointer script, one \"MS X Y\" press a line\n"
           "                 (or \"MS wheel N\"), for a window nobody sits at\n"
           "  --shot PATH    write one composed frame as a binary PPM and\n"
           "                 exit; works under SDL_VIDEODRIVER=dummy, which\n"
           "                 is how a test reads this program's output\n"
           "  --wait MS      how long to wait for the game before the window\n"
           "                 says it is not running; 0 waits forever\n"
           "                 (default 5000)\n"
           "  --ui-screen S  where the window's own UI (the chat box, the\n"
           "                 HUD bar, the party strip) draws:\n"
           "                 both (the default: the whole window), top or\n"
           "                 bottom; F10 cycles them at runtime\n"
           "  --theme DIR    draw the in-game UI with the retail client's own\n"
           "                 art and face: DIR is an extracted client's\n"
           "                 data/themes/default (also PLATREVAMP_THEME, or a\n"
           "                 theme/ folder beside this program); without one\n"
           "                 the same UI draws from primitives\n"
           "  --bind PAD=KEY[,...]  rebind the keyboard; PAD is a, b, x, y,\n"
           "                 l, r, start, select, up, down, left or right and\n"
           "                 KEY is one of SDL's key names\n"
           "  --help         this message\n"
           "\n"
           "The game takes the arrow keys, X and Z (A and B), S and A (X and\n"
           "Y), Q and W (L and R), Enter (Start) and Backspace (Select); the\n"
           "left mouse button is the stylus on the touch screen. A gamepad\n"
           "works if one is plugged in, positionally, so confirm is where a\n"
           "thumb expects it rather than where the letters match.\n"
           "\n"
           "Esc closes the window, F11 or Alt+Enter toggles fullscreen, F12\n"
           "writes a screenshot. While the game has a text field open the\n"
           "keyboard types into it instead — real characters, from your own\n"
           "layout — and Esc leaves the field rather than closing the window.\n"
           "The chat box sits over the picture in every layout: Enter opens\n"
           "the line (Enter sends, Esc closes), the wheel scrolls it, and a\n"
           "click on it is the box's, not the pen's. F10 moves the window's\n"
           "UI between both screens, the top one and the bottom one. F8 and\n"
           "F9 move the world's clock an hour on and an hour back, and ten\n"
           "minutes a step while held, so dusk, night and the next season\n"
           "are things to look at rather than wait for; a release build of\n"
           "the game ignores them.\n"
           "\n"
           "The in-game UI is the retail client's. The HUD bar is bottom\n"
           "right -- Bag, Trainer, Community, PvP, Pokedex, Egg Incubators,\n"
           "Trade, Mail, Gift Shop, Poketch, Menu -- on retail's own keys: B\n"
           "bag, C trainer, N pokedex, D the Menu popup, V friends, G team, I\n"
           "incubators, P trade, H the FAQ. K opens and shuts the Poketch,\n"
           "the game's own lower screen, which this window otherwise leaves\n"
           "out; it stays as you left it through a bag, a battle and a map\n"
           "change. The party strip is on the right edge; O folds it away. A\n"
           "frame is dragged by its title bar and closed with its button or\n"
           "with Esc.\n"
           "\n"
           "The window opens whether or not the game is running, and says why\n"
           "when there is no picture. A page whose version\n"
           "is not this build's is refused on screen rather than drawn, because\n"
           "every field in it has moved and the picture would be skewed.\n",
           argv0);
}

/*
 * Close the window from outside it: the front door's end of a session that the
 * server or the game ended, when this window is a thread of the front door's
 * process (include/inproc.h) and there is no process to stop. The window
 * leaves the way it leaves when a player closes it. SDL_PushEvent is the one
 * call SDL allows from another thread.
 */
void platrevamp_viewer_request_quit(void)
{
    SDL_Event ev;

    memset(&ev, 0, sizeof ev);
    ev.type = SDL_QUIT;
    SDL_PushEvent(&ev);
}

int main(int argc, char **argv)
{
    struct view_opts o = { 0 };
    struct view_input in;
    struct viewer vw;
    int i, want_list = 0, rc;

#ifdef MMO_ONE_EXE
    /* main here is a thread of the front door, not SDL's entry point. */
    SDL_SetMainReady();
#endif
    mmo_plat_crash_install("view");

    o.name = VIEW_DEFAULT_CHANNEL;
    o.scale = PLATREVAMP_VIEW_SCALE_AUTO;
    o.layout = PLATREVAMP_LAYOUT_FILL;
    o.rs = 2;
    o.filter = PLATREVAMP_FILTER_LINEAR;
    o.wait_ms = 5000;

    for (i = 1; i < argc; i++) {
        const char *a = argv[i];

        if (a[0] != '-') { o.name = a; continue; }
        if (strcmp(a, "--help") == 0 || strcmp(a, "-h") == 0) {
            usage(argv[0]);
            return 0;
        } else if (strcmp(a, "--list-audio-devices") == 0) {
            want_list = 1;
        } else if (strcmp(a, "--no-audio") == 0) {
            o.no_audio = 1;
        } else if (strcmp(a, "--offline") == 0) {
            o.offline = 1;
        } else if (strcmp(a, "--integer") == 0) {
            o.integer = 1;
        } else if (strcmp(a, "--stretch") == 0) {
            o.aspect = PLATREVAMP_ASPECT_STRETCH;
        } else if (strcmp(a, "--fullscreen") == 0) {
            o.fullscreen = 1;
        } else if (strcmp(a, "--scale") == 0 && i + 1 < argc) {
            const char *v = argv[++i];

            if (strcmp(v, "auto") == 0) {
                o.scale = PLATREVAMP_VIEW_SCALE_AUTO;
            } else {
                o.scale = atoi(v);
                if (o.scale < 1 || o.scale > 8) {
                    fprintf(stderr, "platrevamp-view: --scale wants 1..8 or auto\n");
                    return 2;
                }
            }
        } else if (strcmp(a, "--size") == 0 && i + 1 < argc) {
            int w = 0, h = 0;

            if (sscanf(argv[++i], "%dx%d", &w, &h) != 2 || w < 1 || h < 1) {
                fprintf(stderr, "platrevamp-view: --size wants WxH\n");
                return 2;
            }
            o.win_w = w;
            o.win_h = h;
        } else if (strcmp(a, "--render-scale") == 0 && i + 1 < argc) {
            o.rs = atoi(argv[++i]);
            if (o.rs < 1 || o.rs > 4) {
                fprintf(stderr, "platrevamp-view: --render-scale wants 1..4\n");
                return 2;
            }
        } else if (strcmp(a, "--layout") == 0 && i + 1 < argc) {
            const char *m = argv[++i];

            if (strcmp(m, "smart") == 0)        o.layout = PLATREVAMP_LAYOUT_SMART;
            else if (strcmp(m, "stacked") == 0) o.layout = PLATREVAMP_LAYOUT_STACKED;
            else if (strcmp(m, "wide") == 0)    o.layout = PLATREVAMP_LAYOUT_WIDE;
            else if (strcmp(m, "fill") == 0)    o.layout = PLATREVAMP_LAYOUT_FILL;
            else {
                fprintf(stderr,
                        "platrevamp-view: --layout wants fill, smart, stacked or wide\n");
                return 2;
            }
        } else if (strcmp(a, "--filter") == 0 && i + 1 < argc) {
            const char *m = argv[++i];

            if (strcmp(m, "nearest") == 0)      o.filter = PLATREVAMP_FILTER_NEAREST;
            else if (strcmp(m, "linear") == 0)  o.filter = PLATREVAMP_FILTER_LINEAR;
            else if (strcmp(m, "scale2x") == 0) o.filter = PLATREVAMP_FILTER_SCALE2X;
            else {
                fprintf(stderr, "platrevamp-view: --filter wants nearest, linear "
                                "or scale2x\n");
                return 2;
            }
        } else if (strcmp(a, "--audio-device") == 0 && i + 1 < argc) {
            o.audio_device = argv[++i];
        } else if (strcmp(a, "--bind") == 0 && i + 1 < argc) {
            o.bind = argv[++i];
        } else if (strcmp(a, "--shots") == 0 && i + 1 < argc) {
            o.shots = argv[++i];
        } else if (strcmp(a, "--shot") == 0 && i + 1 < argc) {
            o.shot = argv[++i];
        } else if (strcmp(a, "--record") == 0 && i + 1 < argc) {
            o.record = argv[++i];
        } else if (strcmp(a, "--clicks") == 0 && i + 1 < argc) {
            o.clicks = argv[++i];
        } else if (strcmp(a, "--wait") == 0 && i + 1 < argc) {
            o.wait_ms = atoi(argv[++i]);
        } else if (strcmp(a, "--ui-screen") == 0 && i + 1 < argc) {
            const char *m = argv[++i];

            if (strcmp(m, "both") == 0)        o.ui_screen = VIEW_UI_CANVAS_BOTH;
            else if (strcmp(m, "top") == 0)    o.ui_screen = VIEW_UI_CANVAS_TOP;
            else if (strcmp(m, "bottom") == 0) o.ui_screen = VIEW_UI_CANVAS_BOTTOM;
            else {
                fprintf(stderr,
                        "platrevamp-view: --ui-screen wants both, top or bottom\n");
                return 2;
            }
        } else if (strcmp(a, "--hud-dump") == 0) {
            o.hud_dump = 1;
        } else if (strcmp(a, "--theme") == 0 && i + 1 < argc) {
            o.theme = argv[++i];
        } else {
            fprintf(stderr, "platrevamp-view: unknown option %s (try --help)\n", a);
            return 2;
        }
    }
    if (o.filter == PLATREVAMP_FILTER_SCALE2X && o.rs < 2) {
        fprintf(stderr, "platrevamp-view: scale2x wants --render-scale 2, 3 or 4\n");
        return 2;
    }
    if (getenv("PLATREVAMP_VIEW_NO_AUDIO") != NULL) o.no_audio = 1;

    /* A handheld whose compositor lays this window over both its panels
     * (anbernic/port): each DS screen is on one, and the UI belongs on the
     * lower, which is the one that takes touch. The variable is the name the
     * compositor knows this window by, apart from the front door's, which the
     * environment already carries. Said twice because SDL2 reads the first and
     * an SDL2 that is SDL3 underneath reads the second. */
    if (getenv("PLATREVAMP_TWO_PANELS") != NULL) {
        o.ui_screen = VIEW_UI_CANVAS_BOTTOM;
        mmo_plat_setenv("SDL_VIDEO_WAYLAND_WMCLASS",
                        getenv("PLATREVAMP_TWO_PANELS"), 1);
        mmo_plat_setenv("SDL_APP_ID", getenv("PLATREVAMP_TWO_PANELS"), 1);
    }
#if !defined(__ANDROID__)
    /* The same on a system that will not do that, with a window for each panel
     * (viewer_open_two). The layout is the console's own, so nothing here
     * makes room in one window for a screen that is in the other. */
    if (getenv("PLATREVAMP_DISPLAYS") != NULL) {
        o.ui_screen = VIEW_UI_CANVAS_BOTTOM;
        o.layout = PLATREVAMP_LAYOUT_STACKED;
        o.wait_ms = 0;          /* the launcher says when to give up */
        SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    }
    if (o.ui_screen == VIEW_UI_CANVAS_BOTTOM
        && (getenv("PLATREVAMP_DISPLAYS") != NULL
            || getenv("PLATREVAMP_TWO_PANELS") != NULL)) {
        view_ui_thumbs_set(1);
        /* Neither window need have the focus for the pad to be the game's. */
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    }
#endif

    /* The gamepad subsystem is asked for here rather than opened on demand,
     * because a pad plugged in before the window opened arrives as a device
     * event only if something is listening. Not fatal — a machine with no
     * joystick support still has a keyboard. */
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "platrevamp-view: SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
#if !defined(__ANDROID__)
    view_input_pads();
#endif
    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0)
        fprintf(stderr, "platrevamp-view: no gamepad support here (%s)\n",
                SDL_GetError());
    view_input_init(&in);
    view_input_attach_present(&in);
    /* After SDL is up: --bind's key names are SDL's own. */
    if (o.bind != NULL && view_input_bind(&in, o.bind) != 0) {
        SDL_Quit();
        return 2;
    }
    if (want_list) {
        view_list_audio_devices();
        SDL_Quit();
        return 0;
    }

    memset(&vw, 0, sizeof vw);
    vw.page.fd = -1;
    view_status_init(&vw.status);
    view_hud_init(&vw.hud);
    view_ui_gpu_init(&vw.ui_gpu);
    vw.hud.dump = o.hud_dump;
    /* The UI layer and its elements. Order is draw order, back to front;
     * events walk it the other way. mmo/docs/UI.md is the guide to adding one. */
    view_ui_layer_init(&vw.ui);
    vw.ui.canvas_mode = o.ui_screen;
    view_ui_offline_set(o.offline);
    view_ui_chat_init(&vw.ui_chat, &vw.hud);
    view_ui_party_init(&vw.ui_party, &vw.hud);
    view_ui_wins_init(&vw.ui_wins, &vw.hud);
    view_ui_bar_init(&vw.ui_bar, &vw.hud, &vw.ui_wins);
    {
        struct view_ui_element party = view_ui_party_element(&vw.ui_party);
        struct view_ui_element chat = view_ui_chat_element(&vw.ui_chat);
        struct view_ui_element wins = view_ui_wins_element(&vw.ui_wins);
        struct view_ui_element bar = view_ui_bar_element(&vw.ui_bar);

        /* Back to front, and so events front to back: a frame dragged over
         * the chat box is above it, and the bar and its popup are above
         * everything, which is where a control strip belongs. */
        view_ui_layer_add(&vw.ui, &party);
        /* Offline the box is never built into the layer at all rather than
         * drawn empty: Enter is then the game's, and the bar below gets the
         * whole floor instead of leaving room for a panel nobody can type
         * into. */
        if (!o.offline)
            view_ui_layer_add(&vw.ui, &chat);
        view_ui_layer_add(&vw.ui, &wins);
        view_ui_layer_add(&vw.ui, &bar);
    }
    if (viewer_open_video(&vw, &o) != 0) {
        viewer_close_video(&vw);
        SDL_Quit();
        return 1;
    }
    /*
     * The art for the UI layer. Retail's when the player points at an
     * extracted client (--theme, then PLATREVAMP_THEME, then a theme/ folder
     * beside the program), and OURS when they do not: view_ui_skin.c paints
     * the same sheets the region table was measured against, so the themed
     * look is what every window gets by default on every platform, with
     * nothing to install and nothing to extract. Called unconditionally for
     * that reason. Only a NAMED theme that will not load is worth a line on
     * stderr; having none is the ordinary case now, not a fault.
     */
    {
        char fallback[1024];
        const char *dir = o.theme;

        if (dir == NULL || dir[0] == '\0')
            dir = getenv("PLATREVAMP_THEME");
        if (dir == NULL || dir[0] == '\0') {
            char exe[512];

            fallback[0] = '\0';
            if (mmo_plat_exe_path(exe, sizeof exe) == 0) {
                char *slash = (char *)mmo_plat_last_sep(exe);
                char probe[1024];
                FILE *pf;

                if (slash != NULL) {
                    *slash = '\0';
                    snprintf(fallback, sizeof fallback, "%s%stheme", exe,
                             mmo_plat_sep());
                    snprintf(probe, sizeof probe, "%s%s%s", fallback,
                             mmo_plat_sep(), view_ui_sheet_file(0));
                    pf = fopen(probe, "rb");
                    if (pf == NULL)
                        fallback[0] = '\0';
                    else
                        fclose(pf);
                }
            }
            dir = fallback;
        }
        view_ui_theme_up(&vw.ui_gpu, vw.ren, dir);
    }
    rc = viewer_run(&vw, &o, &in);
    viewer_close_video(&vw);
    SDL_Quit();
    return rc;
}
