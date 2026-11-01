/* mmo_calibrate.c -- counting the engine's verdicts and keeping the answer.
 *
 * THE INSTRUMENT ALREADY EXISTS. With PC_TRACE_PACE the engine prints, every
 * 300 frames,
 *
 *   pc-pace: 59.8 fps over 5.02s (2 of 300 frames late, 0 pictures skipped)
 *
 * and the dynamic 3D step-down (the pc_view patch) prints
 *
 *   pc-pace: the 3D layer cannot hold this scene -- ...
 *
 * when it drops a scale. Both go through log_pump on their way to logcat, and
 * this file is handed every line there. Nothing in the engine changes; the
 * app turns PC_TRACE_PACE on for itself (mmo_android_main.c) so the lines
 * exist to be read.
 *
 * THE FIRST TWO BLOCKS ARE THE BOOT and are not counted: the title's fade
 * and the first loads miss frames on every device, and android/emu.sh
 * discards the same two.
 *
 * THE FILE is `calibration` beside launcher.cfg, one KEY VALUE a line, and a
 * session is folded into the file AS IT WAS LOADED, never into the file as
 * last written: the flush runs on pause, at the end, and once a minute (a
 * killed app has no end), and folding the same session twice would count it
 * twice.
 *
 * A HOT DEVICE IS NOT A SLOW ONE. A handheld that has been playing for an
 * hour in a warm room throttles its big cores, and the late frames that
 * follow are the temperature's, not the device's: counted, they would
 * teach the file a cap the same device holds once it is cool. So each block
 * asks the
 * platform how hot it is (AThermal_getCurrentThermalStatus, API 30, looked
 * up at run time -- the app's floor is 26), and a block finished at
 * MODERATE or above, or the one after it, is not counted. A device that
 * cannot say counts everything, as before. And a session that ran hot at
 * all does not lower the cap on its own: a bad verdict from it is a strike,
 * kept in the file, and only a second bad session in a row brings the cap
 * down -- the blocks it did count were the ones nearest the heat. */
#include <android/log.h>
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mmo_calibrate.h"
#include "platform.h"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "platrevamp", __VA_ARGS__)

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static struct mmo_calibration g_base;      /* the file as loaded */
static int g_loaded;
static int g_level;                        /* this session's hd3d */
static int g_rule;                         /* the rules' answer, for a raise */
static unsigned g_blocks;                  /* pc-pace blocks seen, boot included */
static unsigned g_paced, g_late, g_skipped, g_drops;
static double g_seconds;
static unsigned g_last_flush_block;
static int g_paused;                       /* the app is in the background */
static unsigned g_skip_blocks;             /* blocks to drop after a return */
/* The level the engine is drawing at right now -- its scaler says when it
 * moves -- and the seconds spent at each, so the session can say which one
 * it mostly ran at rather than only which one it asked for. */
static int g_run_level;
static double g_level_secs[5];
/* The heat: blocks not counted for it, whether the last block was hot (the
 * one after a hot one is dropped too, since it straddles the cool-down),
 * and the strike the file holds from a hot session's bad verdict. */
static unsigned g_hot_blocks;
static int g_was_hot;
static int g_hot_now;
static int g_base_strike;

/* ATHERMAL_STATUS_MODERATE (android/thermal.h). LIGHT is throttling too,
 * and is counted on purpose: the platform's own words for it are "UX is not
 * impacted", and a device that sits at LIGHT all session would otherwise
 * never be measured at all. Not measured on a device yet; the status each
 * block saw is logged when it changes, so the line can move on evidence. */
#define CAL_HOT_STATUS 2

/* How hot the device is, or -1 when it cannot say: before API 30, a
 * service that answers with an error, a manager that will not come up.
 * Looked up once; called on the log pump's thread only, once a block. */
static void *(*p_thermal_acquire)(void);
static int (*p_thermal_status)(void *);
static void *g_thermal;
static pthread_once_t g_thermal_once = PTHREAD_ONCE_INIT;

static void thermal_up(void)
{
    void *lib = dlopen("libandroid.so", RTLD_NOW);

    if (lib == NULL) {
        return;
    }
    p_thermal_acquire = (void *(*)(void))dlsym(lib, "AThermal_acquireManager");
    p_thermal_status = (int (*)(void *))dlsym(lib,
                                             "AThermal_getCurrentThermalStatus");
    if (p_thermal_acquire != NULL && p_thermal_status != NULL) {
        g_thermal = p_thermal_acquire();
    }
    LOGI("calibration: thermal status %s",
         g_thermal != NULL ? "readable -- hot blocks are not counted"
                           : "not offered here -- every block counts");
}

static int thermal_status(void)
{
    pthread_once(&g_thermal_once, thermal_up);
    if (g_thermal == NULL) {
        return -1;
    }
    return p_thermal_status(g_thermal);
}

static void cal_path(char *out, size_t cap)
{
    char base[512];

    out[0] = '\0';
    if (mmo_plat_config_home(base, sizeof base) != 0) {
        return;
    }
    snprintf(out, cap, "%s%splatrevamp", base, mmo_plat_sep());
    mmo_plat_mkdir(out);
    snprintf(out, cap, "%s%splatrevamp%scalibration", base, mmo_plat_sep(),
             mmo_plat_sep());
}

void mmo_calibrate_load(void)
{
    char path[560], line[128];
    FILE *f;

    pthread_mutex_lock(&g_lock);
    if (g_loaded) {
        pthread_mutex_unlock(&g_lock);
        return;
    }
    g_loaded = 1;
    memset(&g_base, 0, sizeof g_base);
    cal_path(path, sizeof path);
    f = path[0] != '\0' ? fopen(path, "r") : NULL;
    if (f != NULL) {
        int has_ran = 0;

        while (fgets(line, sizeof line, f) != NULL) {
            char key[32];
            long v;

            if (sscanf(line, "%31s %ld", key, &v) != 2) {
                continue;
            }
            if (strcmp(key, "cap") == 0) g_base.cap = (int)v;
            else if (strcmp(key, "good") == 0) g_base.good_runs = (int)v;
            else if (strcmp(key, "level") == 0) g_base.level = (int)v;
            else if (strcmp(key, "ran") == 0) { g_base.ran = (int)v; has_ran = 1; }
            else if (strcmp(key, "seconds") == 0) g_base.seconds = (unsigned)v;
            else if (strcmp(key, "paced") == 0) g_base.paced = (unsigned)v;
            else if (strcmp(key, "late") == 0) g_base.late = (unsigned)v;
            else if (strcmp(key, "skipped") == 0) g_base.skipped = (unsigned)v;
            else if (strcmp(key, "drops") == 0) g_base.drops = (unsigned)v;
            else if (strcmp(key, "strike") == 0) g_base_strike = v != 0;
        }
        fclose(f);
        /* A file with no `ran` line was written by the store that counted
         * background sessions -- the owner's device learned "cap 2" from
         * 28 minutes on the little cores with the screen off -- so its cap
         * is not evidence. Start over rather than carry it. */
        if (!has_ran) {
            LOGI("calibration: %s predates the pause rule -- starting over",
                 path);
            memset(&g_base, 0, sizeof g_base);
            g_base_strike = 0;
        }
        if (g_base.cap < 2 || g_base.cap > 4) {
            g_base.cap = 0;
        }
        LOGI("calibration: %s -- cap %d, last session hd3d %d (ran at %d)"
             " for %u s (%u of %u late, %u skipped, %u step-downs)%s",
             path, g_base.cap, g_base.level, g_base.ran, g_base.seconds,
             g_base.late, g_base.paced, g_base.skipped, g_base.drops,
             g_base_strike ? ", a strike from a hot session" : "");
    } else {
        LOGI("calibration: none yet%s%s", path[0] ? " at " : "", path);
    }
    pthread_mutex_unlock(&g_lock);
}

int mmo_calibrate_cap(void)
{
    int cap;

    mmo_calibrate_load();
    pthread_mutex_lock(&g_lock);
    cap = g_base.cap;
    pthread_mutex_unlock(&g_lock);
    return cap;
}

void mmo_calibrate_session_level(int hd3d)
{
    struct mmo_device_defaults d;
    struct mmo_device_facts f;

    /* The rules' answer with no cap applied is the ceiling a raise may
     * reach; the facts are the device's, the cap left out on purpose. */
    f = *mmo_device_facts_for_rules();
    f.cal_cap = 0;
    mmo_device_decide(&f, &d);
    pthread_mutex_lock(&g_lock);
    g_level = hd3d;
    g_run_level = hd3d;
    g_rule = d.hd3d;
    pthread_mutex_unlock(&g_lock);
}

void mmo_calibrate_pause(int on)
{
    pthread_mutex_lock(&g_lock);
    g_paused = on ? 1 : 0;
    if (!on) {
        g_skip_blocks = 1;
    }
    pthread_mutex_unlock(&g_lock);
}

/* The engine's scaler announces every move it makes; the level it names is
 * the one the frames after it are drawn at. Four spellings, all its. */
static int scaler_level(const char *line)
{
    static const struct { const char *head; const char *fmt; } moves[] = {
        { "pc-pace: the 3D layer cannot hold this scene",
          "pc-pace: the 3D layer cannot hold this scene -- internal"
          " resolution now %dx" },
        { "pc-pace: room again",
          "pc-pace: room again -- internal resolution back to %dx" },
        { "pc-pace: trying", "pc-pace: trying %dx again" },
        { "pc-pace: ", "pc-pace: %*dx does not hold here -- back to %dx" },
    };
    size_t i;

    for (i = 0; i < sizeof moves / sizeof moves[0]; i++) {
        int v;

        if (strncmp(line, moves[i].head, strlen(moves[i].head)) == 0
            && sscanf(line, moves[i].fmt, &v) == 1 && v >= 1 && v <= 4) {
            return v;
        }
    }
    return 0;
}

void mmo_calibrate_note_line(const char *line)
{
    unsigned late, paced, skipped;
    double fps, secs;
    int flush = 0, verdict, heat = -1;

    if (strncmp(line, "pc-pace: ", 9) != 0) {
        return;
    }
    verdict = sscanf(line, "pc-pace: %lf fps over %lfs (%u of %u frames late,"
                           " %u pictures skipped)",
                     &fps, &secs, &late, &paced, &skipped) == 5;
    /* Asked outside the lock: it is a call into the system's thermal
     * service, and nothing else here should wait on it. */
    if (verdict) {
        heat = thermal_status();
    }
    pthread_mutex_lock(&g_lock);
    if (verdict) {
        int hot = heat >= CAL_HOT_STATUS;

        /* A backgrounded session's blocks, and the one that straddles the
         * return, are the little cores' and not the device's: measured
         * 2026-09-13, a session clean at 2x went to 296 of 300 late the
         * moment the screen went off and taught the file "cap 2". */
        if (g_paused) {
            pthread_mutex_unlock(&g_lock);
            return;
        }
        if (g_skip_blocks > 0) {
            g_skip_blocks--;
            pthread_mutex_unlock(&g_lock);
            return;
        }
        if (hot != g_hot_now) {
            LOGI("calibration: thermal status %d -- %s", heat,
                 hot ? "blocks are not counted while the device is hot"
                     : "cool again; counting after the next block");
        }
        g_hot_now = hot;
        g_blocks++;
        if (hot || g_was_hot) {
            /* Hot, or the block that straddles the cool-down: the boot
             * count and the flush's minute still move, the counts do not. */
            g_was_hot = hot;
            if (g_blocks > 2) {
                g_hot_blocks++;
            }
        } else if (g_blocks > 2) {
            g_paced += paced;
            g_late += late;
            g_skipped += skipped;
            g_seconds += secs;
            if (g_run_level >= 1 && g_run_level <= 4) {
                g_level_secs[g_run_level] += secs;
            }
        }
        /* Once a minute, because a killed app never reaches its end. */
        if (g_blocks - g_last_flush_block >= 12) {
            g_last_flush_block = g_blocks;
            flush = 1;
        }
    } else if (strncmp(line, "pc-pace: ", 9) == 0) {
        int lv = scaler_level(line);

        if (lv != 0) {
            g_run_level = lv;
        }
        /* A step-down is the scene getting heavier; a try that failed is
         * not (the scaler prints it differently), and neither is a try. */
        if (strncmp(line, "pc-pace: the 3D layer cannot hold", 33) == 0
            && g_blocks > 2 && !g_paused && !g_hot_now) {
            g_drops++;
        }
    }
    pthread_mutex_unlock(&g_lock);
    if (flush) {
        mmo_calibrate_flush();
    }
}

void mmo_calibrate_flush(void)
{
    static const char *const words[] = {
        "too short to count", "the cap came down", "clean",
        "the cap went up", "held"
    };
    struct mmo_calibration c;
    enum mmo_cal_verdict v;
    char path[560];
    FILE *f;
    int level, ran, rule, i, was_cap, strike = 0, struck, held_hot = 0;
    unsigned paced, late, skipped, drops, seconds, hot;

    mmo_calibrate_load();
    pthread_mutex_lock(&g_lock);
    c = g_base;
    struck = g_base_strike;
    level = g_level; rule = g_rule;
    paced = g_paced; late = g_late; skipped = g_skipped; drops = g_drops;
    seconds = (unsigned)g_seconds;
    hot = g_hot_blocks;
    /* The level with the most seconds; the asked one on a tie, and when
     * nothing was ever counted at any. */
    ran = level;
    for (i = 4; i >= 1; i--) {
        if (g_level_secs[i] > g_level_secs[ran]) {
            ran = i;
        }
    }
    pthread_mutex_unlock(&g_lock);

    if (level < 2 || paced == 0) {
        return;
    }
    was_cap = c.cap;
    v = mmo_device_calibrate(&c, level, ran, paced, late, skipped, drops,
                             seconds, rule);
    if (v == MMO_CAL_TOO_SHORT) {
        return;
    }
    /* ONE HOT SESSION NEVER BRINGS THE CAP DOWN. Its hot blocks were left
     * out, but the ones it kept were the ones either side of the heat, on
     * cores that had not finished cooling; a bad verdict from it is written
     * as a strike and the cap stays. The next session decides: bad again,
     * hot or not, and the cap comes down as it would have; anything else
     * and the strike is gone. The good-run count still resets, so a hot
     * session never helps a raise either. */
    if (v == MMO_CAL_BAD && c.cap != was_cap && hot > 0 && !struck) {
        c.cap = was_cap;
        strike = 1;
        held_hot = 1;
        v = MMO_CAL_HELD;
    }
    cal_path(path, sizeof path);
    if (path[0] == '\0' || (f = fopen(path, "w")) == NULL) {
        return;
    }
    fprintf(f, "# what this device held; read by mmo_calibrate.c\n");
    fprintf(f, "cap %d\ngood %d\nlevel %d\nran %d\nseconds %u\npaced %u\n"
               "late %u\nskipped %u\ndrops %u\nstrike %d\n",
            c.cap, c.good_runs, c.level, c.ran, c.seconds, c.paced, c.late,
            c.skipped, c.drops, strike);
    fclose(f);
    LOGI("calibration: hd3d %d (ran at %d) for %u s, %u of %u late,"
         " %u skipped, %u step-downs, %u hot block(s) left out -- %s%s"
         " (cap %d, rule %d)",
         level, c.ran, seconds, late, paced, skipped, drops, hot, words[v],
         held_hot ? ", the device ran hot: a strike, not a lower cap" : "",
         c.cap, rule);
}
