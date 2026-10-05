/*
 * view_channel.h — the shared-memory frame channel, as this repo holds it.
 *
 * The game process is -m32 (its struct layouts are the console's) and the
 * host's SDL2 is a 64-bit ELF that a 32-bit process can neither link nor
 * dlopen, so the two do not meet in a link: the game publishes frames into a
 * shared-memory page and a native 64-bit viewer presents them. This header is
 * that page, and it is the only thing the two sides agree on.
 *
 * WHY THIS FILE EXISTS RATHER THAN AN INCLUDE PATH. The publisher lives in the
 * base engine tree, which is an external checkout this repo never builds from
 * at viewer-build time and which is not present at runtime at all. Reaching
 * into it for a header would make our window unbuildable without it. So the
 * contract is mirrored here, pinned at the version below, and `make viewcheck`
 * compiles this header beside the publisher's and asserts every constant and
 * every field offset agrees — a real comparison rather than a copy nobody
 * rechecks. Derived from the publisher's pc/include/pc_view.h (GPLv3), whose
 * comments carry the full derivation of everything restated here.
 *
 * origin: engine | PLATREVAMP_VIEW_VERSION — the frame-page layout, mirrored from
 * the publisher's pc/include/pc_view.h; see ORIGINS.md
 *
 * THE SEQLOCK. `seq` is even when the frame data is stable and odd while the
 * publisher is writing. A reader snapshots seq (retrying while odd), copies the
 * pixels, and rereads seq; a change means it read a torn frame and must retry.
 * The input words run the other way and need no lock: the viewer owns them, the
 * game samples them once a frame, and a torn read of a key mask is a one-frame
 * glitch no human can produce or perceive.
 *
 * THE PUBLISHER NEVER BLOCKS ON US. Publishing costs the same whether a viewer
 * is running, stopped in a debugger, or was never started, so a slow or absent
 * window can never become an input to the run.
 *
 * ALL FIELDS ARE uint32_t ON PURPOSE. The page is shared across two ABIs, so
 * its layout has to be identical under -m32 and -m64; nothing here may become a
 * pointer, a long, or anything whose width or alignment moves.
 */

#ifndef PLATREVAMP_VIEW_CHANNEL_H
#define PLATREVAMP_VIEW_CHANNEL_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PLATREVAMP_VIEW_MAGIC   0x50504C56u /* 'PPLV' */

/*
 * THE PINNED VERSION. A page whose version is not this one is not a page we can
 * read: the field offsets below moved, so every pixel would land somewhere
 * else. A viewer says so on screen and refuses rather than drawing a skewed
 * picture, which is the one failure this protocol names by name. Bumping this
 * number means rechecking the struct against the publisher's, and `make
 * viewcheck` is what turns a silent drift into a loud one.
 *
 * 1008 is the engine's page 7 with WIDE_MAX raised by this build's own header
 * patch (mods/platrevamp/patches/pc/include/pc_view.h.patch) and the kept-3D
 * block appended; a vanilla 7 page has smaller pixel arrays and is refused on
 * sight rather than read skewed, and a 1007 reader would miss the block.
 * 1009 appends the keyboard-and-mouse block after it (out_fps, in_fps_*).
 */
#define PLATREVAMP_VIEW_VERSION 1009u

/* One DS screen, natively. */
#define PLATREVAMP_VIEW_W 256
#define PLATREVAMP_VIEW_H 192

/*
 * Wide rendering: the most columns a screen may carry when the publisher widens
 * the 3D field of view (684 is 32:9 against 192 rows, wide enough for an
 * adaptive aspect to follow any real window; the engine's own 342 stops at
 * 16:9). Rows are PACKED AT THE FRAME'S OWN `width`, so a native frame is
 * byte-for-byte what this protocol always carried and a wide one simply uses
 * more of the array — and a reader that ignores `width` reads a wide frame
 * skewed, which is why the version guard above is not optional.
 */
#define PLATREVAMP_VIEW_WIDE_MAX 684u

/* Internal resolution: the 3D layer may be rasterized at this many times the
 * DS's pixel count on each axis, and `width`/`height` say what is in the page.
 * Must match the publisher's PC_VIEW_HD_MAX: the input and audio words sit
 * after the pixel arrays, so a smaller number here puts keys and sound
 * inside the game's picture. */
#define PLATREVAMP_VIEW_HD_MAX 4u

/* One screen's pixel array, in words: the widest frame at the highest internal
 * resolution. Readers size their scratch from this. */
#define PLATREVAMP_VIEW_FRAME_WORDS                                               \
    (PLATREVAMP_VIEW_WIDE_MAX * PLATREVAMP_VIEW_HD_MAX * PLATREVAMP_VIEW_H              \
     * PLATREVAMP_VIEW_HD_MAX)

/*
 * The audio ring. The publisher writes stereo frames at the head and advances
 * it; a reader owns its tail in its own memory, so a viewer paused in a
 * debugger costs the publisher nothing and one that falls a full ring behind
 * skips itself forward. One stereo frame is one uint32_t, left in the low half,
 * so a frame is indivisible.
 */
#define PLATREVAMP_VIEW_AUDIO_FRAMES 32768u
/* The guest's own rate, 33,513,982 / 1024. The rounder 32,768 plays 0.1% fast. */
#define PLATREVAMP_VIEW_AUDIO_RATE 32728u

/* Button bits, positive, the console SDK's own values. */
#define PLATREVAMP_VIEW_KEY_A      0x0001u
#define PLATREVAMP_VIEW_KEY_B      0x0002u
#define PLATREVAMP_VIEW_KEY_SELECT 0x0004u
#define PLATREVAMP_VIEW_KEY_START  0x0008u
#define PLATREVAMP_VIEW_KEY_RIGHT  0x0010u
#define PLATREVAMP_VIEW_KEY_LEFT   0x0020u
#define PLATREVAMP_VIEW_KEY_UP     0x0040u
#define PLATREVAMP_VIEW_KEY_DOWN   0x0080u
#define PLATREVAMP_VIEW_KEY_R      0x0100u
#define PLATREVAMP_VIEW_KEY_L      0x0200u
#define PLATREVAMP_VIEW_KEY_X      0x0400u
#define PLATREVAMP_VIEW_KEY_Y      0x0800u

/* What the game wants of the keyboard and mouse (out_fps), set while the
 * client's development first-person mods are on. MODS: Escape is the game's
 * menu key rather than the window's quit. KEYS: the field is in free play and
 * takes WASD and the rest (in_fps_keys) in place of the pad's letter keys.
 * MOUSE: grab the pointer and send its motion as look (in_fps_dx/dy). */
#define PLATREVAMP_VIEW_FPS_MODS  0x1u
#define PLATREVAMP_VIEW_FPS_KEYS  0x2u
#define PLATREVAMP_VIEW_FPS_MOUSE 0x4u

/* in_fps_keys: levels, Quake's default binds. The mouse buttons ride above
 * bit 24 (left, right, middle) so one word carries every level. */
#define PLATREVAMP_VIEW_FK_FORWARD  (1u << 0)   /* W */
#define PLATREVAMP_VIEW_FK_BACK     (1u << 1)   /* S */
#define PLATREVAMP_VIEW_FK_LEFT     (1u << 2)   /* A */
#define PLATREVAMP_VIEW_FK_RIGHT    (1u << 3)   /* D */
#define PLATREVAMP_VIEW_FK_JUMP     (1u << 4)   /* Space */
#define PLATREVAMP_VIEW_FK_FIRE     (1u << 5)   /* Ctrl */
#define PLATREVAMP_VIEW_FK_WALK     (1u << 6)   /* Shift */
#define PLATREVAMP_VIEW_FK_USE      (1u << 7)   /* E */
#define PLATREVAMP_VIEW_FK_WEAPON1  (1u << 8)   /* 1..8 are bits 8..15 */
#define PLATREVAMP_VIEW_FK_NEXT     (1u << 16)  /* ] or the wheel up */
#define PLATREVAMP_VIEW_FK_PREV     (1u << 17)  /* [ */
#define PLATREVAMP_VIEW_FK_STRAFE   (1u << 18)  /* Alt */
#define PLATREVAMP_VIEW_FK_MOUSE1   (1u << 24)
#define PLATREVAMP_VIEW_FK_MOUSE2   (1u << 25)
#define PLATREVAMP_VIEW_FK_MOUSE3   (1u << 26)

struct platrevamp_view_shm {
    uint32_t magic;
    uint32_t version;
    /* The process publishing here, so a second game process that finds this
     * name taken can say whose it is. One page has exactly one writer. */
    volatile uint32_t publisher;

    /* Frame channel: the game writes, the viewer reads, seqlock as above. */
    volatile uint32_t seq;
    volatile uint32_t frame_lo;
    volatile uint32_t frame_hi;
    volatile uint32_t upper_engine; /* 0 = engine A on top, 1 = engine B */
    volatile uint32_t width;        /* columns per screen this frame */
    volatile uint32_t height;       /* rows per screen this frame */
    /* 1 while the game has touch auto-sampling running — the game saying it
     * wants the pen, from inside the process, which nothing outside one can
     * see. Advisory: only the layout reads it, so ignoring it just means a
     * viewer with a fixed layout. */
    volatile uint32_t touch_wanted;
    uint32_t pix[2][PLATREVAMP_VIEW_FRAME_WORDS]; /* 0x00RRGGBB, rows packed at
                                                * `width`, [0]=A, [1]=B */

    /* Input channel: the viewer writes, the game samples at each frame
     * boundary. `in_seq` bumps on every change, and 0 means no viewer has ever
     * spoken — which is what keeps a scripted run scripted with no window up. */
    volatile uint32_t in_seq;
    volatile uint32_t in_keys;    /* PLATREVAMP_VIEW_KEY_* mask, positive */
    volatile uint32_t in_touch;   /* 1 = pen down */
    volatile uint32_t in_touch_x; /* 0..255, lower-screen pixels */
    volatile uint32_t in_touch_y; /* 0..191 */

    /* The window's shape, as the ratio of the area one screen is drawn into.
     * A ratio and not a width because the policy — what is too wide, how it
     * rounds — belongs to the side that renders. Zero in either word means no
     * viewer has said, which keeps a windowless run native. */
    volatile uint32_t in_aspect_n;
    volatile uint32_t in_aspect_d;

    /* Who is watching, and whether they are still there. The game has no window
     * of its own, so closing ours ends the session; a game process that kept
     * running would be one nobody can see and nobody thinks is there. Two
     * fields because there are two ways a window goes away: `in_quit` is the
     * viewer saying so on its way out, and `in_viewer_pid` covers every other
     * way — a crash, a kill — because a pid can be asked whether it still
     * lives. Zero in either means nothing: a headless run has no viewer and
     * must not be ended by one. */
    volatile uint32_t in_viewer_pid;
    volatile uint32_t in_quit;

    /* Fast-forward, held. Nothing in this client writes it any more: the world
     * is the server's and a client that ran its own frames faster only drew a
     * session going at the usual speed. The word stays because the engine's own
     * pc_view.h still declares it here and channel_drift.c compares the two
     * structs field by field; it reads zero for the life of a run. */
    volatile uint32_t in_turbo;

    /* The ring above. Both fields are the publisher's; a reader's tail is its
     * own. `audio_rate` is 0 until the game has published once, which is how a
     * viewer learns whether this game process makes sound at all; after that
     * it is the mixer's rate -- PLATREVAMP_VIEW_AUDIO_RATE, the console's, unless
     * the game's PC_AUDIO_RATE asked for a finer one -- and a reader opens its
     * device at what is written here, never at the constant. */
    volatile uint32_t audio_rate;
    volatile uint32_t audio_head;                  /* stereo frames written */
    uint32_t audio[PLATREVAMP_VIEW_AUDIO_FRAMES];     /* left in the low half  */

    /* THE 3D LAYER ON THE GPU. When `hd3d_mode` is 1 the picture in pix[] is
     * the native composite at width x height with the 3D layer absent, and
     * a presenter in the game's own process combines it with the texture the
     * engine kept (the slot, the grid it holds, and what the 2D engine
     * recorded for the blend unit: the two layers under the 3D per native
     * pixel, a status byte per pixel four to a word, the four blend
     * registers per line and BG0's horizontal scroll per line, which the
     * presenter applies when it samples the texture; `hd3d_mb` is engine A's
     * master brightness). A viewer in another process never sees mode 1.
     * Appended after the ring so every offset above is what 1007 had. */
    volatile uint32_t hd3d_mode;
    volatile uint32_t hd3d_slot;
    volatile uint32_t hd3d_w;
    volatile uint32_t hd3d_h;
    volatile uint32_t hd3d_serial;
    volatile uint32_t hd3d_mb;
    uint32_t hd3d_u1[PLATREVAMP_VIEW_H * PLATREVAMP_VIEW_W];
    uint32_t hd3d_u2[PLATREVAMP_VIEW_H * PLATREVAMP_VIEW_W];
    uint32_t hd3d_st[PLATREVAMP_VIEW_H * PLATREVAMP_VIEW_W / 4];
    uint32_t hd3d_bl[PLATREVAMP_VIEW_H * 4];
    uint32_t hd3d_ofs[PLATREVAMP_VIEW_H];

    /* THE KEYBOARD AND MOUSE PAST THE PAD. `out_fps` is the game's
     * (PLATREVAMP_VIEW_FPS_*); the rest the window's, written every frame while
     * the game asks: the levels (PLATREVAMP_VIEW_FK_*), and the pointer's
     * relative motion and the wheel as running totals, so a sample the game
     * misses is late rather than lost. Appended after the kept-3D block so
     * every offset above is page 1008's. */
    volatile uint32_t out_fps;
    volatile uint32_t in_fps_keys;
    volatile int32_t in_fps_dx;
    volatile int32_t in_fps_dy;
    volatile int32_t in_fps_wheel;
};

/*
 * Take up to `frames` stereo frames out of the ring as interleaved 16-bit
 * left/right, returning how many it got; the caller pads with silence, because
 * an audio callback must always fill its buffer. `*dropped` counts frames lost
 * to falling a full ring behind — the reader's own bookkeeping, since the
 * publisher never inspects a tail.
 */
static inline unsigned platrevamp_view_audio_read(const struct platrevamp_view_shm *v,
    uint32_t *tailp, int16_t *dst, unsigned frames, uint32_t *dropped)
{
    uint32_t head, tail, avail;
    unsigned n = 0;

    if (dropped) *dropped = 0;
    if (v == 0 || dst == 0 || tailp == 0) return 0;
    if (v->magic != PLATREVAMP_VIEW_MAGIC || v->version != PLATREVAMP_VIEW_VERSION)
        return 0;

    head = __atomic_load_n(&v->audio_head, __ATOMIC_ACQUIRE);
    tail = *tailp;

    /* Unsigned subtraction, so this stays right across the 2^32 wrap. */
    avail = head - tail;
    if (avail > PLATREVAMP_VIEW_AUDIO_FRAMES) {
        uint32_t lost = avail - PLATREVAMP_VIEW_AUDIO_FRAMES;
        if (dropped) *dropped = lost;
        tail += lost;
        avail = PLATREVAMP_VIEW_AUDIO_FRAMES;
    }

    while (n < frames && avail > 0) {
        uint32_t s = v->audio[tail % PLATREVAMP_VIEW_AUDIO_FRAMES];
        dst[n * 2 + 0] = (int16_t)(uint16_t)(s & 0xFFFFu);
        dst[n * 2 + 1] = (int16_t)(uint16_t)(s >> 16);
        tail++;
        avail--;
        n++;
    }

    *tailp = tail;
    return n;
}

/*
 * The width a window of n x d pixels asks for: the columns that fill that shape
 * at 192 rows, never narrower than the DS and never wider than the cap, and
 * always even so the two margins come out the same size.
 */
static inline int platrevamp_view_aspect_width(unsigned n, unsigned d)
{
    unsigned w;

    if (n == 0 || d == 0) return PLATREVAMP_VIEW_W;
    w = (PLATREVAMP_VIEW_H * n + d / 2) / d;
    if (w < PLATREVAMP_VIEW_W) w = PLATREVAMP_VIEW_W;
    if (w > PLATREVAMP_VIEW_WIDE_MAX) w = PLATREVAMP_VIEW_WIDE_MAX;
    return (int)(w & ~1u);
}

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_VIEW_CHANNEL_H */
