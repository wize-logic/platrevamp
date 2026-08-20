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
 * The interactive window is raylib + raygui (`launch_gui.c`). --shot still
 * draws the 5x7 glyphs into a PPM so a run with no display can read it.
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
#include <time.h>
#include <unistd.h>

#include "feed.h"
#include "launch_gui.h"
#include "launch_menu.h"
#include "launch_plan.h"
#include "status_channel.h"
#include "text_channel.h"
#include "view_font.h"

#define LAUNCH_NAME "PlatRevamp"
#define UI_W 384
#define UI_H 320

/* ------------------------------------------------------------------ */
/* The menu, plus the last session's sentence                          */
/* ------------------------------------------------------------------ */

struct ui {
    mmo_launch_settings set;
    mmo_launch_menu menu;
    /* How the last session's connection ended, kept apart from `status` so it
     * survives the next "SERVER set" and is still on screen when the player
     * comes back to try again. Empty before any session has run. */
    char     conn[192];
    uint32_t conn_colour;
};

static void say(struct ui *u, int bad, const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(u->menu.status, sizeof u->menu.status, fmt, ap);
    va_end(ap);
    u->menu.status_bad = bad;
}

static int feed_gate(const mmo_launch_settings *s, const char *argv0,
                     const char *port_exe, char *msg, size_t cap);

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

    for (i = 0; i < MMO_LAUNCH_R_COUNT; i++) {
        int selected = (i == u->menu.sel);
        int kind = mmo_launch_menu_kind(i);
        const char *label = mmo_launch_menu_label(i);
        const char *value;
        uint32_t vc = selected ? COL_ACCENT : COL_VALUE;

        y = ROW_TOP + i * ROW_STEP;
        if (selected)
            fill(px, 8, y - 3, UI_W - 16, ROW_STEP - 1, 0x1C2430);

        if (kind == MMO_LAUNCH_ROW_ACTION) {
            platrevamp_font_draw(px, UI_W, UI_H, 14, y, label, 1,
                              selected ? COL_ACCENT : COL_LABEL);
            continue;
        }
        platrevamp_font_draw(px, UI_W, UI_H, 14, y, label, 1, COL_LABEL);

        if (selected && u->menu.editing) {
            /* The cursor is part of the string so it is drawn by the same
             * glyphs and cannot drift from the text it follows. */
            if (kind == MMO_LAUNCH_ROW_SECRET) {
                size_t n = strlen(u->menu.edit);

                if (n > VALUE_CHARS - 1) n = VALUE_CHARS - 1;
                memset(shown, '*', n);
                shown[n] = '_';
                shown[n + 1] = '\0';
            } else {
                const char *t = fit_text(scratch, sizeof scratch, u->menu.edit,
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
            value = mmo_launch_menu_value(&u->menu, i, scratch, sizeof scratch);
            if (value == NULL) value = "?";
            value = fit_text(shown, sizeof shown, value, VALUE_CHARS);
        }
        platrevamp_font_draw(px, UI_W, UI_H, 132, y, value, 1, vc);
    }

    y = ROW_TOP + MMO_LAUNCH_R_COUNT * ROW_STEP + 8;
    fill(px, 12, y, UI_W - 24, 1, 0x283038);
    if (u->conn[0] != '\0') {
        platrevamp_font_draw(px, UI_W, UI_H, 12, y + 8,
                          fit_text(wide, sizeof wide, u->conn, LINE_CHARS), 1,
                          u->conn_colour);
        y += 10;
    }
    platrevamp_font_draw(px, UI_W, UI_H, 12, y + 8,
                      fit_text(wide, sizeof wide, u->menu.status, LINE_CHARS), 1,
                      u->menu.status_bad ? COL_BAD : COL_LABEL);
    platrevamp_font_draw(px, UI_W, UI_H, 12, UI_H - 14,
                      u->menu.editing ? "ENTER SAVES  ESC CANCELS"
                                      : "ARROWS MOVE  ENTER OPENS  ESC QUITS", 1,
                      0x606A78);
}

/* ------------------------------------------------------------------ */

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
/* Where the port's own prints go during a windowed session. The client narrates
 * every seat, spawn, correction and scene into stdout, and a session started
 * from a menu has no terminal to keep that; the file is the playthrough's
 * trace. Appended, never truncated, so the session before the crash is still
 * there — and each session opens with its own dated line (spawn writes it). */
#define GAME_LOG_PATH "/tmp/platrevamp-client.log"

static pid_t spawn(char *const argv[], char *const env[], const char *logpath)
{
    pid_t pid = fork();
    int i;

    if (pid != 0)
        return pid;
    if (logpath != NULL) {
        int fd = open(logpath, O_WRONLY | O_CREAT | O_APPEND, 0644);

        if (fd >= 0) {
            time_t now = time(NULL);
            char head[96];
            struct tm tm;

            localtime_r(&now, &tm);
            snprintf(head, sizeof head,
                     "\n==== session %04d-%02d-%02d %02d:%02d:%02d ====\n",
                     tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
                     tm.tm_hour, tm.tm_min, tm.tm_sec);
            (void)!write(fd, head, strlen(head));
            dup2(fd, STDOUT_FILENO);
            dup2(fd, STDERR_FILENO);
            if (fd > STDERR_FILENO)
                close(fd);
        }
    }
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

/* If the page says the session is over, copy the sentence onto the menu.
 * Used both when we notice the transition ourselves and when a child exits
 * after publishing it — the second is how a drop is not reported as
 * "the game ended". */
static int watch_take_over(struct sess_watch *w, const char *chan,
                           struct ui *u, char *sentence, size_t cap)
{
    watch_open(w, chan);
    (void)watch_poll(w);
    if (!w->any || !platrevamp_status_over(w->state, w->flags))
        return 0;
    watch_sentence(w, sentence, cap);
    u->conn_colour = platrevamp_status_colour(w->state);
    snprintf(u->conn, sizeof u->conn, "%s", sentence);
    fprintf(stderr, "platrevamp-launch: %s\n", sentence);
    say(u, 1, "%s", sentence);
    return 1;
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

    port = spawn(p->port_argv, p->env, GAME_LOG_PATH);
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
        usleep(100000);
    }
    if (!channel_exists(p->chan)) {
        say(u, 1, "the game never published a picture -- giving up");
        kill(port, SIGTERM);
        waitpid(port, NULL, 0);
        live_port = -1;
        return -1;
    }

    view = spawn(p->view_argv, NULL, NULL);
    if (view < 0) {
        say(u, 1, "could not open the window: %s", strerror(errno));
        kill(port, SIGTERM);
        waitpid(port, NULL, 0);
        live_port = -1;
        channel_remove(p->chan);
        return -1;
    }
    live_view = view;
    launch_gui_hide_for_session();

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
            if (watch_take_over(&watch, p->chan, u, sentence, sizeof sentence))
                dropped = 1;
            else
                say(u, 0, "the session ended");
            break;
        }
        if (waitpid(port, &status, WNOHANG) == port) {
            live_port = -1;
            if (watch_take_over(&watch, p->chan, u, sentence, sizeof sentence)) {
                dropped = 1;
            } else if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
                say(u, 0, "the game ended");
            } else {
                say(u, 1, "the game stopped unexpectedly (status %d)",
                    WIFEXITED(status) ? WEXITSTATUS(status) : -1);
                rc = -1;
            }
            break;
        }
        usleep(50000);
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

/*
 * Save, check the feed, build the plan, run it. The window is hidden for the
 * session when there is one; --script presses Play with no window of our own.
 */
static int start_play(struct ui *u, const char *cfg_path, const char *argv0,
                      const char *port_exe, const char *view_exe)
{
    mmo_launch_plan plan;
    char err[192];
    char feed_msg[MMO_FEED_MESSAGE];

    if (mmo_launch_save(cfg_path, &u->set) != 0)
        say(u, 1, "settings not saved to %s", cfg_path);
    if (feed_gate(&u->set, argv0, port_exe, feed_msg, sizeof feed_msg) != 0) {
        say(u, 1, "%s", feed_msg);
        return -1;
    }
    if (mmo_launch_plan_build(&u->set, port_exe, view_exe, NULL,
                              (long)getpid(), &plan, err, sizeof err) != 0) {
        say(u, 1, "%s", err);
        return -1;
    }
    return play(&plan, u);
}

struct gui_play_args {
    struct ui   *u;
    const char  *cfg;
    const char  *argv0;
    const char  *port;
    const char  *view;
};

static int gui_play_cb(void *ctx)
{
    struct gui_play_args *a = ctx;

    return start_play(a->u, a->cfg, a->argv0, a->port, a->view);
}

/* One line per key, the same names the usage string uses. `text ...` types
 * into an open field. PLAY and QUIT stop the file; anything else is applied
 * and the next line is read. */
static int apply_script(mmo_launch_menu *m, const char *path,
                        char *err, size_t errcap)
{
    FILE *f;
    char line[MMO_LAUNCH_BIND + 32];
    int last = MMO_LAUNCH_MENU_NONE, n = 0, rc;

    f = (strcmp(path, "-") == 0) ? stdin : fopen(path, "r");
    if (f == NULL) {
        snprintf(err, errcap, "cannot read %s: %s", path, strerror(errno));
        return -1;
    }
    while (fgets(line, sizeof line, f) != NULL) {
        n++;
        rc = mmo_launch_menu_line(m, line);
        if (rc < 0) {
            snprintf(err, errcap, "%s:%d: unknown line",
                     strcmp(path, "-") == 0 ? "stdin" : path, n);
            if (f != stdin)
                fclose(f);
            return -1;
        }
        last = rc;
        if (last == MMO_LAUNCH_MENU_PLAY || last == MMO_LAUNCH_MENU_QUIT)
            break;
    }
    if (f != stdin)
        fclose(f);
    return last;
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
           "The front door: server, account, ROM folder, save, how the picture\n"
           "is drawn, and Play. Settings are remembered in a file (--config\n"
           "says which); the ROM is not supplied by this build. ROM DIR is\n"
           "the folder that holds pokeplatinum.us.nds, or the file itself.\n"
           "An account is created on the login server (create-user), not from\n"
           "this window.\n"
           "\n"
           "  --config PATH  the settings file (default:\n"
           "                 $XDG_CONFIG_HOME/platrevamp/launcher.cfg)\n"
           "  --print-plan   print the two command lines Play would run, and\n"
           "                 exit; the password is printed as <hidden>\n"
           "  --play         press Play on the saved settings without opening\n"
           "                 the menu, and exit when the session ends\n"
           "  --script FILE  apply keys to the menu (one per line: up, down,\n"
           "                 left, right, enter, esc, backspace, or\n"
           "                 `text ...`) and then --shot / --play / the\n"
           "                 window; `-' reads stdin. This is what a person\n"
           "                 pressing those keys does, without a display.\n"
           "  --check-feed   verify the configured update feed, hold the\n"
           "                 install to it, print the verdict and exit\n"
           "  --shot PATH    write the menu as a binary PPM and exit, so a\n"
           "                 run with no display can read this program\n"
           "  --port PATH    the game binary (also $PLATREVAMP_PORT)\n"
           "  --viewer PATH  the window binary (also $PLATREVAMP_VIEWER)\n"
           "  --help         this message\n"
           "\n"
           "The window is a form: click a field to type, Browse to pick a\n"
           "ROM, Play to start. Closing the game comes back here, and so\n"
           "does a session the server ends.\n",
           argv0);
}

/*
 * play.sh already forces X11 under WSLg: Wayland here is a window the
 * keyboard and the audio device do not reach. The launcher is GLFW
 * (raylib) and the game window is SDL, so both backends have to be
 * told. SDL_VIDEODRIVER / GLFW_PLATFORM already set win, matching
 * play.sh's "already in the environment" rule.
 */
static void prefer_x11_on_wsl(void)
{
    const char *disp = getenv("DISPLAY");
    const char *wsl = getenv("WSL_DISTRO_NAME");
    const char *sdl, *glfw;

    if (disp == NULL || disp[0] == '\0')
        return;
    if ((wsl == NULL || wsl[0] == '\0') && access("/mnt/wslg", F_OK) != 0)
        return;
    sdl = getenv("SDL_VIDEODRIVER");
    if (sdl == NULL || sdl[0] == '\0')
        setenv("SDL_VIDEODRIVER", "x11", 0);
    glfw = getenv("GLFW_PLATFORM");
    if (glfw == NULL || glfw[0] == '\0')
        setenv("GLFW_PLATFORM", "x11", 0);
}

int main(int argc, char **argv)
{
    char cfg_path[MMO_LAUNCH_PATH] = { 0 };
    char port_exe[MMO_LAUNCH_PATH], view_exe[MMO_LAUNCH_PATH];
    char rom_here[MMO_LAUNCH_PATH];
    char err[192] = { 0 };
    const char *shot = NULL;
    const char *script = NULL;
    struct ui u;
    char feed_msg[MMO_FEED_MESSAGE];
    int print_plan = 0, play_now = 0, check_feed = 0, i, rc;
    int script_act = MMO_LAUNCH_MENU_NONE;

    prefer_x11_on_wsl();
    memset(&u, 0, sizeof u);
    mmo_launch_defaults(&u.set);
    mmo_launch_menu_init(&u.menu, &u.set);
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
        } else if (strcmp(a, "--script") == 0 && i + 1 < argc) {
            script = argv[++i];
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
     * player who chose a different file keeps it. A built tree has no rom/
     * beside the launcher; $PC_ROM and $ENGINE_DIR/build/rom are the other
     * places this machine already keeps the cartridge. */
    if (u.set.rom[0] == '\0' && rom_here[0] != '\0')
        snprintf(u.set.rom, sizeof u.set.rom, "%s", rom_here);
    if (u.set.rom[0] == '\0') {
        const char *pc = getenv("PC_ROM");
        const char *eng = getenv("ENGINE_DIR");
        char file[MMO_LAUNCH_PATH], cand[MMO_LAUNCH_PATH];

        if (pc != NULL && mmo_launch_rom_file(pc, file, sizeof file) == 0)
            snprintf(u.set.rom, sizeof u.set.rom, "%s", pc);
        else if (eng != NULL && eng[0] != '\0') {
            snprintf(cand, sizeof cand, "%s/build/rom", eng);
            if (mmo_launch_rom_file(cand, file, sizeof file) == 0)
                snprintf(u.set.rom, sizeof u.set.rom, "%s", cand);
        }
    }

    /* Same rule as the ROM: adopt a default only when the settings name
     * nothing, so a player who chose a folder keeps it. $PC_MODS_DIR wins
     * when set; otherwise mods/ next to the ROM if it exists, otherwise
     * <exedir>/../mods (mmo/mods in a build tree). $PC_MODS fills the
     * package list the same way. */
    if (u.set.mods_dir[0] == '\0') {
        const char *pc = getenv("PC_MODS_DIR");
        char cand[MMO_LAUNCH_PATH], romfile[MMO_LAUNCH_PATH];
        const char *slash;
        int n;

        if (pc != NULL && pc[0] != '\0') {
            snprintf(u.set.mods_dir, sizeof u.set.mods_dir, "%s", pc);
        } else {
            if (u.set.rom[0] != '\0'
                && mmo_launch_rom_file(u.set.rom, romfile, sizeof romfile) == 0) {
                slash = strrchr(romfile, '/');
                if (slash != NULL) {
                    n = snprintf(cand, sizeof cand, "%.*s/mods",
                                 (int)(slash - romfile), romfile);
                    if (n > 0 && (size_t)n < sizeof cand && access(cand, R_OK) == 0)
                        snprintf(u.set.mods_dir, sizeof u.set.mods_dir, "%s", cand);
                }
            }
            if (u.set.mods_dir[0] == '\0') {
                slash = strrchr(argv[0], '/');
                if (slash != NULL)
                    n = snprintf(cand, sizeof cand, "%.*s/../mods",
                                 (int)(slash - argv[0]), argv[0]);
                else
                    n = snprintf(cand, sizeof cand, "../mods");
                if (n > 0 && (size_t)n < sizeof cand && access(cand, R_OK) == 0)
                    snprintf(u.set.mods_dir, sizeof u.set.mods_dir, "%s", cand);
            }
        }
    }
    if (u.set.mods[0] == '\0') {
        const char *pc = getenv("PC_MODS");

        if (pc != NULL && pc[0] != '\0')
            snprintf(u.set.mods, sizeof u.set.mods, "%s", pc);
    }

    say(&u, 0, u.set.rom[0] == '\0' ? "no settings yet -- set ROM DIR to begin"
                                    : "ready");

    if (script != NULL) {
        script_act = apply_script(&u.menu, script, err, sizeof err);
        if (script_act < 0) {
            fprintf(stderr, "platrevamp-launch: %s\n", err);
            return 1;
        }
    }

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
        fprintf(rc == 0 ? stdout : stderr, "platrevamp-launch: %s\n", u.menu.status);
        return rc == 0 ? 0 : 1;
    }

    if (script_act == MMO_LAUNCH_MENU_QUIT) {
        if (mmo_launch_save(cfg_path, &u.set) != 0)
            fprintf(stderr, "platrevamp-launch: could not write %s\n", cfg_path);
        return 0;
    }
    if (script_act == MMO_LAUNCH_MENU_PLAY) {
        rc = start_play(&u, cfg_path, argv[0], port_exe, view_exe);
        fprintf(rc == 0 ? stdout : stderr, "platrevamp-launch: %s\n", u.menu.status);
        if (shot != NULL && ui_write_shot(&u, shot) != 0)
            fprintf(stderr, "platrevamp-launch: cannot write %s: %s\n",
                    shot, strerror(errno));
        return rc == 0 ? 0 : 1;
    }
    /* Keys that only changed a setting are what a person would leave the
     * menu holding, so they are written before --shot or the window opens. */
    if (script != NULL && mmo_launch_save(cfg_path, &u.set) != 0)
        fprintf(stderr, "platrevamp-launch: could not write %s\n", cfg_path);

    if (shot != NULL) {
        if (ui_write_shot(&u, shot) != 0) {
            fprintf(stderr, "platrevamp-launch: cannot write %s: %s\n",
                    shot, strerror(errno));
            return 1;
        }
        return 0;
    }

    {
        struct gui_play_args gp = { &u, cfg_path, argv[0], port_exe, view_exe };
        struct launch_gui_host host;

        host.set = &u.set;
        host.status = u.menu.status;
        host.status_bad = &u.menu.status_bad;
        host.conn = u.conn;
        host.conn_colour = u.conn_colour;
        host.play = gui_play_cb;
        host.ctx = &gp;
        launch_gui_run(&host);
    }

    if (mmo_launch_save(cfg_path, &u.set) != 0)
        fprintf(stderr, "platrevamp-launch: could not write %s\n", cfg_path);
    return 0;
}
