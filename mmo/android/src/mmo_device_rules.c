/* mmo_device_rules.c -- the defaults a device earns, as arithmetic.
 *
 * Every rule here replaces a constant that was measured on one device and
 * then shipped to every device. The measurement each rule stands on is
 * named beside it; a rule with no measurement behind it keeps the constant
 * it replaced as its answer for the unknown case, so a device that tells the
 * probe nothing gets exactly what it got before this file existed.
 *
 * Pure C, no platform headers: tests/device_test.c holds the table of known
 * devices to these answers on the desktop. */
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "mmo_device_rules.h"

static int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

/* strcasestr, spelled out: glibc hides it behind _GNU_SOURCE and the suite
 * compiles without that. */
static int has_word(const char *hay, const char *needle)
{
    size_t n = strlen(needle);
    const char *p;

    for (p = hay; *p != '\0'; p++) {
        size_t i;

        for (i = 0; i < n; i++) {
            if (p[i] == '\0'
                || tolower((unsigned char)p[i])
                       != tolower((unsigned char)needle[i])) {
                break;
            }
        }
        if (i == n) {
            return 1;
        }
    }
    return 0;
}

int mmo_device_gl_is_soft(const char *renderer)
{
    /* The names software rasterisers give themselves: SwiftShader is the
     * emulator's default and Android's own fallback, llvmpipe and softpipe
     * are Mesa's, and "Software" is what a few vendors' fallback strings say.
     * The emulator wraps the name it forwards in "Android Emulator OpenGL ES
     * Translator (...)", so the match is a substring, not a prefix.
     *
     * The last two are Windows', and they are here rather than in a second
     * list beside the desktop's own rules (launcher/host_rules.c, the other
     * caller) because two lists of the same names are two lists to keep in
     * step: "GDI Generic" is what opengl32 answers with no driver at all, and
     * "Basic Render" catches the Microsoft Basic Render Driver, which is what
     * a machine with no display driver and a remote desktop both get. */
    static const char *const soft[] = {
        "SwiftShader", "llvmpipe", "softpipe", "Software", "GDI Generic",
        "Basic Render", NULL
    };
    int i;

    if (renderer == NULL) {
        return 0;
    }
    for (i = 0; soft[i] != NULL; i++) {
        if (has_word(renderer, soft[i])) {
            return 1;
        }
    }
    return 0;
}

int mmo_device_big_cores(const int *max_khz, int n)
{
    int top = 0, big = 0, i;

    for (i = 0; i < n; i++) {
        if (max_khz[i] > top) {
            top = max_khz[i];
        }
    }
    /* Below 100 MHz is not a ceiling anybody's core has: the emulator's
     * kernel answers "2" for every one of its vCPUs, which would have made
     * them all big of one another. Unknown, the same as unreadable. */
    if (top < 100000) {
        return 0;
    }
    /* Within 80% of the fastest. The RG556's 2.3 GHz A76s sit at 85% of its
     * one 2.7 GHz core and are big. A phone with two A76s over six A55s
     * answers two, which is what its worker pool should be sized to.
     *
     * A CEILING IS NOT A CLASS, and this rule is the fallback for a kernel
     * that publishes nothing better. The RG556's own A55s were written up
     * here as 1.8 GHz and 67%; the device reports 2,184,000 kHz for them,
     * which is 80.8% of its 2.7 GHz core, so this counted all eight big and
     * the app ran six workers on a device measured to want four
     * (2026-09-10). cpu_capacity, below, is what the kernel's own scheduler
     * sizes those cores by, and it is asked first. */
    for (i = 0; i < n; i++) {
        if (max_khz[i] * 5 >= top * 4) {
            big++;
        }
    }
    return big;
}

int mmo_device_big_cores_by_capacity(const int *capacity, int n)
{
    int top = 0, big = 0, i;

    for (i = 0; i < n; i++) {
        if (capacity[i] > top) {
            top = capacity[i];
        }
    }
    if (top <= 0) {
        return 0;
    }
    /* Half the top core's capacity or more. The kernel's number is
     * throughput at the core's ceiling, normalised to 1024 for the fastest,
     * so an A55 beside an A76 reads about a third of it whatever clock the
     * vendor gave it (the RG556: 336 against 869 and 1024) and a mid core
     * beside a prime reads three quarters. A core whose capacity cannot be
     * read is a zero and counts as small. */
    for (i = 0; i < n; i++) {
        if (capacity[i] > 0 && capacity[i] * 2 >= top) {
            big++;
        }
    }
    return big;
}

void mmo_device_decide(const struct mmo_device_facts *f,
                       struct mmo_device_defaults *d)
{
    int short_px, cpu_cap, n = 0;
    char part[3][64];

    memset(d, 0, sizeof *d);

    /* ---------------------------------------------------- render threads
     *
     * THE POOL IS SIZED TO THE BIG CORES, AND NEVER TO THE WHOLE MACHINE.
     * Two measurements, both on the RG556 (worker-pool-must-not-take-every-
     * core, 2026-08-26; android-hd3d-envelope, 2026-09-08): a pool of eight
     * on eight cores left nothing for the surface thread, the AAudio callback
     * and the driver and ran the game at 52 fps with 33,000 padded audio
     * frames; and six, the engine's own cpus-minus-two, matched four on the
     * mean while landing two workers on the little cores and doubling the
     * worst frame, 22 ms to 50. Four -- the count of its big cores -- was the
     * answer, and it is the answer this rule reaches from the topology rather
     * than from the constant. A device whose topology cannot be read gets
     * cpus-minus-two capped at the proven four. */
    if (f->cpus <= 0) {
        d->threads = 4;
        snprintf(part[0], sizeof part[0], "threads 4 (cores unknown)");
    } else if (f->big_cpus > 0) {
        d->threads = clampi(f->big_cpus, 1, 8);
        if (d->threads > f->cpus - 2) {
            d->threads = clampi(f->cpus - 2, 1, 8);
        }
        snprintf(part[0], sizeof part[0], "threads %d (%d big of %d cores)",
                 d->threads, f->big_cpus, f->cpus);
    } else {
        d->threads = clampi(f->cpus - 2, 1, 4);
        snprintf(part[0], sizeof part[0],
                 "threads %d (%d cores, topology unknown)", d->threads,
                 f->cpus);
    }

    /* ---------------------------------------------------------------- hd3d
     *
     * NEVER SHARPER THAN THE GLASS. The 3D layer at hd3d n is 192n rows and
     * the fill layout fits the world to the panel's height, so a panel with
     * fewer rows than that pays the raster and shows none of it: a 720-row
     * phone can display three, a 1080-row one five. That is the ceiling.
     *
     * Under it, the workers decide. HD (3) holds 60 on the RG556's four
     * workers across a 48,993-present replay of real play (android-hd3d-
     * envelope), and the scene that cannot -- the title demo -- is what the
     * engine's own dynamic step-down (PC_HD3D_DYNAMIC) exists for. The
     * raster is banded across the pool, so fewer workers than four keeps
     * SD (2); so does a software GL, which pays for every upload on the same
     * cores the raster wants. ULTRA (4) is never a default: it is a row on
     * the face for a player who has measured their own device. */
    short_px = f->width_px < f->height_px ? f->width_px : f->height_px;
    d->glass = short_px > 0 ? clampi(short_px / 192, 2, 4) : 2;
    if (f->soft_gl) {
        cpu_cap = 2;
    } else if (f->cpus <= 0) {
        cpu_cap = 2;
    } else {
        cpu_cap = d->threads >= 4 ? 3 : 2;
    }
    d->hd3d = d->glass < cpu_cap ? d->glass : cpu_cap;
    /* And what the device has actually held, when a session has said. The
     * cap never raises the rule's answer; it only takes back a level the
     * evidence says this device could not keep. */
    if (f->cal_cap >= 2 && f->cal_cap < d->hd3d) {
        d->hd3d = f->cal_cap;
    }
    snprintf(part[1], sizeof part[1], "hd3d %d (glass %d, workers %d%s%s)",
             d->hd3d, d->glass, cpu_cap, f->soft_gl ? ", software gl" : "",
             f->cal_cap >= 2 && f->cal_cap < cpu_cap && f->cal_cap < d->glass
                 ? ", measured cap" : "");

    /* ------------------------------------------------------------ ui scale
     *
     * The window's UI is laid out in points and the shim multiplies them by
     * this, so it is the one number that decides whether a label is legible
     * or a thumbnail. 2 was "the 403 dpi answer" on the RG556's 1080-row
     * panel, and round(dpi / 180) reaches it -- and reaches 1 on a 160 dpi
     * tablet, 3 on a 480 dpi phone. Then the rows: a scale that leaves the
     * window under 320 logical rows is stepped back down, because the fill
     * layout and the front door both need room to put a panel beside the
     * world, and a 720-row phone at 3 would have 240. */
    if (f->density_dpi <= 0) {
        d->ui_scale = 2;
        snprintf(part[2], sizeof part[2], "ui 2 (density unknown)");
    } else {
        d->ui_scale = clampi((f->density_dpi + 90) / 180, 1, 4);
        while (d->ui_scale > 1 && short_px > 0
               && short_px / d->ui_scale < 320) {
            d->ui_scale--;
        }
        snprintf(part[2], sizeof part[2], "ui %d (%d dpi, %d rows)",
                 d->ui_scale, f->density_dpi,
                 short_px > 0 ? short_px / d->ui_scale : 0);
    }

    n = snprintf(d->why, sizeof d->why, "%s, %s, %s", part[0], part[1],
                 part[2]);
    (void)n;
}

/*
 * ---------------------------------------------------------- calibration
 *
 * A session is evidence only when it is long enough to be one: a minute of
 * paced frames past the boot. Under that, nothing is recorded, so a player
 * who opens the app and closes it teaches it nothing.
 *
 * BAD is three per cent late or two per cent of pictures skipped or the 3D
 * layer stepping down more than once a minute: the rate the RG556's title
 * demo showed at HD before the step-down existed was 14 per cent late, and
 * real play at HD was 0.06 per cent, so three sits well between the scene
 * that cannot and the play that can. A bad session takes the cap one below
 * the level it ran at, never below SD.
 *
 * CLEAN is under half a per cent late, under a fifth of a per cent skipped
 * and no step-downs at all. Two clean sessions in a row at a capped level
 * earn one level back, up to the rules' own answer -- two rather than one
 * because android-hd3d-envelope measured run-to-run variance at half a
 * point on the same scene, and a single good session is inside that. An
 * ordinary session, neither bad nor clean, resets the count: only
 * consecutive evidence raises.
 *
 * The level a bad session ran at need not be the cap: a player who forced
 * ULTRA and watched it drop pictures has measured ULTRA, and the cap says
 * so for AUTO; the explicit row is theirs and stays.
 */
enum mmo_cal_verdict mmo_device_calibrate(struct mmo_calibration *c,
                                          int level, int ran, unsigned paced,
                                          unsigned late, unsigned skipped,
                                          unsigned drops, unsigned seconds,
                                          int rule)
{
    unsigned long late_ppt, skip_ppt;
    int bad, clean;

    if (seconds < 60 || paced < 1800 || level < 2) {
        return MMO_CAL_TOO_SHORT;
    }
    late_ppt = (unsigned long)late * 1000 / paced;
    skip_ppt = (unsigned long)skipped * 1000 / paced;
    bad = late_ppt >= 30 || skip_ppt >= 20 || drops * 60 > seconds;
    clean = late_ppt < 5 && skip_ppt < 2 && drops == 0;

    c->level = level;
    c->ran = ran >= 1 && ran <= level ? ran : level;
    c->seconds = seconds;
    c->paced = paced;
    c->late = late;
    c->skipped = skipped;
    c->drops = drops;

    if (bad) {
        int down = level - 1 < 2 ? 2 : level - 1;

        if (c->cap == 0 || down < c->cap) {
            c->cap = down;
        }
        c->good_runs = 0;
        return MMO_CAL_BAD;
    }
    if (clean && c->cap >= 2 && level >= c->cap && c->cap < rule) {
        c->good_runs++;
        if (c->good_runs >= 2) {
            c->cap++;
            c->good_runs = 0;
            return MMO_CAL_RAISED;
        }
        return MMO_CAL_CLEAN;
    }
    c->good_runs = 0;
    return clean ? MMO_CAL_CLEAN : MMO_CAL_HELD;
}
