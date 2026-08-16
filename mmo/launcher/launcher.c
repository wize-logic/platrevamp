/*
 * launcher.c — the front door.
 *
 * The window a player meets before a frame exists: which server, which account,
 * which ROM and save, how the picture is drawn, and then Play. It is a separate
 * program from the window that presents the game because it is the thing that
 * *starts* that window — the port publishes a page and the viewer consumes it,
 * and a consumer that also spawns its own producer has no honest failure mode
 * when the producer is already running.
 *
 * The settings are kept in one file (launch_plan.c), the launch is one plan of
 * two command lines (also launch_plan.c), and this file is the menu over them
 * plus the fork. Everything it can decide without a screen it decides without
 * one: --print-plan writes the launch it would perform and exits, and --shot
 * writes the menu as an image, so what this program does is checkable with no
 * display and no person watching.
 *
 * Drawing is the 5x7 glyphs the viewer already carries and a plain RGB buffer,
 * because a front door that needed an asset pack to say "no ROM chosen" would
 * be unable to say the one thing it exists to say.
 *
 * Before any of that it decides whether the game it is about to start is the
 * game the operator published, by holding the install to a signed inventory
 * (feed.c). That check is what makes this a front door rather than a shortcut,
 * and it runs before the fork, never after.
 */

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <SDL.h>

#include "feed.h"
#include "launch_plan.h"
#include "status_channel.h"
#include "text_channel.h"
#include "view_font.h"
#include "view_geom.h"

#define LAUNCH_NAME "PlatRevamp"
#define UI_W 384
#define UI_H 320

/* ------------------------------------------------------------------ */
/* The menu's rows                                                     */
/* ------------------------------------------------------------------ */

enum row_kind {
    ROW_TEXT,      /* typed into: a host, a name, a path */
    ROW_SECRET,    /* typed into and drawn as dots */
    ROW_CHOICE,    /* cycled left and right */
    ROW_ACTION
};

enum {
    R_SERVER, R_USER, R_PASS, R_ROM, R_SAVE,
    R_START, R_SCALE, R_LAYOUT, R_RS, R_FILTER, R_FIT,
    R_FULLSCREEN, R_AUDIO, R_BIND, R_BUTTONS,
    R_PLAY, R_QUIT, R_COUNT
};

struct row {
    const char   *label;
    enum row_kind kind;
};

static const struct row rows[R_COUNT] = {
    { "SERVER",       ROW_TEXT   },
    { "ACCOUNT",      ROW_TEXT   },
    { "PASSWORD",     ROW_SECRET },
    { "ROM",          ROW_TEXT   },
    { "SAVE",         ROW_TEXT   },
    { "START IN",     ROW_CHOICE },
    { "SCALE",        ROW_CHOICE },
    { "LAYOUT",       ROW_CHOICE },
    { "RENDER SCALE", ROW_CHOICE },
    { "FILTER",       ROW_CHOICE },
    { "FIT",          ROW_CHOICE },
    { "FULLSCREEN",   ROW_CHOICE },
    { "SOUND",        ROW_CHOICE },
    { "KEY MAP",      ROW_TEXT   },
    { "BUTTONS",      ROW_CHOICE },
    { "PLAY",         ROW_ACTION },
    { "QUIT",         ROW_ACTION },
};

struct ui {
    mmo_launch_settings set;
    int   sel;
    int   editing;                 /* the selected text row is taking keys */
    char  edit[MMO_LAUNCH_BIND];   /* the largest text field */
    char  status[192];
    int   status_bad;
    /* How the last session's connection ended, kept apart from `status` so it
     * survives the next "SERVER set" and is still on screen when the player
     * comes back to try again. Empty before any session has run. */
    char     conn[192];
    uint32_t conn_colour;
};

/* The buffer a text row edits, and how much of it there is. */
static char *row_text(struct ui *u, int r, size_t *cap)
{
    switch (r) {
    case R_SERVER: *cap = sizeof u->set.server; return u->set.server;
    case R_USER:   *cap = sizeof u->set.user;   return u->set.user;
    case R_PASS:   *cap = sizeof u->set.pass;   return u->set.pass;
    case R_ROM:    *cap = sizeof u->set.rom;    return u->set.rom;
    case R_SAVE:   *cap = sizeof u->set.save;   return u->set.save;
    case R_BIND:   *cap = sizeof u->set.bind;   return u->set.bind;
    default:       *cap = 0;                    return NULL;
    }
}

/* What a row shows when it is not being edited. `scratch` holds the ones that
 * have to be composed. */
static const char *row_value(const struct ui *u, int r, char *scratch, size_t cap)
{
    const mmo_launch_settings *s = &u->set;

    switch (r) {
    case R_SERVER: return s->server[0] != '\0' ? s->server : "(no session)";
    case R_USER:   return s->user[0]   != '\0' ? s->user   : "(none)";
    case R_PASS:
        if (s->pass[0] == '\0') return "(none)";
        memset(scratch, '*', sizeof "********" - 1);
        scratch[sizeof "********" - 1] = '\0';
        return scratch;
    case R_ROM:    return s->rom[0]  != '\0' ? s->rom  : "(none -- required)";
    case R_SAVE:   return s->save[0] != '\0' ? s->save : "(the port's own)";
    case R_BIND:   return s->bind[0] != '\0' ? s->bind : "(defaults)";
    case R_START:  return s->world ? "THE WORLD" : "THE TITLE SCREEN";
    case R_SCALE:  snprintf(scratch, cap, "%dX", s->scale); return scratch;
    case R_LAYOUT: return mmo_launch_layout_name(s->layout);
    case R_RS:     snprintf(scratch, cap, "%dX", s->render_scale); return scratch;
    case R_FILTER: return mmo_launch_filter_name(s->filter);
    case R_FIT:    return mmo_launch_fit_name(s->fit);
    case R_BUTTONS: return mmo_launch_button_mode_name(s->button_mode);
    case R_FULLSCREEN: return s->fullscreen ? "ON" : "OFF";
    case R_AUDIO:  return s->audio ? "ON" : "OFF";
    default:       return "";
    }
}

static int wrap(int v, int n, int dir)
{
    v += dir;
    if (v < 0) v = n - 1;
    if (v >= n) v = 0;
    return v;
}

static void row_cycle(struct ui *u, int r, int dir)
{
    mmo_launch_settings *s = &u->set;

    switch (r) {
    case R_START:      s->world = !s->world; break;
    case R_SCALE:      s->scale = 1 + wrap(s->scale - 1, MMO_LAUNCH_SCALE_MAX, dir); break;
    case R_LAYOUT:     s->layout = wrap(s->layout, MMO_LAYOUT_N, dir); break;
    case R_RS:         s->render_scale = 1 + wrap(s->render_scale - 1, MMO_LAUNCH_RS_MAX, dir); break;
    case R_FILTER:     s->filter = wrap(s->filter, MMO_FILTER_N, dir); break;
    case R_FIT:        s->fit = wrap(s->fit, MMO_FIT_N, dir); break;
    case R_BUTTONS:    s->button_mode = wrap(s->button_mode, MMO_BUTTON_N, dir); break;
    case R_FULLSCREEN: s->fullscreen = !s->fullscreen; break;
    case R_AUDIO:      s->audio = !s->audio; break;
    default: break;
    }
}

static void say(struct ui *u, int bad, const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(u->status, sizeof u->status, fmt, ap);
    va_end(ap);
    u->status_bad = bad;
}

/* ------------------------------------------------------------------ */
/* Drawing                                                             */
/* ------------------------------------------------------------------ */

#define COL_BG      0x101418
#define COL_LABEL   0x8892A0
#define COL_VALUE   0xE8ECF0
#define COL_ACCENT  0x50A0E0
#define COL_BAD     0xE05050
#define COL_OK      0x60C080

static void fill(uint32_t *px, int x, int y, int w, int h, uint32_t c)
{
    int iy, ix;

    for (iy = y; iy < y + h; iy++) {
        if (iy < 0 || iy >= UI_H) continue;
        for (ix = x; ix < x + w; ix++) {
            if (ix < 0 || ix >= UI_W) continue;
            px[(size_t)iy * UI_W + ix] = c;
        }
    }
}

/*
 * An over-long value shown by its tail, because the end of a path is the part
 * that says which file it is — and marked as cut, so a truncated path is never
 * mistaken for a short one somewhere odd.
 */
static const char *fit_text(char *buf, size_t cap, const char *s, int budget)
{
    int len = (int)strlen(s);

    if (len <= budget)
        return s;
    snprintf(buf, cap, "...%s", s + (len - budget) + 3);
    return buf;
}

#define ROW_TOP  46
#define ROW_STEP 13
/* How many glyphs fit between the value column and the right edge, at scale 1
 * with the font's one-pixel gap: (384 - 132 - 12) / 6. */
#define VALUE_CHARS ((UI_W - 132 - 12) / (PLATREVAMP_FONT_W + 1))
/* And how many fit across the whole panel, for the lines under the rule that
 * start at the left margin rather than in the value column. */
#define LINE_CHARS  ((UI_W - 24) / (PLATREVAMP_FONT_W + 1))

static void ui_draw(uint32_t *px, const struct ui *u)
{
    char scratch[MMO_LAUNCH_BIND + 8];   /* the longest field, plus a cursor */
    char shown[VALUE_CHARS + 8];         /* what is left of it after fitting */
    char wide[LINE_CHARS + 8];           /* a line that runs the whole width */
    int i, y;

    for (i = 0; i < UI_W * UI_H; i++)
        px[i] = COL_BG;

    platrevamp_font_draw(px, UI_W, UI_H, 12, 12, LAUNCH_NAME, 3, COL_VALUE);
    fill(px, 12, 36, UI_W - 24, 1, COL_ACCENT);

    for (i = 0; i < R_COUNT; i++) {
        int selected = (i == u->sel);
        const char *value;
        uint32_t vc = selected ? COL_ACCENT : COL_VALUE;

        y = ROW_TOP + i * ROW_STEP;
        if (selected)
            fill(px, 8, y - 3, UI_W - 16, ROW_STEP - 1, 0x1C2430);

        if (rows[i].kind == ROW_ACTION) {
            platrevamp_font_draw(px, UI_W, UI_H, 14, y, rows[i].label, 1,
                              selected ? COL_ACCENT : COL_LABEL);
            continue;
        }
        platrevamp_font_draw(px, UI_W, UI_H, 14, y, rows[i].label, 1, COL_LABEL);

        if (selected && u->editing) {
            /* The cursor is part of the string so it is drawn by the same
             * glyphs and cannot drift from the text it follows. */
            if (rows[i].kind == ROW_SECRET) {
                size_t n = strlen(u->edit);

                if (n > VALUE_CHARS - 1) n = VALUE_CHARS - 1;
                memset(shown, '*', n);
                shown[n] = '_';
                shown[n + 1] = '\0';
            } else {
                const char *t = fit_text(scratch, sizeof scratch, u->edit,
                                         VALUE_CHARS - 1);
                size_t n = strlen(t);

                if (n > sizeof shown - 2) n = sizeof shown - 2;
                memcpy(shown, t, n);
                shown[n] = '_';
                shown[n + 1] = '\0';
            }
            value = shown;
            vc = COL_OK;
        } else {
            value = row_value(u, i, scratch, sizeof scratch);
            if (value == NULL) value = "?";
            value = fit_text(shown, sizeof shown, value, VALUE_CHARS);
        }
        platrevamp_font_draw(px, UI_W, UI_H, 132, y, value, 1, vc);
    }

    y = ROW_TOP + R_COUNT * ROW_STEP + 8;
    fill(px, 12, y, UI_W - 24, 1, 0x283038);
    if (u->conn[0] != '\0') {
        platrevamp_font_draw(px, UI_W, UI_H, 12, y + 8,
                          fit_text(wide, sizeof wide, u->conn, LINE_CHARS), 1,
                          u->conn_colour);
        y += 10;
    }
    platrevamp_font_draw(px, UI_W, UI_H, 12, y + 8,
                      fit_text(wide, sizeof wide, u->status, LINE_CHARS), 1,
                      u->status_bad ? COL_BAD : COL_LABEL);
    platrevamp_font_draw(px, UI_W, UI_H, 12, UI_H - 14,
                      u->editing ? "ENTER SAVES  ESC CANCELS"
                                 : "ARROWS MOVE  ENTER OPENS  ESC QUITS", 1,
                      0x606A78);
}

/* The menu as a binary PPM, which is how a run with no display reads this
 * program's output. Mirrors the window's --shot. */
static int ui_write_shot(const struct ui *u, const char *path)
{
    static uint32_t px[UI_W * UI_H];
    unsigned char *rgb;
    FILE *f;
    int i, ok;

    ui_draw(px, u);
    rgb = malloc((size_t)UI_W * UI_H * 3);
    if (rgb == NULL) return -1;
    for (i = 0; i < UI_W * UI_H; i++) {
        rgb[i * 3 + 0] = (unsigned char)(px[i] >> 16);
        rgb[i * 3 + 1] = (unsigned char)(px[i] >> 8);
        rgb[i * 3 + 2] = (unsigned char)px[i];
    }
    f = fopen(path, "wb");
    if (f == NULL) { free(rgb); return -1; }
    fprintf(f, "P6\n%d %d\n255\n", UI_W, UI_H);
    ok = fwrite(rgb, 1, (size_t)UI_W * UI_H * 3, f) == (size_t)UI_W * UI_H * 3;
    free(rgb);
    return (fclose(f) == 0 && ok) ? 0 : -1;
}

/* ------------------------------------------------------------------ */
/* Starting the game                                                   */
/* ------------------------------------------------------------------ */

/*
 * fork + setenv + execv rather than execve with a composed environment: the
 * port inherits the session's own environment (HOME for its save directory, the
 * loader's paths) and the plan's variables are laid over it. A plan that
 * replaced the environment wholesale would be a second thing to get right for
 * no gain.
 */
static pid_t spawn(char *const argv[], char *const env[])
{
    pid_t pid = fork();
    int i;

    if (pid != 0)
        return pid;
    for (i = 0; env != NULL && env[i] != NULL; i++) {
        char *eq = strchr(env[i], '=');

        if (eq == NULL) continue;
        *eq = '\0';
        setenv(env[i], eq + 1, 1);
        *eq = '=';
    }
    execv(argv[0], argv);
    fprintf(stderr, "platrevamp-launch: cannot run %s: %s\n", argv[0], strerror(errno));
    _exit(127);
}

static int channel_exists(const char *chan)
{
    char path[MMO_LAUNCH_NAME + 16];
    struct stat st;

    snprintf(path, sizeof path, "/dev/shm/%s", chan);
    return stat(path, &st) == 0;
}

/*
 * Two pages, not one: the frames ride `chan` and the characters typed into the
 * game ride `chan.text` beside it (text_channel.h). Removing only the first
 * leaves the second behind for every session ever played.
 */
static void channel_remove(const char *chan)
{
    char path[MMO_LAUNCH_NAME + 24];

    snprintf(path, sizeof path, "/dev/shm/%s", chan);
    remove(path);
    snprintf(path, sizeof path, "/dev/shm/%s%s", chan, PLATREVAMP_TEXT_SUFFIX);
    remove(path);
    snprintf(path, sizeof path, "/dev/shm/%s%s", chan, PLATREVAMP_STATUS_SUFFIX);
    remove(path);
}

/* ------------------------------------------------------------------ */
/* What the session says about itself                                  */
/* ------------------------------------------------------------------ */

/*
 * The game publishes where its session stands on a page beside the frame one
 * (status_channel.h). This is the launcher's end of it, and it is what turns a
 * dropped session from a window that keeps drawing a game nobody is connected
 * to into a return to this menu with the reason written down.
 *
 * Read-only, and never fatal: a game with no session publishes no page, and a
 * page that cannot be opened means the session simply goes unreported, which is
 * how every run before this one behaved.
 */
struct sess_watch {
    const struct platrevamp_status_shm *page;
    int      fd;
    uint32_t gen;          /* the last transition this has already reported */
    int      any;          /* a state has been read at least once */
    uint32_t state, flags;
    char     reason[PLATREVAMP_STATUS_REASON];
};

static void watch_open(struct sess_watch *w, const char *chan)
{
    char name[MMO_LAUNCH_NAME + 24];
    void *p;
    int fd;

    if (w->page != NULL) return;
    snprintf(name, sizeof name, "%s%s", chan, PLATREVAMP_STATUS_SUFFIX);
    fd = shm_open(name, O_RDONLY, 0600);
    if (fd < 0) return;               /* not published yet, or not at all */
    p = mmap(NULL, sizeof *w->page, PROT_READ, MAP_SHARED, fd, 0);
    if (p == MAP_FAILED) { close(fd); return; }
    /* The game zeroes the page and writes the magic last, so an unfinished one
     * is left unmapped and tried again next time round the loop. */
    if (((const struct platrevamp_status_shm *)p)->magic != PLATREVAMP_STATUS_MAGIC) {
        munmap(p, sizeof *w->page);
        close(fd);
        return;
    }
    w->page = (const struct platrevamp_status_shm *)p;
    w->fd = fd;
}

static void watch_close(struct sess_watch *w)
{
    if (w->page != NULL) munmap((void *)w->page, sizeof *w->page);
    if (w->fd >= 0) close(w->fd);
    w->page = NULL;
    w->fd = -1;
}

/* One poll. Returns nonzero when the state moved, so the caller reports a
 * transition and not a frame. */
static int watch_poll(struct sess_watch *w)
{
    uint32_t state = 0, flags = 0, gen = 0;
    char reason[PLATREVAMP_STATUS_REASON];

    if (w->page == NULL) return 0;
    if (!platrevamp_status_read(w->page, &state, &flags, &gen, reason)) return 0;
    if (w->any && gen == w->gen) return 0;
    w->any = 1;
    w->gen = gen;
    w->state = state;
    w->flags = flags;
    snprintf(w->reason, sizeof w->reason, "%s", reason);
    return 1;
}

/* The one sentence a player is shown, wherever it is shown: the caption, and
 * the server's own words after it when there are any. */
static void watch_sentence(const struct sess_watch *w, char *out, size_t cap)
{
    const char *cap_text = platrevamp_status_caption(w->state, w->flags);

    if (w->reason[0] != '\0')
        snprintf(out, cap, "%s: %s", cap_text, w->reason);
    else
        snprintf(out, cap, "%s", cap_text);
}

/*
 * The session's two children, for the one case that cannot go through play()'s
 * own return: a launcher killed while a game is running. Without this the port
 * is orphaned, holding a page nobody will ever present.
 */
static volatile pid_t live_port = -1, live_view = -1;
static char live_chan[MMO_LAUNCH_NAME];

static void reap_on_signal(int sig)
{
    if (live_view > 0) kill(live_view, SIGTERM);
    if (live_port > 0) kill(live_port, SIGTERM);
    if (live_chan[0] != '\0') channel_remove(live_chan);
    _exit(128 + sig);
}

/*
 * Run the plan: the port first, then wait for it to publish a page, then the
 * window. Returns 0 when the session ended normally.
 *
 * Only what this function started is ever taken down, and only by the pid it
 * started it with. The channel is named for this process, so removing it cannot
 * touch another session's page.
 */
static int play(const mmo_launch_plan *p, struct ui *u)
{
    struct sess_watch watch = { NULL, -1, 0, 0, 0, 0, { 0 } };
    char sentence[192];
    pid_t port, view;
    int status = 0, i, rc = 0, dropped = 0;

    port = spawn(p->port_argv, p->env);
    if (port < 0) {
        say(u, 1, "could not start the game: %s", strerror(errno));
        return -1;
    }
    live_port = port;
    snprintf(live_chan, sizeof live_chan, "%s", p->chan);
    signal(SIGINT, reap_on_signal);
    signal(SIGTERM, reap_on_signal);

    /* Ten seconds: a cold ROM mmap and the port's own boot, measured at well
     * under a second here, with room for a machine that is not this one. */
    for (i = 0; i < 100; i++) {
        if (channel_exists(p->chan))
            break;
        if (waitpid(port, &status, WNOHANG) == port) {
            live_port = -1;
            say(u, 1, "the game exited before it drew anything (status %d)",
                WIFEXITED(status) ? WEXITSTATUS(status) : -1);
            return -1;
        }
        SDL_Delay(100);
    }
    if (!channel_exists(p->chan)) {
        say(u, 1, "the game never published a picture -- giving up");
        kill(port, SIGTERM);
        waitpid(port, NULL, 0);
        live_port = -1;
        return -1;
    }

    view = spawn(p->view_argv, NULL);
    if (view < 0) {
        say(u, 1, "could not open the window: %s", strerror(errno));
        kill(port, SIGTERM);
        waitpid(port, NULL, 0);
        live_port = -1;
        channel_remove(p->chan);
        return -1;
    }
    live_view = view;

    /*
     * Either half ending ends the session, and which one it was is the
     * difference between "you closed the window" and "the game fell over".
     * Waiting on the window alone leaves a launcher blocked forever behind a
     * window still drawing a game that has already exited: nothing unlinks the
     * page, so the window has no way to know the difference either.
     */
    u->conn[0] = '\0';
    for (;;) {
        /*
         * Where the session stands, before either child is asked whether it is
         * still there: a server that hung up is reported as a server that hung
         * up, not as "the game ended", and the player is put back in front of
         * this menu with the reason instead of left holding a window drawing a
         * world nobody is connected to.
         */
        watch_open(&watch, p->chan);
        if (watch_poll(&watch)) {
            watch_sentence(&watch, sentence, sizeof sentence);
            u->conn_colour = platrevamp_status_colour(watch.state);
            snprintf(u->conn, sizeof u->conn, "%s", sentence);
            fprintf(stderr, "platrevamp-launch: %s\n", sentence);
            if (platrevamp_status_over(watch.state, watch.flags)) {
                dropped = 1;
                say(u, 1, "%s", sentence);
                break;
            }
        }

        if (waitpid(view, &status, WNOHANG) == view) {
            live_view = -1;
            say(u, 0, "the session ended");
            break;
        }
        if (waitpid(port, &status, WNOHANG) == port) {
            live_port = -1;
            if (WIFEXITED(status) && WEXITSTATUS(status) == 0)
                say(u, 0, "the game ended");
            else
                say(u, 1, "the game stopped unexpectedly (status %d)",
                    WIFEXITED(status) ? WEXITSTATUS(status) : -1);
            rc = WIFEXITED(status) && WEXITSTATUS(status) == 0 ? 0 : -1;
            break;
        }
        SDL_Delay(50);
    }

    /* SIGTERM rather than SIGKILL, so whichever half is still up runs its own
     * shutdown. Only these two pids, and only the page this session named. */
    watch_close(&watch);
    if (live_view > 0) { kill(view, SIGTERM); waitpid(view, NULL, 0); live_view = -1; }
    if (live_port > 0) { kill(port, SIGTERM); waitpid(port, NULL, 0); live_port = -1; }
    signal(SIGINT, SIG_DFL);
    signal(SIGTERM, SIG_DFL);
    channel_remove(p->chan);
    live_chan[0] = '\0';
    /* A session the server ended is a failure of the session, whatever exit
     * status the two programs we then took down happened to produce. */
    return dropped ? -1 : rc;
}


/* ------------------------------------------------------------------ */

/*
 * The install root, for an unpacked release: this program lives in `bin/` and
 * the files the feed lists are relative to the directory above it. A built tree
 * has no `bin/` and no feed, so the fallback is simply this program's own
 * directory. $PLATREVAMP_ROOT overrides both, which is how the check is driven
 * over a staged directory with no display and no release.
 */
static void install_root(const char *argv0, char *out, size_t cap)
{
    const char *e = getenv("PLATREVAMP_ROOT");
    const char *slash;
    size_t n;

    if (e != NULL && e[0] != '\0') {
        snprintf(out, cap, "%s", e);
        return;
    }
    slash = strrchr(argv0, '/');
    if (slash == NULL) {
        snprintf(out, cap, ".");
        return;
    }
    snprintf(out, cap, "%.*s", (int)(slash - argv0), argv0);
    n = strlen(out);
    if (n >= 4 && strcmp(out + n - 4, "/bin") == 0)
        out[n - 4] = '\0';
}

/* `path` as the feed would name it: relative to the install root, or empty
 * when it is somewhere else entirely, which the feed cannot vouch for anyway. */
static void relative_to(const char *root, const char *path, char *out, size_t cap)
{
    size_t n = strlen(root);

    out[0] = '\0';
    if (n > 0 && strncmp(path, root, n) == 0 && path[n] == '/')
        snprintf(out, cap, "%s", path + n + 1);
}

/*
 * Verify the feed, hold the install to it, and say whether the game may start.
 * Returns 0 to go ahead — including when no feed is configured, which is the
 * build tree and any install nobody publishes updates for — and -1 to refuse,
 * with the line a player is shown in `msg`.
 *
 * The report is deliberately one line either way. A player who is told "4 of
 * 261 files are missing, starting with bin/pokeplatinum" can act; one shown a
 * signature failure in hex cannot.
 */
static int feed_gate(const mmo_launch_settings *s, const char *argv0,
                     const char *port_exe, char *msg, size_t cap)
{
    /* ~190 KB of inventory: static, never a stack frame. */
    static mmo_feed_update upd;
    static mmo_rsa_pubkey key;
    mmo_feed_main main_feed;
    mmo_feed_report report;
    char root[MMO_LAUNCH_PATH], target[MMO_FEED_NAME], err[192];
    char *pem;
    long pemlen;
    FILE *f;

    msg[0] = '\0';
    if (s->feed[0] == '\0')
        return 0;

    f = fopen(s->feed_key, "rb");
    if (f == NULL) {
        snprintf(msg, cap, "the feed key %.400s cannot be read", s->feed_key);
        return -1;
    }
    if (fseek(f, 0, SEEK_END) != 0 || (pemlen = ftell(f)) <= 0 ||
        pemlen > 1 << 16 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        snprintf(msg, cap, "the feed key %.400s is not a key", s->feed_key);
        return -1;
    }
    pem = malloc((size_t)pemlen);
    if (pem == NULL || fread(pem, 1, (size_t)pemlen, f) != (size_t)pemlen) {
        fclose(f);
        free(pem);
        snprintf(msg, cap, "the feed key %.400s cannot be read", s->feed_key);
        return -1;
    }
    fclose(f);
    if (mmo_rsa_pubkey_text(pem, (size_t)pemlen, &key, err, sizeof err) != 0) {
        free(pem);
        snprintf(msg, cap, "the feed key %.300s is unusable: %.100s", s->feed_key, err);
        return -1;
    }
    free(pem);

    if (mmo_feed_load(s->feed, &key, &main_feed, &upd, &report) != 0) {
        snprintf(msg, cap, "%s", report.message);
        return -1;
    }
    install_root(argv0, root, sizeof root);
    relative_to(root, port_exe, target, sizeof target);
    if (mmo_feed_check(root, &main_feed, &upd, mmo_feed_os(), mmo_feed_arch(),
                       target, &report) != MMO_FEED_OK) {
        snprintf(msg, cap, "%s", report.message);
        return -1;
    }
    snprintf(msg, cap, "%s", report.message);
    return 0;
}

static void usage(const char *argv0)
{
    printf("usage: %s [options]\n"
           "\n"
           "The front door: server, account, ROM, save, how the picture is\n"
           "drawn, and Play. Settings are remembered in a file (--config says\n"
           "which); the ROM is not supplied by this build and must be named.\n"
           "An account is created on the login server (create-user), not from\n"
           "this window.\n"
           "\n"
           "  --config PATH  the settings file (default:\n"
           "                 $XDG_CONFIG_HOME/platrevamp/launcher.cfg)\n"
           "  --print-plan   print the two command lines Play would run, and\n"
           "                 exit; the password is printed as <hidden>\n"
           "  --play         press Play on the saved settings without opening\n"
           "                 the menu, and exit when the session ends\n"
           "  --check-feed   verify the configured update feed, hold the\n"
           "                 install to it, print the verdict and exit\n"
           "  --shot PATH    write the menu as a binary PPM and exit, so a\n"
           "                 run with no display can read this program\n"
           "  --port PATH    the game binary (also $PLATREVAMP_PORT)\n"
           "  --viewer PATH  the window binary (also $PLATREVAMP_VIEWER)\n"
           "  --help         this message\n"
           "\n"
           "In the window: arrows move and change a setting, Enter opens a\n"
           "field or presses a button, Esc leaves a field or quits. Play\n"
           "starts the game and the window; closing the window comes back\n"
           "here rather than ending the program, and so does a session the\n"
           "server ends — with what it said about it on the line above the\n"
           "status.\n",
           argv0);
}

int main(int argc, char **argv)
{
    char cfg_path[MMO_LAUNCH_PATH] = { 0 };
    char port_exe[MMO_LAUNCH_PATH], view_exe[MMO_LAUNCH_PATH];
    char rom_here[MMO_LAUNCH_PATH];
    char err[192] = { 0 };
    const char *shot = NULL;
    struct ui u;
    SDL_Window *win;
    SDL_Renderer *ren;
    SDL_Texture *tex;
    static uint32_t px[UI_W * UI_H];
    char feed_msg[MMO_FEED_MESSAGE];
    int print_plan = 0, play_now = 0, check_feed = 0, running = 1, i, rc;

    memset(&u, 0, sizeof u);
    mmo_launch_defaults(&u.set);
    mmo_launch_paths(argv[0], port_exe, sizeof port_exe,
                     view_exe, sizeof view_exe, rom_here, sizeof rom_here);

    for (i = 1; i < argc; i++) {
        const char *a = argv[i];

        if (strcmp(a, "--help") == 0 || strcmp(a, "-h") == 0) {
            usage(argv[0]);
            return 0;
        } else if (strcmp(a, "--print-plan") == 0) {
            print_plan = 1;
        } else if (strcmp(a, "--play") == 0) {
            play_now = 1;
        } else if (strcmp(a, "--check-feed") == 0) {
            check_feed = 1;
        } else if (strcmp(a, "--config") == 0 && i + 1 < argc) {
            snprintf(cfg_path, sizeof cfg_path, "%s", argv[++i]);
        } else if (strcmp(a, "--shot") == 0 && i + 1 < argc) {
            shot = argv[++i];
        } else if (strcmp(a, "--port") == 0 && i + 1 < argc) {
            snprintf(port_exe, sizeof port_exe, "%s", argv[++i]);
        } else if (strcmp(a, "--viewer") == 0 && i + 1 < argc) {
            snprintf(view_exe, sizeof view_exe, "%s", argv[++i]);
        } else {
            fprintf(stderr, "platrevamp-launch: unknown option %s (try --help)\n", a);
            return 2;
        }
    }

    if (cfg_path[0] == '\0' &&
        mmo_launch_config_path(cfg_path, sizeof cfg_path) < 0) {
        fprintf(stderr, "platrevamp-launch: neither $XDG_CONFIG_HOME nor $HOME is\n"
                        "               set, so there is nowhere to keep settings.\n"
                        "               Pass --config PATH.\n");
        return 1;
    }

    rc = mmo_launch_load(cfg_path, &u.set, err, sizeof err);
    if (rc < 0) {
        /* Refused rather than partly applied: half a settings file is a game
         * started with settings nobody chose. */
        fprintf(stderr, "platrevamp-launch: %s: %s\n", cfg_path, err);
        return 1;
    }
    /* An unpacked release keeps the ROM in the directory the player was told to
     * put it in, which is the same place the game itself looks when nothing
     * names one. Adopt it only when the settings name no ROM at all, so a
     * player who chose a different file keeps it. */
    if (u.set.rom[0] == '\0' && rom_here[0] != '\0')
        snprintf(u.set.rom, sizeof u.set.rom, "%s", rom_here);

    say(&u, 0, u.set.rom[0] == '\0' ? "no settings yet -- name a ROM to begin"
                                    : "ready");

    if (check_feed) {
        rc = feed_gate(&u.set, argv[0], port_exe, feed_msg, sizeof feed_msg);

        if (feed_msg[0] == '\0')
            snprintf(feed_msg, sizeof feed_msg,
                     "no update feed is configured, so nothing was checked");
        fprintf(rc == 0 ? stdout : stderr, "platrevamp-launch: %s\n", feed_msg);
        return rc == 0 ? 0 : 1;
    }

    if (print_plan) {
        mmo_launch_plan plan;

        if (mmo_launch_plan_build(&u.set, port_exe, view_exe, NULL,
                                  (long)getpid(), &plan, err, sizeof err) != 0) {
            fprintf(stderr, "platrevamp-launch: %s\n", err);
            return 1;
        }
        mmo_launch_plan_print(&plan, stdout);
        return 0;
    }
    /*
     * Play without the menu: the same settings, the same plan, the same fork,
     * with no window of our own in the way. It is what a shortcut or a packaged
     * artifact runs when a player has already chosen everything, and it is the
     * only way the handoff itself can be exercised without a person pressing a
     * key — so it is also how a run checks it.
     */
    if (play_now) {
        mmo_launch_plan plan;

        /* Before the plan, not after: a game that should not start should not
         * have a command line composed for it either. */
        if (feed_gate(&u.set, argv[0], port_exe, feed_msg, sizeof feed_msg) != 0) {
            fprintf(stderr, "platrevamp-launch: %s\n", feed_msg);
            return 1;
        }
        if (mmo_launch_plan_build(&u.set, port_exe, view_exe, NULL,
                                  (long)getpid(), &plan, err, sizeof err) != 0) {
            fprintf(stderr, "platrevamp-launch: %s\n", err);
            return 1;
        }
        rc = play(&plan, &u);
        fprintf(rc == 0 ? stdout : stderr, "platrevamp-launch: %s\n", u.status);
        return rc == 0 ? 0 : 1;
    }

    if (shot != NULL) {
        if (ui_write_shot(&u, shot) != 0) {
            fprintf(stderr, "platrevamp-launch: cannot write %s: %s\n",
                    shot, strerror(errno));
            return 1;
        }
        return 0;
    }

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "platrevamp-launch: SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    win = SDL_CreateWindow(LAUNCH_NAME, SDL_WINDOWPOS_CENTERED,
                           SDL_WINDOWPOS_CENTERED, UI_W * 2, UI_H * 2,
                           SDL_WINDOW_RESIZABLE);
    if (win == NULL) {
        fprintf(stderr, "platrevamp-launch: no window: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED);
    if (ren == NULL)
        ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (ren == NULL) {
        fprintf(stderr, "platrevamp-launch: no renderer: %s\n", SDL_GetError());
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }
    tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_XRGB8888,
                            SDL_TEXTUREACCESS_STREAMING, UI_W, UI_H);
    SDL_StopTextInput();

    while (running) {
        SDL_Event ev;
        struct platrevamp_rect r;
        SDL_Rect dst;
        int win_w = 0, win_h = 0;

        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) {
                running = 0;
            } else if (ev.type == SDL_TEXTINPUT && u.editing) {
                size_t n = strlen(u.edit);
                size_t cap;

                (void)row_text(&u, u.sel, &cap);
                if (n + strlen(ev.text.text) < cap)
                    memcpy(u.edit + n, ev.text.text, strlen(ev.text.text) + 1);
            } else if (ev.type == SDL_KEYDOWN) {
                SDL_Keycode k = ev.key.keysym.sym;

                if (u.editing) {
                    size_t cap;
                    char *dst_text = row_text(&u, u.sel, &cap);

                    if (k == SDLK_BACKSPACE) {
                        size_t n = strlen(u.edit);
                        if (n > 0) u.edit[n - 1] = '\0';
                    } else if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
                        if (dst_text != NULL)
                            snprintf(dst_text, cap, "%s", u.edit);
                        u.editing = 0;
                        SDL_StopTextInput();
                        say(&u, 0, "%s set", rows[u.sel].label);
                    } else if (k == SDLK_ESCAPE) {
                        u.editing = 0;
                        SDL_StopTextInput();
                        say(&u, 0, "unchanged");
                    }
                    continue;
                }
                switch (k) {
                case SDLK_UP:    u.sel = wrap(u.sel, R_COUNT, -1); break;
                case SDLK_DOWN:  u.sel = wrap(u.sel, R_COUNT, +1); break;
                case SDLK_LEFT:  row_cycle(&u, u.sel, -1); break;
                case SDLK_RIGHT: row_cycle(&u, u.sel, +1); break;
                case SDLK_ESCAPE: running = 0; break;
                case SDLK_RETURN:
                case SDLK_KP_ENTER:
                    if (u.sel == R_QUIT) {
                        running = 0;
                    } else if (u.sel == R_PLAY) {
                        mmo_launch_plan plan;

                        if (mmo_launch_save(cfg_path, &u.set) != 0)
                            say(&u, 1, "settings not saved to %s", cfg_path);
                        if (feed_gate(&u.set, argv[0], port_exe, feed_msg,
                                      sizeof feed_msg) != 0) {
                            say(&u, 1, "%s", feed_msg);
                            break;
                        }
                        if (mmo_launch_plan_build(&u.set, port_exe, view_exe,
                                                  NULL, (long)getpid(), &plan,
                                                  err, sizeof err) != 0) {
                            say(&u, 1, "%s", err);
                            break;
                        }
                        SDL_HideWindow(win);
                        play(&plan, &u);
                        SDL_ShowWindow(win);
                        SDL_RaiseWindow(win);
                    } else if (rows[u.sel].kind == ROW_TEXT ||
                               rows[u.sel].kind == ROW_SECRET) {
                        size_t cap;
                        const char *cur = row_text(&u, u.sel, &cap);

                        snprintf(u.edit, sizeof u.edit, "%s",
                                 cur != NULL ? cur : "");
                        u.editing = 1;
                        SDL_StartTextInput();
                        say(&u, 0, "editing %s", rows[u.sel].label);
                    } else {
                        row_cycle(&u, u.sel, +1);
                    }
                    break;
                default: break;
                }
            } else if (ev.type == SDL_MOUSEBUTTONDOWN && !u.editing) {
                /* Rows are picked by pointer too, mapped back through the same
                 * fit the picture was drawn with. */
                SDL_GetRendererOutputSize(ren, &win_w, &win_h);
                r = platrevamp_view_fit(UI_W, UI_H, win_w, win_h, 0,
                                     PLATREVAMP_ASPECT_NATIVE);
                if (r.w > 0 && r.h > 0) {
                    int uy = (ev.button.y - r.y) * UI_H / r.h;
                    int idx = (uy - ROW_TOP + 3) / ROW_STEP;

                    if (idx >= 0 && idx < R_COUNT) u.sel = idx;
                }
            }
        }

        ui_draw(px, &u);
        SDL_UpdateTexture(tex, NULL, px, UI_W * 4);
        SDL_GetRendererOutputSize(ren, &win_w, &win_h);
        r = platrevamp_view_fit(UI_W, UI_H, win_w, win_h, 0, PLATREVAMP_ASPECT_NATIVE);
        dst.x = r.x; dst.y = r.y; dst.w = r.w; dst.h = r.h;
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderClear(ren);
        SDL_RenderCopy(ren, tex, NULL, &dst);
        SDL_RenderPresent(ren);
        SDL_Delay(16);
    }

    if (mmo_launch_save(cfg_path, &u.set) != 0)
        fprintf(stderr, "platrevamp-launch: could not write %s\n", cfg_path);
    if (tex != NULL) SDL_DestroyTexture(tex);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
