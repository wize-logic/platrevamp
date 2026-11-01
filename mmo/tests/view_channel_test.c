/* view_channel_test.c — the frame channel's layout, from the game's side of it.
 *
 * The page in view_channel.h is written by a 32-bit process and read by a
 * 64-bit one, which only works because every field in it is a uint32_t and the
 * layout therefore cannot depend on the ABI. That is an assumption the whole
 * two-process design rests on and nothing else in this suite would notice it
 * breaking: a `long` or a pointer added to the page would compile clean on both
 * sides and put every later field four bytes apart.
 *
 * So the offsets below are the ones a NATIVE 64-BIT compile of the game's own
 * pc_view.h reports (`make viewcheck` prints them), asserted here from the
 * -m32 build. Two different compilations of two different headers agreeing is a
 * real comparison; the same header round-tripping against itself would not be.
 *
 * The ring-reader expectations come from the same place — they are what the
 * game's own implementation returns for those heads, not arithmetic done here —
 * so this suite still says something when the engine checkout is absent and
 * viewcheck skips. */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "platform.h"
#include "view_channel.h"
#include "vsync_channel.h"

static int failures;

#define CHECK(cond, msg)                                                        \
    do {                                                                        \
        if (cond) {                                                             \
            printf("  ok   %s\n", msg);                                         \
        } else {                                                                \
            printf("  FAIL %s\n", msg);                                         \
            failures++;                                                         \
        }                                                                       \
    } while (0)

#define OFF(f) offsetof(struct platrevamp_view_shm, f)

static void test_layout_is_abi_invariant(void)
{
    CHECK(sizeof(struct platrevamp_view_shm) == 17387396u, "page is 17387396 bytes");

    CHECK(OFF(magic) == 0 && OFF(version) == 4 && OFF(publisher) == 8,
        "header words sit at 0, 4, 8");
    CHECK(OFF(seq) == 12 && OFF(frame_lo) == 16 && OFF(frame_hi) == 20,
        "seqlock and frame counter follow at 12");
    CHECK(OFF(upper_engine) == 24 && OFF(width) == 28 && OFF(height) == 32
            && OFF(touch_wanted) == 36,
        "frame shape words end at 36");
    CHECK(OFF(pix) == 40, "pixels start at 40");

    /* The input words start where the pixels end: 40 + two screens of the
     * widest frame at the highest internal resolution. */
    CHECK(OFF(in_seq) == 16810024, "input channel starts at 16810024");
    CHECK(OFF(in_keys) == 16810028 && OFF(in_touch) == 16810032
            && OFF(in_touch_x) == 16810036 && OFF(in_touch_y) == 16810040,
        "keys and pen follow the input sequence");
    CHECK(OFF(in_aspect_n) == 16810044 && OFF(in_aspect_d) == 16810048,
        "the window's shape is a ratio at 16810044");
    CHECK(OFF(in_viewer_pid) == 16810052 && OFF(in_quit) == 16810056,
        "who is watching, and whether they left");
    CHECK(OFF(in_turbo) == 16810060,
        "the retired speed word still closes the input, so the page keeps its shape");
    CHECK(OFF(audio_rate) == 16810064 && OFF(audio_head) == 16810068
            && OFF(audio) == 16810072,
        "the audio ring follows the input at 16810072");
    CHECK(OFF(out_fps) == 17387376 && OFF(in_fps_keys) == 17387380
            && OFF(in_fps_dx) == 17387384 && OFF(in_fps_dy) == 17387388
            && OFF(in_fps_wheel) == 17387392,
        "the keyboard-and-mouse block closes the page at 17387376");
}

static void test_pinned_constants(void)
{
    CHECK(PLATREVAMP_VIEW_MAGIC == 0x50504C56u, "magic is 'PPLV'");
    CHECK(PLATREVAMP_VIEW_VERSION == 1009u,
        "channel version is pinned at 1009: engine page 7, wider arrays, the kept-3D block, the keyboard and mouse");
    CHECK(PLATREVAMP_VIEW_FRAME_WORDS == 2101248u,
        "a screen is the widest frame at the highest internal resolution");
    CHECK(PLATREVAMP_VIEW_AUDIO_RATE == 32728u,
        "the ring runs at the guest's own rate, not a round 32768");
}

static void test_aspect_width(void)
{
    /* Never narrower than the DS, never wider than the cap, always even, and
     * "no viewer has said" is native rather than degenerate. */
    CHECK(platrevamp_view_aspect_width(0, 0) == PLATREVAMP_VIEW_W,
        "an unstated window shape is native width");
    CHECK(platrevamp_view_aspect_width(16, 0) == PLATREVAMP_VIEW_W,
        "a zero denominator is native width, not a divide");
    CHECK(platrevamp_view_aspect_width(4, 3) == 256, "4:3 is the DS's own width");
    CHECK(platrevamp_view_aspect_width(1, 2) == 256,
        "a window taller than it is wide never goes below native");
    CHECK(platrevamp_view_aspect_width(16, 9) == 340, "16:9 asks for 340 columns");
    CHECK(platrevamp_view_aspect_width(1920, 1080) == 340,
        "the same shape in pixels asks for the same columns");
    CHECK(platrevamp_view_aspect_width(21, 9) == 448,
        "21:9 asks for 448 columns instead of stopping at 16:9");
    CHECK(platrevamp_view_aspect_width(40, 9) == 684,
        "wider than the cap is the cap");
    CHECK((platrevamp_view_aspect_width(1000, 291) & 1) == 0,
        "the width is even, so the two margins match");
}

static void test_audio_ring(void)
{
    static struct platrevamp_view_shm page;
    int16_t dst[256];
    uint32_t tail, dropped;
    unsigned n, i;

    page.magic = PLATREVAMP_VIEW_MAGIC;
    page.version = PLATREVAMP_VIEW_VERSION;
    for (i = 0; i < PLATREVAMP_VIEW_AUDIO_FRAMES; i++)
        page.audio[i] = (i * 2654435761u) ^ 0x5bd1e995u;

    /* Nothing published yet: a reader takes nothing and asks for silence. */
    page.audio_head = 0;
    tail = 0;
    dropped = 99;
    n = platrevamp_view_audio_read(&page, &tail, dst, 128, &dropped);
    CHECK(n == 0 && tail == 0 && dropped == 0,
        "an empty ring yields nothing and drops nothing");

    /* Fewer frames than asked for: take what is there, leave the tail on it. */
    page.audio_head = 7;
    tail = 0;
    n = platrevamp_view_audio_read(&page, &tail, dst, 128, &dropped);
    CHECK(n == 7 && tail == 7 && dropped == 0,
        "a partly filled ring yields exactly what was published");
    CHECK(dst[0] == (int16_t)(uint16_t)(page.audio[0] & 0xFFFFu)
            && dst[1] == (int16_t)(uint16_t)(page.audio[0] >> 16),
        "left is the low half of the word, right the high");

    /* A reader that fell a full ring behind skips itself forward rather than
     * replaying a ring's worth of stale sound. */
    page.audio_head = PLATREVAMP_VIEW_AUDIO_FRAMES + 11;
    tail = 0;
    n = platrevamp_view_audio_read(&page, &tail, dst, 128, &dropped);
    CHECK(n == 128 && tail == 139 && dropped == 11,
        "falling behind drops the overrun and resumes at the ring's start");

    /* The head is a running count and wraps at 2^32; the subtraction that finds
     * how much is available has to stay unsigned across that. */
    page.audio_head = 4;
    tail = 0xFFFFFFFCu;
    dropped = 99;
    n = platrevamp_view_audio_read(&page, &tail, dst, 128, &dropped);
    CHECK(n == 8 && tail == 4 && dropped == 0,
        "a head that has wrapped past 2^32 is still eight frames ahead");

    /* A page whose version is not ours is not one we can read: the pixels would
     * be wrong too, and silence is the honest answer for the sound. */
    page.version = PLATREVAMP_VIEW_VERSION + 1;
    page.audio_head = 64;
    tail = 0;
    n = platrevamp_view_audio_read(&page, &tail, dst, 128, &dropped);
    CHECK(n == 0 && tail == 0, "a foreign version yields no audio at all");
}

/*
 * The page, through the platform seam, BOTH WAYS.
 *
 * The desktop runs three programs meeting in a POSIX shared page. An Android
 * app is one process: no /dev/shm, one ABI, and the window is a surface the
 * framework hands this program rather than another program's. So the page
 * becomes a plain allocation inside one address space -- and the only thing
 * that makes that safe is that it behaves the same, which is what this asserts
 * by running the identical sequence under both settings.
 *
 * The two lives of a page are the part worth spelling out. A name and a
 * mapping are separate: unlink takes the name down and every handle already on
 * it stays valid and readable. That is how the window tells "the session
 * ended" from "the game died" -- the first unlinks, the second just stops
 * moving -- and a one-process page that freed the memory with the name would
 * turn every clean shutdown into a read of freed memory.
 */
static void page_semantics(const char *how)
{
    char msg[160], name[64];
    mmo_shm pub = MMO_SHM_INIT, sub = MMO_SHM_INIT;
    unsigned char *p, *q;

    snprintf(name, sizeof name, "platrevamp-test-%u-page", mmo_plat_pid());
    mmo_shm_unlink(name);   /* a previous run that died hard */

#define PCHECK(cond, what)                                                     \
    do {                                                                       \
        snprintf(msg, sizeof msg, "%s: %s", how, what);                        \
        CHECK(cond, msg);                                                      \
    } while (0)

    PCHECK(!mmo_shm_exists(name), "no page of this name before one is made");
    PCHECK(mmo_shm_create(&pub, name, 4096) == 0, "a page is published");
    PCHECK(mmo_shm_exists(name), "and is findable by name");
    PCHECK(mmo_shm_size_matches(&pub, 4096), "at the size it was asked for");

    PCHECK(mmo_shm_attach(&sub, name, 4096, 0) == 0, "a reader attaches");
    p = pub.addr;
    q = sub.addr;
    PCHECK(p != NULL && q != NULL, "and both ends have a mapping");
    if (p != NULL && q != NULL) {
        memset(p, 0, 4096);
        p[0] = 0xA5;
        p[4095] = 0x5A;
        PCHECK(q[0] == 0xA5 && q[4095] == 0x5A,
               "what the publisher writes is what the reader reads");
    }

    PCHECK(!mmo_shm_orphaned(&sub), "the reader is not orphaned while the name stands");
    mmo_shm_unlink(name);
    PCHECK(!mmo_shm_exists(name), "unlink takes the name down");
    PCHECK(mmo_shm_orphaned(&sub), "and the reader is told, which is how a clean end reads");
    if (q != NULL)
        PCHECK(q[0] == 0xA5 && q[4095] == 0x5A,
               "while the mapping it already has stays valid");

    mmo_shm_close(&sub);
    mmo_shm_close(&pub);
    PCHECK(sub.addr == NULL && pub.addr == NULL, "closing twice over is safe");
    mmo_shm_close(&sub);
    mmo_shm_close(&pub);

    /* Nothing left behind: the same name is free for the next session, which
     * is what a leaked row or a leaked object would break on the second run. */
    PCHECK(mmo_shm_create(&pub, name, 4096) == 0, "and the name is free again");
    mmo_shm_unlink(name);
    mmo_shm_close(&pub);

#undef PCHECK
}

static void test_page_both_ways(void)
{
    mmo_shm_one_process(0);
    page_semantics("three processes");
    mmo_shm_one_process(1);
    page_semantics("one process");
    /* Back to the environment's answer, so nothing after this suite inherits
     * a setting this suite chose. */
    mmo_shm_one_process(-1);
    CHECK(mmo_shm_is_one_process() == 0,
          "and the default is still the three-process page");
}

/* ------------------------------------------------------------------ */
/* The window's refreshes, on their own page                            */
/* ------------------------------------------------------------------ */

/*
 * WHICH DISPLAYS THE GUEST MAY BE PACED AGAINST, which is the one thing in
 * that path that fails silently and expensively. Locking to a display means
 * running the guest at the display's rate: the mixer makes its samples per
 * guest cycle, so a guest run twenty per cent fast is a game AND a soundtrack
 * run twenty per cent fast, with nothing in the logs to say so. The band is
 * documented in mmo/src/platform.c and this is the table that holds it.
 *
 * Driven through the real page rather than around it, so the same case covers
 * the transport: publish as the window does, write a refresh into the page as
 * a mark would, and ask the pacer's own entry point what it makes of it.
 */
static void vsync_write(struct platrevamp_vsync_shm *v, long long period_ns)
{
    long long now = mmo_plat_mono_ns();

    v->seq++;                       /* odd: a writer is inside */
    v->last_lo = (uint32_t)((unsigned long long)now & 0xFFFFFFFFu);
    v->last_hi = (uint32_t)((unsigned long long)now >> 32);
    v->period_ns = (uint32_t)period_ns;
    v->marks = 120u;
    v->seq++;                       /* even: readable again */
}

static void test_vsync_lock_band(void)
{
    static const struct { long long period; int locked; long long out; }
    row[] = {
        /* the 60 Hz family, which is every display this can be run on */
        { 16666667LL, 1, 16666667LL },  /*  60.000 Hz, one refresh a frame */
        { 16683350LL, 1, 16683350LL },  /*  59.940 Hz, the same            */
        {  8333333LL, 1, 16666666LL },  /* 120.000 Hz, two                 */
        {  4166667LL, 1, 16666668LL },  /* 240.000 Hz, four                */
        /* and the rates that would run the guest fast or slow */
        { 13333333LL, 0, 0LL },         /*  75 Hz, a quarter fast          */
        {  6944444LL, 0, 0LL },         /* 144 Hz, a fifth either way      */
        {  6060606LL, 0, 0LL },         /* 165 Hz                          */
        { 14830000LL, 0, 0LL },         /*  67.43 Hz, a WSLg desktop       */
    };
    char name[128];
    mmo_shm page = MMO_SHM_INIT;
    struct platrevamp_vsync_shm *v;
    unsigned i;

    snprintf(name, sizeof name, "omvsynctest-%u", (unsigned)mmo_plat_pid());
    /* The window's end. */
    setenv("PC_VIEW", name, 1);
    mmo_plat_vsync_publish(name);
    /* A writable view of the same page, standing in for the marking thread:
     * publish keeps its own pointer inside platform.c and this suite is not
     * the presenter. */
    {
        char full[160];

        snprintf(full, sizeof full, "%s%s", name, PLATREVAMP_VSYNC_SUFFIX);
        if (mmo_shm_attach(&page, full, sizeof *v, 1) != 0) {
            CHECK(0, "the window's vsync page can be attached");
            unsetenv("PC_VIEW");
            return;
        }
    }
    v = (struct platrevamp_vsync_shm *)page.addr;
    CHECK(v->magic == PLATREVAMP_VSYNC_MAGIC
          && v->version == PLATREVAMP_VSYNC_VERSION,
          "the published page is stamped before anything reads it");

    for (i = 0; i < sizeof row / sizeof row[0]; i++) {
        long long when = 0, period = 0;
        int got;

        vsync_write(v, row[i].period);
        got = mmo_plat_vsync_next(&when, &period);
        if (row[i].locked) {
            char msg[96];

            snprintf(msg, sizeof msg, "%.2f Hz is a rate the guest can run at",
                     1e9 / (double)row[i].period);
            CHECK(got == 1, msg);
            snprintf(msg, sizeof msg, "...and one guest frame there is %lld ns",
                     row[i].out);
            CHECK(got == 1 && period == row[i].out, msg);
            snprintf(msg, sizeof msg, "...and the wake it names is still ahead");
            CHECK(got == 1 && when > mmo_plat_mono_ns() - (long long)row[i].out,
                  msg);
        } else {
            char msg[96];

            snprintf(msg, sizeof msg,
                     "%.2f Hz is refused, so the console's frame is kept",
                     1e9 / (double)row[i].period);
            CHECK(got == 0, msg);
        }
    }

    /* A page whose window has gone is not a clock. */
    v->period_ns = 0u;
    v->marks = 0u;
    {
        long long when = 0, period = 0;

        CHECK(mmo_plat_vsync_next(&when, &period) == 0,
              "a page with no refreshes on it is not paced against");
    }

    mmo_shm_close(&page);
    mmo_plat_vsync_unpublish();
    unsetenv("PC_VIEW");
}

int view_channel_tests_run(void)
{
    printf("view_channel:\n");
    failures = 0;
    test_layout_is_abi_invariant();
    test_pinned_constants();
    test_aspect_width();
    test_audio_ring();
    test_page_both_ways();
    test_vsync_lock_band();
    return failures;
}
