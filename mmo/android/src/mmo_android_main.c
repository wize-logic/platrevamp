/*
 * mmo_android_main.c -- the app, from C.
 *
 * NativeActivity hands the framework's lifecycle to a native library and
 * native_app_glue turns that into a thread with a loop in it, which is where
 * android_main() below runs. Nothing here is Java and nothing here calls
 * into Java: the surface is an ANativeWindow, the context is EGL, and the
 * events arrive on a pipe the glue owns.
 *
 * WHAT THIS FILE IS RESPONSIBLE FOR: having a surface, keeping it while the
 * activity is alive, giving it up when it is not, and answering how fast the
 * device can present. The picture that goes on it is the next task's.
 *
 * THE PROBE. The port maps guest memory at fixed addresses -- 0x01FF8000 to
 * 0x07001000, ITCM to VRAM -- and an app is the one process nothing had
 * proven that in: a PIE executable and a dlopen'd shared object both mapped
 * it on this device, but an app process is forked from the zygote and
 * inherits its mappings, which is a different question. So the first thing
 * this does after the surface is up is call the port's own armrec_mem_init()
 * and write to every region, and say so in the log. Weakly, so this file
 * still links into an APK with no engine in it.
 */

#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <android/input.h>
#include <dlfcn.h>
#include <android/keycodes.h>
#include <aaudio/AAudio.h>
#include <android/log.h>
#include <jni.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <android/native_window.h>
#include <android/window.h>   /* AWINDOW_FLAG_FULLSCREEN */
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <android_native_app_glue.h>
#include <dirent.h>

#include "view_channel.h"   /* our own copy of the frame page */
#include "crypto.h"         /* sha256, for the package digest */
#include "sdlshim_android.h" /* the desktop viewer, when it is linked in */

/* The engine's keep mode (pc_gpu3d_gl.h, pc_gpu2d.h), weak so a build
 * without the producer still links: then the readback path stands. */
extern int pc_gpu3d_gl_keep(int on) __attribute__((weak));
extern void pc_gpu2d_hd3d_record(int on) __attribute__((weak));
/* The producer told the app is away (pc_gpu3d_gl.h): an online session keeps
 * the engine running behind another app, and its 3D layer need not be drawn
 * for a window nobody can see. Weak for the same reason as keep mode: an
 * engine without it still links, and draws as it always did. */
extern void pc_gpu3d_gl_set_background(int on) __attribute__((weak));
#include "mmo_device.h"      /* the device's own defaults */
#include "mmo_calibrate.h"   /* what it held last time */

#define TAG "platrevamp"
/*
 * EVERY LINE GOES TO A FILE TOO, AND THE FILE IS WHERE A PLAYER CAN REACH IT.
 *
 * logcat is the right answer for whoever has a cable and knows the word. It is
 * the wrong answer for the person 4.8 is about, who has a handheld and no PC
 * attached to it -- and it is no better for saves' own directory, which
 * `adb` cannot read on a non-debuggable app either. So the log is written to
 * `platrevamp.log` in the app's OWN external directory, beside the cartridge:
 * no permission, no All Files Access, and reachable from a file manager or
 * over USB by somebody who has never heard of adb. "Send me platrevamp.log" is a
 * thing you can ask a player to do.
 *
 * The previous run is kept as `platrevamp.log.1`, because the run worth reading
 * is usually the one that just ended badly and the next launch would truncate
 * it.
 *
 * Flushed line by line rather than buffered: the last line before a crash is
 * the whole point of a crash log, and this stream is a handful of lines a
 * second at its busiest.
 */
static void log_line(int prio, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));

#define LOGI(...) log_line(ANDROID_LOG_INFO, __VA_ARGS__)
#define LOGW(...) log_line(ANDROID_LOG_WARN, __VA_ARGS__)
#define LOGE(...) log_line(ANDROID_LOG_ERROR, __VA_ARGS__)

static FILE *g_logfile;
static char g_logpath[512];

static void log_file_write(const char *tag, const char *line)
{
    if (g_logfile == NULL) {
        return;
    }
    fprintf(g_logfile, "%s: %s\n", tag, line);
    fflush(g_logfile);
}

static void log_line(int prio, const char *fmt, ...)
{
    char buf[512];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    __android_log_write(prio, TAG, buf);
    log_file_write(TAG, buf);
}

/* Opened before the engine starts, so the guest map and the cartridge line
 * are in the file and not just in logcat. `dir` is the external directory
 * when there is one -- that is the whole point -- and the internal one only
 * as a fallback, where at least a bug report over adb still finds it. */
static void log_open_file(const char *dir)
{
    char prev[520];

    if (dir == NULL || dir[0] == '\0' || g_logfile != NULL) {
        return;
    }
    snprintf(g_logpath, sizeof g_logpath, "%s/platrevamp.log", dir);
    snprintf(prev, sizeof prev, "%s/platrevamp.log.1", dir);
    rename(g_logpath, prev);
    g_logfile = fopen(g_logpath, "w");
    if (g_logfile == NULL) {
        LOGE("log: cannot write %s (%s)", g_logpath, strerror(errno));
        return;
    }
    LOGI("log: writing %s, previous run kept as platrevamp.log.1", g_logpath);
}

/* The port's memory model, when this library has the port in it. */
extern int armrec_mem_init(void) __attribute__((weak));
extern const char *armrec_mem_strerror(void) __attribute__((weak));
extern int armrec_region_count(void) __attribute__((weak));
extern int armrec_region_at(int i, uint32_t *base, uint32_t *size,
                            const char **name) __attribute__((weak));

struct mmo_egl {
    EGLDisplay dpy;
    EGLSurface surf;
    EGLContext ctx;
    int32_t w, h;
};

static struct mmo_egl g_egl = { EGL_NO_DISPLAY, EGL_NO_SURFACE,
                                EGL_NO_CONTEXT, 0, 0 };
static int g_probe_done;

static uint64_t now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

/*
 * ANSWER 4.2's LAST QUESTION, INSIDE A REAL APP PROCESS.
 *
 * Mapped is not the same as usable, so every region gets its first and last
 * byte written and read back -- the same check the standalone probe makes,
 * for the same reason.
 */
static void probe_guest_map(void)
{
    int i, n, bad = 0;

    if (g_probe_done) {
        return;
    }
    g_probe_done = 1;
    if (armrec_mem_init == NULL) {
        LOGI("guest map: no engine in this library, nothing to map");
        return;
    }
    if (armrec_mem_init() != 0) {
        LOGE("guest map: FAILED -- %s",
             armrec_mem_strerror ? armrec_mem_strerror() : "?");
        LOGE("guest map: an app process needs the slab after all");
        return;
    }
    n = armrec_region_count ? armrec_region_count() : 0;
    for (i = 0; i < n; i++) {
        uint32_t base = 0, size = 0;
        const char *name = NULL;
        volatile uint8_t *p;
        int ok;

        if (!armrec_region_at(i, &base, &size, &name)) {
            continue;
        }
        /* NON-DESTRUCTIVE, and that is not fussiness: this runs before the
         * engine boots, over regions the engine is about to use -- I/O
         * registers among them -- so what it writes it puts back. */
        p = (volatile uint8_t *)(uintptr_t)base;
        {
            uint8_t was0 = p[0], wasN = p[size - 1];

            p[0] = 0x5A;
            p[size - 1] = 0xA5;
            ok = (p[0] == 0x5A && p[size - 1] == 0xA5);
            p[0] = was0;
            p[size - 1] = wasN;
        }
        if (!ok) {
            LOGE("guest map: %08X + %06X %-20s MAPPED BUT NOT WRITABLE",
                 base, size, name ? name : "?");
            bad = 1;
        } else {
            LOGI("guest map: %08X + %06X %-20s ok", base, size,
                 name ? name : "?");
        }
    }
    LOGI("guest map: %d regions, %s", n,
         bad ? "A REGION IS NOT USABLE"
             : "all identity-mapped and writable INSIDE AN APP PROCESS");
}

static void egl_down(void)
{
    if (g_egl.dpy == EGL_NO_DISPLAY) {
        return;
    }
    eglMakeCurrent(g_egl.dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (g_egl.ctx != EGL_NO_CONTEXT) {
        eglDestroyContext(g_egl.dpy, g_egl.ctx);
    }
    if (g_egl.surf != EGL_NO_SURFACE) {
        eglDestroySurface(g_egl.dpy, g_egl.surf);
    }
    eglTerminate(g_egl.dpy);
    g_egl.dpy = EGL_NO_DISPLAY;
    g_egl.surf = EGL_NO_SURFACE;
    g_egl.ctx = EGL_NO_CONTEXT;
    g_egl.w = g_egl.h = 0;
}

static int egl_up(ANativeWindow *win)
{
    /* ES2 is the floor this asks for: the Mali-G57 in the RG556 is an ES3.2
     * part, and the layer this will eventually draw needs nothing ES2 does
     * not have. A device that cannot give ES2 cannot run this at all. */
    const EGLint want[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_SURFACE_TYPE,    EGL_WINDOW_BIT,
        EGL_RED_SIZE,   8,
        EGL_GREEN_SIZE, 8,
        EGL_BLUE_SIZE,  8,
        EGL_DEPTH_SIZE, 0,
        EGL_NONE
    };
    const EGLint ctx_attr[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
    EGLConfig cfg;
    EGLint n = 0, fmt = 0;

    egl_down();
    g_egl.dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (g_egl.dpy == EGL_NO_DISPLAY || !eglInitialize(g_egl.dpy, NULL, NULL)) {
        LOGE("egl: no display");
        return -1;
    }
    if (!eglChooseConfig(g_egl.dpy, want, &cfg, 1, &n) || n < 1) {
        LOGE("egl: no ES2 config with an 8888 window");
        return -1;
    }
    /*
     * The window's buffers have to be in the format the config picked, and
     * the framework will not do it for us: ANativeWindow_setBuffersGeometry
     * with the config's EGL_NATIVE_VISUAL_ID is the handshake. Skipping it
     * is the classic first-EGL-app bug -- it works on the device you wrote
     * it on and shows a black surface on the next one.
     */
    eglGetConfigAttrib(g_egl.dpy, cfg, EGL_NATIVE_VISUAL_ID, &fmt);
    ANativeWindow_setBuffersGeometry(win, 0, 0, fmt);

    g_egl.surf = eglCreateWindowSurface(g_egl.dpy, cfg, win, NULL);
    if (g_egl.surf == EGL_NO_SURFACE) {
        LOGE("egl: no window surface (0x%x)", eglGetError());
        return -1;
    }
    g_egl.ctx = eglCreateContext(g_egl.dpy, cfg, EGL_NO_CONTEXT, ctx_attr);
    if (g_egl.ctx == EGL_NO_CONTEXT) {
        LOGE("egl: no context (0x%x)", eglGetError());
        return -1;
    }
    if (!eglMakeCurrent(g_egl.dpy, g_egl.surf, g_egl.surf, g_egl.ctx)) {
        LOGE("egl: cannot make current (0x%x)", eglGetError());
        return -1;
    }
    eglQuerySurface(g_egl.dpy, g_egl.surf, EGL_WIDTH, &g_egl.w);
    eglQuerySurface(g_egl.dpy, g_egl.surf, EGL_HEIGHT, &g_egl.h);
    LOGI("egl: surface %dx%d, %s", g_egl.w, g_egl.h,
         (const char *)glGetString(GL_RENDERER));
    return 0;
}

/* ===================================================================== game
 *
 * THE ENGINE RUNS ON A THREAD AND THE SURFACE PRESENTS WHAT IT PUBLISHES,
 * which is the desktop's own arrangement with the process boundary taken out.
 * On a desktop the game is one process publishing frames into a shared page
 * and the viewer is another reading it; an app is one process, so the page is
 * an allocation inside it (the engine's pc_view_local_page) and the two sides
 * are two threads. Nothing about the protocol changes: same magic, same
 * version, same seqlock, same input words.
 *
 * The engine's own main() is what starts the game -- it does the whole
 * start-up order and ends in NitroMain, which never returns -- so this does
 * not reimplement any of it. It sets the environment main() reads and calls
 * it.
 */

/*
 * EVERYTHING THE ENGINE PRINTS, WHERE SOMEBODY CAN READ IT.
 *
 * An app's stdout and stderr go to /dev/null. The port says a great deal down
 * both -- the ROM it opened, the sound driver coming up, every trap message,
 * and the fault handler's whole report -- and losing all of it is the
 * difference between a diagnosis and a guess. So the two descriptors become a
 * pipe and a thread copies it into the log, line by line.
 *
 * Line by line and not buffer by buffer, because logcat's unit is a line and
 * a report split mid-sentence across two entries is what makes people stop
 * reading logs.
 */
static void *log_pump(void *arg)
{
    int fd = (int)(intptr_t)arg;
    char line[512];
    size_t used = 0;

    for (;;) {
        char c;
        ssize_t n = read(fd, &c, 1);

        if (n <= 0) {
            if (n < 0 && errno == EINTR) {
                continue;
            }
            break;
        }
        if (c == '\n' || used == sizeof line - 1) {
            line[used] = '\0';
            if (used > 0) {
                __android_log_write(ANDROID_LOG_INFO, "platrevamp.engine", line);
                log_file_write("engine", line);
                mmo_calibrate_note_line(line);
            }
            used = 0;
            if (c != '\n') {
                line[used++] = c;
            }
        } else if (c != '\r') {
            line[used++] = c;
        }
    }
    return NULL;
}

static void log_capture_stdio(void)
{
    static int done;
    int fds[2];
    pthread_t t;

    if (done) {
        return;
    }
    done = 1;
    if (pipe(fds) != 0) {
        return;
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
    dup2(fds[1], STDOUT_FILENO);
    dup2(fds[1], STDERR_FILENO);
    close(fds[1]);
    if (pthread_create(&t, NULL, log_pump, (void *)(intptr_t)fds[0]) == 0) {
        pthread_detach(t);
    }
}

/*
 * EVERY exit() IN THIS LIBRARY LANDS HERE (-Wl,--wrap=exit, Makefile.android).
 *
 * A plain exit() runs the exit handlers of every library in the process, the
 * system's included, and an app process is never meant to: Android ends one by
 * killing it. Run that way, libinput.so's own teardown trips its UBSan check
 * under the input events still arriving (SIGABRT, "ubsan: type-mismatch", on
 * every exit from the door or the game, measured on the RG556), and before it
 * was a SIGSEGV in a system library 13 ms into the shim's exit hook.
 *
 * What the exits have to do is ours: the card flush, the offline report, the
 * shim parking the viewer -- all atexit()s in this one library, which bionic
 * files under this library's __dso_handle. So those run, by __cxa_finalize
 * on that handle; then what they print is given a moment to reach the log;
 * then the process ends with _exit and no other library's handlers at all.
 */
extern void *__dso_handle;
extern void __cxa_finalize(void *dso);

void __wrap_exit(int status) __attribute__((noreturn));
void __wrap_exit(int status)
{
    static pthread_t owner;
    static int taken;
    int i;

    if (__atomic_exchange_n(&taken, 1, __ATOMIC_ACQ_REL)) {
        /* One exit at a time. The same thread again is a handler exiting
         * from inside the first; anybody else waits for the first to end
         * the process, which is never long. */
        if (pthread_equal(owner, pthread_self())) {
            _exit(status);
        }
        for (;;) {
            pause();
        }
    }
    owner = pthread_self();
    LOGI("exit(%d): this library's exit handlers, then out", status);
    mmo_calibrate_flush();
    __cxa_finalize(&__dso_handle);
    fflush(NULL);
    /* The pump is a thread reading a pipe; the last lines are still in it. */
    for (i = 0; i < 50; i++) {
        int queued = 0;

        if (ioctl(STDERR_FILENO, FIONREAD, &queued) != 0 || queued <= 0) {
            break;
        }
        usleep(10 * 1000);
    }
    LOGI("exit(%d): done", status);
    _exit(status);
}

/* The engine, when this library has one. Weak so an APK without it still
 * runs the surface. */
extern int main(int argc, char **argv) __attribute__((weak));
extern void *pc_view_local_page(const char *name, size_t *size)
    __attribute__((weak));

/*
 * THE DESKTOP VIEWER, when it is linked in -- viewer.c compiled for this
 * target with its main renamed, over the SDL shim. It is the whole desktop
 * window: fill layout, HUD bar, chat, party, frames, trade, mail, plates,
 * theme, and it draws the game too, so when it runs, everything below that
 * touches EGL, AAudio or the page's input words stands down. Weak so an APK
 * built without the viewer objects still runs the two-quad path.
 */
extern int platrevamp_viewer_main(int argc, char **argv) __attribute__((weak));

/* The front door (mmo_frontdoor.c), when the viewer objects are linked in:
 * the launcher's login face, run on the viewer's thread before the game. */
extern int mmo_frontdoor_run(const char *art_dir, char *user, size_t ucap,
                             char *pass, size_t pcap) __attribute__((weak));
extern void mmo_frontdoor_apply(char *view_args, size_t cap)
    __attribute__((weak));
/* The package's asset manager, for the art the door draws (bg.png and the
 * wordmark travel as assets; nothing else does). */
extern void mmo_frontdoor_assets(void *mgr) __attribute__((weak));

/* The game's own frame, stopped and started again inside the engine
 * (mmo/mods/platrevamp/src/platrevamp_boot.c). Weak for the same reason as the
 * rest: an APK built without the mod objects still runs the surface. */
extern void platrevamp_mod_pause(int on) __attribute__((weak));
/* The dynamic scaler's hold (the pc_view.c patch): a backgrounded session
 * runs on the little cores with no window, and its late frames are not the
 * picture's to answer for. Weak for the same reason as the pause. */
extern void pc_view_hd_hold(int on) __attribute__((weak));

static void engine_go(struct android_app *app);
static void engine_env(struct android_app *app);

static int g_viewer_started;
/* Set by the engine's thread when main() has returned, which is the port
 * having run its own exit -- the card flushed, the report written. */
static volatile int g_engine_done;

static int viewer_on(void)
{
    static int v = -1;

    if (v < 0) {
        const char *e = getenv("PLATREVAMP_NO_VIEWER");

        v = (platrevamp_viewer_main != NULL
             && !(e != NULL && e[0] != '\0' && e[0] != '0')) ? 1 : 0;
    }
    return v;
}

#define VIEW_CHAN "platrevamp"

static struct platrevamp_view_shm *g_page;
static pthread_t g_engine;
static int g_engine_started;
static char g_rom[512];
static char g_savedir[512];

/*
 * WHERE THE CARTRIDGE IS, and this is the first half of 4.6's answer rather
 * than a development shortcut. externalDataPath is the app's OWN directory on
 * external storage -- /sdcard/Android/data/<pkg>/files -- which needs no
 * permission from the app and no All Files Access, and which a person can
 * reach with any file manager or `adb push`. internalDataPath is the fallback
 * and is where saves and the log go.
 */
static int find_rom(struct android_app *app)
{
    static const char *kNames[] = {
        "pokeplatinum.us.nds", "platinum.nds", "rom.nds", NULL
    };
    const char *dirs[2];
    int d, i;

    dirs[0] = app->activity->externalDataPath;
    dirs[1] = app->activity->internalDataPath;
    /* WHERE THE APP'S OWN FILES ARE, said once so the rest of the client can
     * stop being handed it. The ROM, the theme, the fonts and now the sound
     * packages all live here, and the front door is a separate translation
     * unit with no ANativeActivity of its own to ask. */
    if (dirs[0] != NULL) {
        setenv("PLATREVAMP_EXTERNAL_DIR", dirs[0], 1);
    }
    /* And the private one, for what must not be reachable by another app:
     * a downloaded update waits there between being proved and being
     * streamed to the installer, and the installer's verdict is written
     * there by the activity (mmo_update_notice.c). */
    if (dirs[1] != NULL) {
        setenv("PLATREVAMP_INTERNAL_DIR", dirs[1], 1);
    }
    /* THE CHOSEN CARTRIDGE FIRST. The front door saves a path the player
     * picked (launcher.cfg's `rom`, the desktop's own key) and hands it down
     * as PLATREVAMP_ROM; platrevamp.env may also set it for a bench run. The fixed
     * names below stay as the fallback the adb-push workflow has always
     * used. */
    {
        const char *pick = getenv("PLATREVAMP_ROM");

        if (pick != NULL && pick[0] != '\0') {
            int fd = -1;
            struct stat st;
            int ok;

            /* A picked document arrives as /proc/self/fd/N, and access() is
             * the WRONG question to ask about one: it checks path
             * permissions on the FUSE target, which is exactly what a SAF
             * grant does not give. The fd itself is the permission, so the
             * fd is what gets checked. */
            if (sscanf(pick, "/proc/self/fd/%d", &fd) == 1) {
                ok = fstat(fd, &st) == 0 && S_ISREG(st.st_mode);
                if (ok) {
                    /* The engine will fopen this path, which re-walks the
                     * magic link. Prove the reopen works HERE, where a
                     * failure can still be said in one line naming the leg
                     * that dropped -- not discovered as a read error deep in
                     * the loader. */
                    FILE *probe = fopen(pick, "rb");

                    if (probe != NULL) {
                        fclose(probe);
                    } else {
                        LOGE("rom: fd %d is live but reopening %s failed",
                             fd, pick);
                        ok = 0;
                    }
                }
            } else {
                ok = access(pick, R_OK) == 0;
            }
            if (ok) {
                snprintf(g_rom, sizeof g_rom, "%s", pick);
                LOGI("rom: %s (chosen)", g_rom);
                return 0;
            }
            LOGE("rom: PLATREVAMP_ROM=%s is set but not usable", pick);
        }
    }
    for (d = 0; d < 2; d++) {
        if (dirs[d] == NULL) {
            continue;
        }
        for (i = 0; kNames[i] != NULL; i++) {
            snprintf(g_rom, sizeof g_rom, "%s/%s", dirs[d], kNames[i]);
            if (access(g_rom, R_OK) == 0) {
                LOGI("rom: %s", g_rom);
                return 0;
            }
        }
        LOGI("rom: nothing named pokeplatinum.us.nds in %s", dirs[d]);
    }
    g_rom[0] = '\0';
    return -1;
}

/*
 * KNOBS, FROM THE DEVICE, WITHOUT A REBUILD.
 *
 * The port is driven almost entirely by PC_* environment variables and an app
 * has no command line, so a file in the app's own external directory is the
 * command line: one KEY=VALUE a line, blank lines and # comments ignored.
 * `adb push` or any file manager can put one there.
 *
 * Applied BEFORE the defaults below, and the defaults use setenv(..., 0), so
 * anything the file names wins -- which is the point. PC_VIEW is the exception
 * and is forced, because this process is the only reader and the name is not
 * a preference.
 */
/*
 * THE PACKAGES THE DEVICE COMPOSED FOR ITSELF, DIGESTED. Nothing outside the
 * app can read what its composers wrote (the storage layer gives their
 * folders the app's own group), so a question like "is the soundtrack this
 * phone composed the same bytes the desktop composes" had no way to be
 * asked. PLATREVAMP_MODS_DIGEST=1 answers it: after the front door has run
 * its composers, every file under mods/ is walked and its sha256, size and
 * path go to mods-digest.txt beside the log, which adb can read. A
 * development knob; off, nothing here runs.
 */
static void mods_digest_walk(const char *root, const char *rel, FILE *out)
{
    char path[1024];
    DIR *d;
    struct dirent *e;

    snprintf(path, sizeof path, "%s%s%s", root, rel[0] ? "/" : "", rel);
    d = opendir(path);
    if (d == NULL) {
        return;
    }
    while ((e = readdir(d)) != NULL) {
        char sub[1024];
        struct stat st;

        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) {
            continue;
        }
        snprintf(sub, sizeof sub, "%s%s%s", rel, rel[0] ? "/" : "", e->d_name);
        snprintf(path, sizeof path, "%s/%s", root, sub);
        if (stat(path, &st) != 0) {
            continue;
        }
        if (S_ISDIR(st.st_mode)) {
            mods_digest_walk(root, sub, out);
        } else if (S_ISREG(st.st_mode)) {
            static unsigned char buf[65536];
            mmo_sha256_ctx c;
            u8 dg[MMO_SHA256_DIGEST];
            FILE *f = fopen(path, "rb");
            size_t n;
            int i;

            if (f == NULL) {
                continue;
            }
            mmo_sha256_init(&c);
            while ((n = fread(buf, 1, sizeof buf, f)) > 0) {
                mmo_sha256_update(&c, buf, n);
            }
            fclose(f);
            mmo_sha256_final(&c, dg);
            for (i = 0; i < MMO_SHA256_DIGEST; i++) {
                fprintf(out, "%02x", dg[i]);
            }
            fprintf(out, " %lld %s\n", (long long)st.st_size, sub);
        }
    }
    closedir(d);
}

static void mods_digest(const char *ext)
{
    const char *e = getenv("PLATREVAMP_MODS_DIGEST");
    char root[600], outp[600];
    FILE *out;

    if (e == NULL || e[0] == '\0' || e[0] == '0' || ext == NULL) {
        return;
    }
    snprintf(root, sizeof root, "%s/mods", ext);
    snprintf(outp, sizeof outp, "%s/mods-digest.txt", ext);
    out = fopen(outp, "w");
    if (out == NULL) {
        return;
    }
    mods_digest_walk(root, "", out);
    fclose(out);
    LOGI("mods: digest written to %s", outp);
}

static void engine_env_file(const char *dir)
{
    char path[512];
    char line[512];
    FILE *f;

    if (dir == NULL) {
        return;
    }
    snprintf(path, sizeof path, "%s/platrevamp.env", dir);
    f = fopen(path, "r");
    if (f == NULL) {
        return;
    }
    LOGI("env: reading %s", path);
    while (fgets(line, sizeof line, f) != NULL) {
        char *eq;
        size_t n;

        /* The line's end, AND a carriage return before it. This file is
         * written by hand, often on a Windows PC and pushed over a cable,
         * and a CRLF `PC_HD3D=3` used to set "3\r" -- not a value the
         * engine's parser accepts, so the session ended at boot. Every other
         * value carried the same byte. */
        n = strcspn(line, "\n");
        line[n] = '\0';
        if (n > 0 && line[n - 1] == '\r') {
            line[--n] = '\0';
        }
        if (line[0] == '#' || line[0] == '\0') {
            continue;
        }
        eq = strchr(line, '=');
        if (eq == NULL) {
            continue;
        }
        *eq = '\0';
        setenv(line, eq + 1, 1);
        LOGI("env: %s=%s", line, eq + 1);
    }
    fclose(f);
}

static void *engine_thread(void *arg)
{
    char arg0[] = "pokeplatinum";
    char *argv[2];

    (void)arg;
    argv[0] = arg0;
    argv[1] = NULL;
    LOGI("engine: entering main()");
    main(1, argv);
    LOGE("engine: main() returned -- the game has stopped");
    g_engine_done = 1;
    return NULL;
}

/*
 * WHERE IS IT STUCK? -- and the answer has to come from the ENGINE's thread.
 *
 * The port has a boot watchdog of its own: PC_BOOT_WATCHDOG=N arms alarm(N)
 * and its SIGALRM handler prints the program counter and a stack. On a
 * process with one thread that is the whole story. Here it is not: a signal
 * from alarm() goes to whichever thread the kernel picks, and the first time
 * this was tried it picked the glue thread and printed a stack sitting in
 * epoll_wait -- true, and about the wrong thread.
 *
 * pthread_kill names the thread. So PC_ANDROID_STALLDUMP=N waits N seconds
 * and, if the engine still has not published a frame, delivers SIGALRM to the
 * engine thread, where the port's own handler runs on the stack that is
 * actually stuck. Set PC_BOOT_WATCHDOG to something large in the same file so
 * the handler is installed but alarm() never beats this to it.
 */
static void *stall_watch(void *arg)
{
    int secs = (int)(intptr_t)arg;
    struct platrevamp_view_shm *p;
    struct timespec ts;

    ts.tv_sec = secs;
    ts.tv_nsec = 0;
    nanosleep(&ts, NULL);
    p = pc_view_local_page != NULL ? pc_view_local_page(VIEW_CHAN, NULL) : NULL;
    if (p != NULL && p->seq != 0) {
        LOGI("stall: %u frames published by %ds, nothing to report", p->seq,
             secs);
        return NULL;
    }
    LOGE("stall: no frame published in %ds -- asking the engine thread where"
         " it is", secs);
    pthread_kill(g_engine, SIGALRM);
    return NULL;
}

/*
 * THE VIEWER THREAD IS THE DESKTOP PROGRAM, argv and all. The channel is the
 * one PC_VIEW names, the theme rides in the app's own external directory
 * (push the extracted retail theme to <external>/theme and the window is the
 * themed desktop one; without it, the primitive look), F12 screenshots land
 * beside the log, and PLATREVAMP_VIEW_ARGS in platrevamp.env appends whatever a
 * desktop command line would take -- which is how an app with no command
 * line is given one.
 */
static void *viewer_thread(void *arg)
{
    static char theme[560], shots[520];
    static char extra[512], setargs[128];
    static char *argv[32];
    struct android_app *app = arg;
    const char *ext = app->activity->externalDataPath;
    int argc = 0, rc, offline = 0;

    /*
     * THE FRONT DOOR, FIRST. The desktop shows the login face before any
     * game exists, and so does the app: the door runs on this thread, over
     * the same renderer the viewer takes over afterwards, and only when it
     * has an answer does the engine boot. Credentials already in the
     * environment (platrevamp.env, a scripted run) are that answer given ahead
     * of time, so the door steps aside -- which is also what keeps every
     * headless drive working unchanged.
     */
    {
        const char *have = getenv("PLATREVAMP_USER");
        const char *sess = getenv("PLATREVAMP_SESSION");
        int session_on = sess == NULL || sess[0] == '\0' || sess[0] != '0';

        if (mmo_frontdoor_run != NULL && session_on
            && (have == NULL || have[0] == '\0')) {
            static char fd_user[64], fd_pass[64];
            char art[560];

            snprintf(art, sizeof art, "%s/launcher",
                     ext != NULL ? ext : "");
            if (mmo_frontdoor_assets != NULL)
                mmo_frontdoor_assets(app->activity->assetManager);
            int door = mmo_frontdoor_run(art, fd_user, sizeof fd_user,
                                         fd_pass, sizeof fd_pass);

            if (door == 1) {
                LOGI("front door: exit");
                exit(0);
            }
            if (door == 2) {
                /* PLAY OFFLINE. The door has already named the save, the
                 * clock and the recording and said there is no session
                 * (mmo_frontdoor_launch.c); there is no account to hand
                 * over, and the game is the port with its own file. */
                LOGI("front door: playing offline");
                offline = 1;
            } else {
                LOGI("front door: playing as %s%s", fd_user,
                     fd_pass[0] == '\0' ? " (saved sign-in)" : "");
                setenv("PLATREVAMP_USER", fd_user, 1);
                setenv("PLATREVAMP_PASS", fd_pass, 1);
            }
        }
    }
    mods_digest(ext);
    /* The settings become the game's environment and the window's rows, the
     * way the desktop plan pushes them -- after the door, so what was just
     * saved is what applies, and on scripted runs too. platrevamp.env still
     * wins where it names the same knob. */
    setargs[0] = '\0';
    if (mmo_frontdoor_apply != NULL) {
        mmo_frontdoor_apply(setargs, sizeof setargs);
    }
    engine_go(app);

    argv[argc++] = "platrevamp-view";
    argv[argc++] = VIEW_CHAN;
    /* The desktop plan's rule: no server behind the window, so no chat box
     * and none of the bar's screens that need one (viewer.c --offline). */
    if (offline)
        argv[argc++] = "--offline";
    argv[argc++] = "--fullscreen";
    argv[argc++] = "--wait";
    argv[argc++] = "600000";
    if (ext != NULL) {
        snprintf(theme, sizeof theme, "%s/theme", ext);
        snprintf(shots, sizeof shots, "%s", ext);
        argv[argc++] = "--theme";
        argv[argc++] = theme;
        argv[argc++] = "--shots";
        argv[argc++] = shots;
    }
    if (setargs[0] != '\0') {
        char *p;

        for (p = strtok(setargs, " "); p != NULL && argc < 27;
             p = strtok(NULL, " ")) {
            argv[argc++] = p;
        }
    }
    /* Last, so a hand-written row overrides the settings' spelling of it. */
    {
        const char *e = getenv("PLATREVAMP_VIEW_ARGS");

        if (e != NULL && e[0] != '\0') {
            char *p;

            snprintf(extra, sizeof extra, "%s", e);
            for (p = strtok(extra, " "); p != NULL && argc < 31;
                 p = strtok(NULL, " ")) {
                argv[argc++] = p;
            }
        }
    }
    argv[argc] = NULL;

    /* The door is behind us (or was never shown), so the glass is the
     * game's now and the drawn pad may come up on a device that needs it.
     * sdlshim_android.h says why it was down until this line. */
    mmo_sdlshim_pad_enable(1);
    LOGI("viewer: starting the desktop window (%d args)", argc);
    rc = platrevamp_viewer_main(argc, argv);
    /* The game exiting parks or closes this thread first: the shim's exit
     * hook runs ahead of the GL driver's own destructors (see
     * SDL_CreateRenderer), which is what makes a dead session an exit and
     * not a segfault in libGLES_mali. */
    LOGE("viewer: the window closed (rc %d) -- the session ends with it", rc);
    return NULL;
}

static void viewer_start(struct android_app *app)
{
    pthread_t t;

    if (g_viewer_started || !viewer_on()) {
        return;
    }
    if (app->activity->externalDataPath != NULL) {
        setenv("PLATREVAMP_VIEW_LOG_DIR", app->activity->externalDataPath, 0);
        /* The no-theme fallback face: DejaVu pushed beside the theme. An
         * Android app has no distribution fonts, and FreeType with no face
         * is a window with no words. */
        {
            char face[560];

            snprintf(face, sizeof face, "%s/fonts/DejaVuSans.ttf",
                     app->activity->externalDataPath);
            setenv("PLATREVAMP_UI_FONT", face, 0);
        }
    }
    g_viewer_started = 1;
    if (pthread_create(&t, NULL, viewer_thread, app) == 0) {
        pthread_detach(t);
    } else {
        LOGE("viewer: pthread_create failed");
        g_viewer_started = 0;
    }
}

static void engine_start(struct android_app *app)
{
    static int booted;

    if (booted || main == NULL) {
        if (main == NULL) {
            LOGI("engine: no game in this library");
        }
        return;
    }
    booted = 1;
    log_open_file(app->activity->externalDataPath != NULL
                      ? app->activity->externalDataPath
                      : app->activity->internalDataPath);

    engine_env_file(app->activity->externalDataPath);
    engine_env_file(app->activity->internalDataPath);

    /* Both threads print; catch it all from here on, not from the engine's
     * own thread, so the viewer's first lines are not lost to /dev/null. */
    log_capture_stdio();

    /* The memory map, beside the log: a fault report's eip is unreadable
     * without it, and nothing outside the process may read /proc on a
     * release Android. Written once; the library load addresses do not move
     * after this. */
    if (app->activity->externalDataPath != NULL) {
        char path[560];
        FILE *in, *out;

        snprintf(path, sizeof path, "%s/maps.txt",
                 app->activity->externalDataPath);
        in = fopen("/proc/self/maps", "r");
        out = in != NULL ? fopen(path, "w") : NULL;
        if (in != NULL && out != NULL) {
            char line[512];

            while (fgets(line, sizeof line, in) != NULL) {
                fputs(line, out);
            }
        }
        if (in != NULL) {
            fclose(in);
        }
        if (out != NULL) {
            fclose(out);
        }
    }

    /* Where the token and launcher.cfg live: the desktop keeps them under
     * the config home, so point that inside the sandbox and both sides of
     * the client (token.c here, the mod's mint on a password login) agree
     * on the same file.
     *
     * AHEAD OF THE CARTRIDGE SCAN, because the scan is allowed to fail and
     * the run where it does is a first run: no cartridge yet, the door up,
     * and the player about to choose one. This block used to sit after the
     * scan, on the path that survived it, so on exactly that run nothing
     * ever pointed the config home into the sandbox -- and with neither
     * XDG_CONFIG_HOME nor a home of its own, mmo_plat_config_home either
     * refuses (and fd_settings_save returns without a word) or names a
     * directory outside the sandbox that the app cannot write. Either way
     * the cartridge the player had just chosen and the sign-in they had
     * just given were gone by the next launch. The one launch that needs
     * these files most was the one launch without them. */
    if (app->activity->internalDataPath != NULL) {
        /* CREATED HERE, NOT ASSUMED. The framework makes this directory
         * lazily, for apps that ask through Context.getFilesDir() -- which a
         * C app never does. On a fresh install it does not exist, and every
         * write under it -- the settings, the sign-in token, the cartridge
         * choice -- failed SILENTLY: the player picked a rom, watched the
         * face go green, logged in, and booted into a game that had never
         * heard of it, then retyped a password the token save had also
         * dropped. One mkdir ends the whole family. */
        if (mkdir(app->activity->internalDataPath, 0700) != 0
            && errno != EEXIST) {
            LOGE("config: cannot create %s: %s",
                 app->activity->internalDataPath, strerror(errno));
        }
        setenv("XDG_CONFIG_HOME", app->activity->internalDataPath, 0);
    }

    /* SCANNED BEFORE THE DOOR, AND AGAIN AFTER IT. The door now carries a
     * cartridge picker (mmo_frontdoor.c), so a player with no ROM can supply
     * one without leaving the app -- and the file that was not there when
     * this ran is there by the time the door closes. engine_go asks again. */
    if (find_rom(app) != 0) {
        LOGE("engine: no cartridge. Put one at");
        LOGE("engine:   %s/pokeplatinum.us.nds",
             app->activity->externalDataPath
                 ? app->activity->externalDataPath : "(no external dir)");
        LOGE("engine: the surface stays up so this is readable rather than a"
             " crash.");
        /* The window still opens: its message screen is the readable form
         * of this failure, where logcat is not a thing a player has. */
        viewer_start(app);
        return;
    }
    /* Paced by the game's own clock, not by this thread's swap: the two are
     * separate on purpose, so a dropped picture never slows the game down. */
    engine_env(app);
    viewer_start(app);
    if (!viewer_on()) {
        /* No viewer, no front door: the old path boots the engine now. */
        engine_go(app);
    }
}

/*
 * WHAT THE ENGINE'S PROCESS ENVIRONMENT MUST SAY, in one place, because it
 * used to sit inline on the boot path -- AFTER the no-cartridge early return.
 * A cartridge supplied through the door then hit the other path: engine_go's
 * re-scan filled g_rom, the thread started, and the engine -- which reads
 * PC_ROM, not g_rom -- fell back to build/rom/, said so once into a log, and
 * quit. The window kept drawing NO CHANNEL, three fixed legs upstream of an
 * unset variable. Both starters call this now, and it is idempotent because
 * every setenv in it always was (flag 0).
 */
static void engine_env(struct android_app *app)
{
    snprintf(g_savedir, sizeof g_savedir, "%s/save.bin",
             app->activity->internalDataPath);
    setenv("PC_ROM", g_rom, 0);
    setenv("PC_SAVE", g_savedir, 0);
    /* Paced by the game's own clock, not by this thread's swap: the two are
     * separate on purpose, so a dropped picture never slows the game down. */
    setenv("PC_PACE", "1", 0);
    /* The twelve this device has always drawn, not the desktop's forty-eight
     * (entity.h). Forty-eight cost the desktop about 1.4 ms a frame unpaced,
     * and on a CPU several times slower that is most of this device's ~4.8 ms
     * of slack at hd3d 2 (2026-09-12); what one costs here is not measured
     * yet, and until it is the handheld keeps the crowd it was measured
     * with. platrevamp.env beats it (PLATREVAMP_VISIBLE_PLAYERS,
     * src/client.c). */
    setenv("PLATREVAMP_VISIBLE_PLAYERS", "12", 0);
    /* THE CHANNEL IS PART OF THIS OR THE FIX WAS HALF A FIX. The first split
     * moved only the rom and the save here, and a cartridge supplied through
     * the door then booted an engine with PC_VIEW unset: not hung, RUNNING,
     * at the title screen, publishing to nowhere, while the viewer said NO
     * CHANNEL NAMED 'platrevamp' -- the exact screen the missing PC_ROM had
     * produced, for the next variable down. Everything the engine's process
     * needs lives here now, so there is no second half to forget. */
    setenv("PC_VIEW", VIEW_CHAN, 1);
    /* The desktop launcher sets this when a player presses Play; this app IS
     * the play button, so a session is the default and platrevamp.env can still
     * say 0 to boot the bare port. Credentials come from the front door, or
     * ride the same file (PLATREVAMP_USER / PLATREVAMP_PASS), or the stored token
     * when neither names a password. */
    setenv("PLATREVAMP_SESSION", "1", 0);
    /* The worker pool, sized to the device's BIG cores rather than to the
     * engine's cpus-minus-two: measured on the RG556 at hd3d 2, six and four
     * hold the same frame rate, but six lands two workers on the little cores
     * and the worst frame goes from 22 ms to 50 -- the tail is what a player
     * feels. Four was a constant here for two weeks and is now what the
     * rules answer for four big cores of eight (mmo_device_rules.c); a
     * two-core tablet gets one and a phone with two A76s gets two.
     * platrevamp.env overrides. */
    {
        struct mmo_device_defaults d;
        char buf[8];

        mmo_device_defaults(&d);
        snprintf(buf, sizeof buf, "%d", d.threads);
        setenv("PC_THREADS", buf, 0);
    }
    /* The pacer's five-second verdicts, which are what the calibration
     * reads (mmo_calibrate.c). One line every 300 frames into a log the
     * app writes anyway. */
    setenv("PC_TRACE_PACE", "1", 0);
    /* Whatever decided PC_HD3D -- the door, the file, platrevamp.env -- this
     * is the level the session is measured at. */
    if (getenv("PC_HD3D") != NULL) {
        mmo_calibrate_session_level(atoi(getenv("PC_HD3D")));
    }
}

/* The game's own threads, started when the account question is settled: by
 * the front door on the viewer's thread, or immediately when the viewer (and
 * so the door) is off. */
static void engine_go(struct android_app *app)
{
    int keep = 0;

    if (g_engine_started || main == NULL) {
        return;
    }
    /* The door may have installed one since the first scan. */
    if (g_rom[0] == '\0' && find_rom(app) != 0) {
        LOGE("engine: still no cartridge; the window says so");
        return;
    }
    engine_env(app);
    /*
     * The overworld once a vblank and the sun's shadow, as the desktop's
     * front door defaults -- the FALLBACKS, for a run with no door (a
     * scripted boot, the viewer off). Set HERE, after the door, and never in
     * engine_env: that one also runs before the door opens, and set there
     * with no overwrite they beat the door's own rows, which set the same
     * variables with no overwrite too (mmo_frontdoor_apply) -- measured
     * 2026-10-22 on the emulator, a file saying `light soft` and
     * `field-hz 30` ran full and 60. platrevamp.env beats all three
     * (PC_FIELD_HZ, pc/src/pc_tick.c; PC_GPU3D_LIGHT, pc/src/pc_gpu3d_gl.c).
     */
    setenv("PC_FIELD_HZ", "60", 0);
    setenv("PC_GPU3D_LIGHT", "full", 0);
    /*
     * THE 3D LAYER STAYS ON THE GPU when the window can combine it
     * (sdlshim_android.h, the engine's pc_gpu3d_gl.h keep mode): the
     * producer is asked for before the engine's first frame, and only when
     * the shim's combine program compiled on this display -- a device that
     * cannot present this way gets the readback path it had. platrevamp.env's
     * PC_GPU3D still wins, so soft can be asked for by hand.
     */
    if (viewer_on() && pc_gpu3d_gl_keep != NULL
        && pc_gpu2d_hd3d_record != NULL && mmo_sdlshim_hd3d_ready()) {
        pc_gpu3d_gl_keep(1);
        pc_gpu2d_hd3d_record(1);
        setenv("PC_GPU3D", "gl", 0);
        keep = 1;
        LOGI("engine: the 3D layer stays on the GPU (keep mode)");
    } else {
        /*
         * KEEP MODE REFUSED IS NOT LIGHTING REFUSED. The lit program is the
         * gl producer's alone, and the engine reads an unset PC_GPU3D as the
         * software rasterizer -- so a display whose combine program did not
         * compile drew the DS's lighting under every lit row, and nothing
         * said so. The door states gl for a lit row already
         * (mmo_frontdoor_apply); this is the same rule for a run with no
         * door, where the fallback above is `full`. No overwrite, so an
         * explicit PC_GPU3D=soft still wins, and gl that cannot get a
         * context says why and stays soft (pc_gpu3d_gl_select). The frames
         * come back through the readback, which costs a copy a frame that
         * keep mode saves; the lighting the row asked for is worth it.
         */
        const char *lv = getenv("PC_GPU3D_LIGHT");

        if (lv != NULL && lv[0] != '\0' && strcmp(lv, "vanilla") != 0) {
            setenv("PC_GPU3D", "gl", 0);
        }
    }
    LOGI("engine: PC_GPU3D=%s, PC_GPU3D_LIGHT=%s (%s)",
         getenv("PC_GPU3D") != NULL ? getenv("PC_GPU3D") : "-",
         getenv("PC_GPU3D_LIGHT") != NULL ? getenv("PC_GPU3D_LIGHT") : "-",
         keep ? "keep mode asked" : "readback");
    g_engine_started = 1;
    if (pthread_create(&g_engine, NULL, engine_thread, app) != 0) {
        LOGE("engine: pthread_create failed");
        g_engine_started = 0;
        return;
    }
    if (getenv("PC_ANDROID_STALLDUMP") != NULL) {
        pthread_t t;
        intptr_t secs = atoi(getenv("PC_ANDROID_STALLDUMP"));

        if (secs > 0 && pthread_create(&t, NULL, stall_watch, (void *)secs) == 0) {
            pthread_detach(t);
        }
    }
}

/* The page appears when the engine has published once; until then, NULL. */
static struct platrevamp_view_shm *page(void)
{
    if (g_page == NULL && pc_view_local_page != NULL) {
        struct platrevamp_view_shm *p = pc_view_local_page(VIEW_CHAN, NULL);

        if (p != NULL && p->magic == PLATREVAMP_VIEW_MAGIC) {
            if (p->version != PLATREVAMP_VIEW_VERSION) {
                LOGE("page: version %u, this viewer speaks %u", p->version,
                     PLATREVAMP_VIEW_VERSION);
                return NULL;
            }
            g_page = p;
            /* Say a viewer is here, or the game treats every frame as a
             * headless one and a scripted run stays scripted. */
            p->in_viewer_pid = (uint32_t)getpid();
            p->in_quit = 0;
            LOGI("page: attached, %ux%u", p->width, p->height);
        }
    }
    return g_page;
}

/* ==================================================================== pixels
 *
 * Two textures, one per DS screen, and a quad each. Nearest filtering and an
 * integer scale: a DS pixel is a square of device pixels or it is wrong.
 *
 * The page holds 0x00RRGGBB in a uint32_t, which on a little-endian machine
 * is the bytes B,G,R,0 -- so GL_RGBA reads it channel-swapped and the shader
 * puts it back with .bgr. Uploading is one glTexSubImage2D per screen per
 * published frame; a frame the game did not republish is not re-uploaded.
 */
static GLuint g_tex[2];
static GLuint g_prog;
static GLint g_uPos, g_uTex;
static uint32_t g_seen_seq;
static uint32_t g_tex_w, g_tex_h;

static const char kVert[] =
    "attribute vec2 a_pos;\n"
    "attribute vec2 a_uv;\n"
    "uniform vec4 u_rect;\n"   /* x, y, w, h in clip space */
    "varying vec2 v_uv;\n"
    "void main() {\n"
    "  v_uv = a_uv;\n"
    "  gl_Position = vec4(u_rect.xy + a_pos * u_rect.zw, 0.0, 1.0);\n"
    "}\n";

static const char kFrag[] =
    "precision mediump float;\n"
    "varying vec2 v_uv;\n"
    "uniform sampler2D u_tex;\n"
    "void main() {\n"
    "  gl_FragColor = vec4(texture2D(u_tex, v_uv).bgr, 1.0);\n"
    "}\n";

static GLuint compile(GLenum type, const char *src)
{
    GLuint s = glCreateShader(type);
    GLint ok = 0;

    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetShaderInfoLog(s, sizeof log, NULL, log);
        LOGE("gl: shader: %s", log);
    }
    return s;
}

static void gl_up(void)
{
    int i;

    g_prog = glCreateProgram();
    glAttachShader(g_prog, compile(GL_VERTEX_SHADER, kVert));
    glAttachShader(g_prog, compile(GL_FRAGMENT_SHADER, kFrag));
    glBindAttribLocation(g_prog, 0, "a_pos");
    glBindAttribLocation(g_prog, 1, "a_uv");
    glLinkProgram(g_prog);
    g_uPos = glGetUniformLocation(g_prog, "u_rect");
    g_uTex = glGetUniformLocation(g_prog, "u_tex");

    glGenTextures(2, g_tex);
    for (i = 0; i < 2; i++) {
        glBindTexture(GL_TEXTURE_2D, g_tex[i]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    g_tex_w = g_tex_h = 0;
    g_seen_seq = 0;
}

/*
 * WHERE THE TWO SCREENS GO. 4.7.
 *
 * The panel is 1920x1080 LANDSCAPE and asking for portrait does not change it
 * (SETTLED 12), so the console's stacked pair is the wrong shape for this
 * glass: two DS screens above one another are 4:6, and a 16:9 surface that
 * fits them can only use a seventh of itself. Measured on the device before
 * this task: the game drew into 510x766 of 1920x1080, 18.8% of the area.
 *
 * The scale is an INTEGER in every layout, because a DS pixel is a square of
 * device pixels or it is wrong, and the filter stays NEAREST for the same
 * reason. Three fit:
 *
 *   stack   both at 2x, one above the other       512x768   18.8% of the glass
 *   side    both at 3x, side by side             1536x576   42.7%
 *   big     upper at 5x beside lower at 2x       1792x960   82.9%
 *
 * `big` is the default, and the reason is that a player looks at the upper
 * screen. Platinum draws the world there and puts the Poketch, the bag and
 * the menus on the lower one, so equal screens spend half the glass on the
 * half nobody watches. `big` gives the upper screen 1280x960 -- 1.67x `side`
 * linearly, 2.5x what was here -- and leaves the lower at 512x384, which is
 * not a demotion: it is exactly the size BOTH screens were before this task.
 *
 * THE LOSERS, for the record. `side` is the layout the plan expected to win
 * and it is the balanced one, equal screens at 768x576; it stays selectable
 * because a player who lives on the touch screen may want it big, and it
 * costs the upper screen 40% of its width to get there. `stack` keeps the
 * console's own arrangement and that is its entire case -- it is here so a
 * player who wants it does not need a rebuild.
 *
 * `PLATREVAMP_LAYOUT=big|side|stack` picks, and platrevamp.env is where an app that
 * has no command line reads it from.
 *
 * THE SCALES ARE SEARCHED, NOT WRITTEN DOWN, because the frame is not always
 * 256x192 -- --hd3d widens it, and a hardcoded 5 would then not fit.
 */
enum { LAYOUT_BIG = 0, LAYOUT_SIDE, LAYOUT_STACK };

struct layout {
    int x[2], y[2], w[2], h[2];    /* [0] the upper screen, [1] the lower */
};

static int layout_mode(void)
{
    static int mode = -1;
    const char *s;

    if (mode >= 0) {
        return mode;
    }
    mode = LAYOUT_BIG;
    s = getenv("PLATREVAMP_LAYOUT");
    if (s != NULL) {
        if (strcmp(s, "side") == 0) {
            mode = LAYOUT_SIDE;
        } else if (strcmp(s, "stack") == 0) {
            mode = LAYOUT_STACK;
        } else if (strcmp(s, "big") != 0) {
            LOGI("layout: PLATREVAMP_LAYOUT=%s is not big|side|stack, using big",
                 s);
        }
    }
    LOGI("layout: %s", mode == LAYOUT_BIG ? "big" :
                       mode == LAYOUT_SIDE ? "side" : "stack");
    return mode;
}

/* Both screens in surface pixels, y measured DOWN from the top edge -- which
 * is the touch events' own convention, so the pen can use these rects as they
 * are. */
static void layout_rects(int sw, int sh, uint32_t fw, uint32_t fh,
                         struct layout *out)
{
    int w = (int)fw, h = (int)fh;
    int st = 1, sb = 1;

    memset(out, 0, sizeof(*out));
    if (w <= 0 || h <= 0 || sw <= 0 || sh <= 0) {
        return;
    }

    switch (layout_mode()) {
    case LAYOUT_STACK:
        while ((st + 1) * w <= sw && (st + 1) * h * 2 <= sh) {
            st++;
        }
        sb = st;
        out->w[0] = out->w[1] = st * w;
        out->h[0] = out->h[1] = st * h;
        out->x[0] = out->x[1] = (sw - st * w) / 2;
        out->y[0] = (sh - st * h * 2) / 2;
        out->y[1] = out->y[0] + st * h;
        return;

    case LAYOUT_SIDE:
        while ((st + 1) * w * 2 <= sw && (st + 1) * h <= sh) {
            st++;
        }
        sb = st;
        break;

    default:
        /* The largest upper that still leaves room for a lower beside it,
         * then the largest lower that fits in what is left. */
        while ((st + 1) * w + w <= sw && (st + 1) * h <= sh) {
            st++;
        }
        while ((sb + 1) <= st && st * w + (sb + 1) * w <= sw
               && (sb + 1) * h <= sh) {
            sb++;
        }
        break;
    }

    /* Side by side: the upper on the left, the lower -- the touch screen --
     * on the right, under the hand that reaches for it. Each is centred
     * vertically in its own right, which keeps a small lower screen level
     * with the middle of a large upper one rather than hung off its top. */
    out->w[0] = st * w;
    out->h[0] = st * h;
    out->w[1] = sb * w;
    out->h[1] = sb * h;
    out->x[0] = (sw - (st + sb) * w) / 2;
    out->x[1] = out->x[0] + st * w;
    out->y[0] = (sh - out->h[0]) / 2;
    out->y[1] = (sh - out->h[1]) / 2;
}

static void draw_screen(int which, float cx, float cy, float cw, float ch)
{
    static const GLfloat pos[] = { 0,0, 1,0, 0,1, 1,1 };
    static const GLfloat uv[]  = { 0,1, 1,1, 0,0, 1,0 };
    GLfloat rect[4];

    /* a_pos is 0..1; u_rect maps it to a clip-space box. */
    rect[0] = cx; rect[1] = cy; rect[2] = cw; rect[3] = ch;
    glUniform4fv(g_uPos, 1, rect);
    glBindTexture(GL_TEXTURE_2D, g_tex[which]);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, pos);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 0, uv);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

/* Is there a frame to draw at all? Asked before the clear, so a run with no
 * cartridge shows the moving colour rather than a black rectangle that looks
 * exactly like a hang. */
static int present_game_ready(void)
{
    struct platrevamp_view_shm *p = page();

    return p != NULL && p->seq != 0 && p->width != 0 && p->height != 0;
}

/* Returns 1 if it drew the game, 0 if there was nothing to draw. */
static int present_game(void)
{
    struct platrevamp_view_shm *p = page();
    uint32_t seq, w, h;
    struct layout lay;
    int i;

    if (p == NULL) {
        return 0;
    }
    seq = __atomic_load_n(&p->seq, __ATOMIC_ACQUIRE);
    w = p->width;
    h = p->height;
    if (w == 0 || h == 0 || w > PLATREVAMP_VIEW_WIDE_MAX * PLATREVAMP_VIEW_HD_MAX) {
        return 0;
    }

    glUseProgram(g_prog);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glActiveTexture(GL_TEXTURE0);
    glUniform1i(g_uTex, 0);

    if (w != g_tex_w || h != g_tex_h) {
        for (i = 0; i < 2; i++) {
            glBindTexture(GL_TEXTURE_2D, g_tex[i]);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (GLsizei)w, (GLsizei)h, 0,
                         GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        }
        g_tex_w = w;
        g_tex_h = h;
        g_seen_seq = 0;
        LOGI("page: frame is now %ux%u", w, h);
    }
    if (seq != g_seen_seq) {
        for (i = 0; i < 2; i++) {
            glBindTexture(GL_TEXTURE_2D, g_tex[i]);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, (GLsizei)w, (GLsizei)h,
                            GL_RGBA, GL_UNSIGNED_BYTE, (const void *)p->pix[i]);
        }
        g_seen_seq = seq;
    }

    layout_rects(g_egl.w, g_egl.h, w, h, &lay);
    /* upper_engine says which of the two the console is showing on top, so it
     * decides which TEXTURE goes in the upper POSITION -- the geometry above
     * does not care which is which. */
    for (i = 0; i < 2; i++) {
        float cx = (float)lay.x[i] / (float)g_egl.w * 2.0f - 1.0f;
        float cy = 1.0f
                   - (float)(lay.y[i] + lay.h[i]) / (float)g_egl.h * 2.0f;
        float cw = (float)lay.w[i] / (float)g_egl.w * 2.0f;
        float ch = (float)lay.h[i] / (float)g_egl.h * 2.0f;

        if (lay.w[i] <= 0 || lay.h[i] <= 0) {
            continue;
        }
        draw_screen(p->upper_engine ? 1 - i : i, cx, cy, cw, ch);
    }
    return 1;
}

/* ===================================================================== input
 *
 * BUTTONS. The RG556's own controls arrive as a gamepad -- the device
 * enumerates as "Xbox Wireless Controller" and its key layout
 * (/vendor/usr/keylayout/Vendor_484b_Product_1101.kl) is the Xbox 360 one, so
 * the face buttons come through as BUTTON_A/B/X/Y in XBOX POSITIONS: A at the
 * bottom, B at the right, X at the left, Y at the top. A DS has A at the right
 * and B at the bottom, so the mapping below is by POSITION and not by letter,
 * which is what makes the button under a player's thumb the right one whatever
 * is printed on it.
 *
 * The D-pad is NOT keycodes on this device: it is the HAT_X/HAT_Y axes of a
 * joystick motion event. Both are handled -- the keycodes because other
 * devices do send them, the hat because this one does.
 *
 * L2/R2 and the right stick are deliberately LEFT FREE. A DS has no second
 * pair of shoulders and no second stick, and inventing a use for them here
 * would be a control this port has to keep explaining. They are logged, so
 * the day one is wanted the codes are already written down.
 */
static uint32_t g_keys;          /* the DS mask, as the buttons hold it */
static uint32_t g_hat;           /* the DS mask, as the hat holds it */
/*
 * PC_ANDROID_KEYLOG=1: name every code and every pen position.
 *
 * Read on first use and not at start-up, because the file that sets it
 * (platrevamp.env) is read when the engine starts, which is after android_main
 * has begun -- reading it early meant the knob in that file never arrived.
 */
static int key_log(void)
{
    static int v = -1;

    if (v < 0) {
        const char *e = getenv("PC_ANDROID_KEYLOG");

        v = (e != NULL && *e != '\0' && *e != '0') ? 1 : 0;
    }
    return v;
}

/*
 * MEASURED ON THE OWNER'S RG556, 2026-08-26, by pressing each face button in
 * a known order with the codes logged. The answer was neither reading this
 * code used to guess between:
 *
 *   top    BUTTON_X (99)        right  BUTTON_A (96)
 *   left   BUTTON_Y (100)       bottom BUTTON_B (97)
 *
 * That is the NINTENDO arrangement -- A on the right, B at the bottom -- and
 * it is what an Anbernic handheld would sensibly do, because the letters are
 * printed on the buttons and a player expects the letter they press to be the
 * letter the game gets. It is not what a device calling itself an "Xbox
 * Wireless Controller" and shipping the Xbox 360 key layout implies, which is
 * why guessing got it wrong on all four.
 *
 * A DS is laid out the same way, so the map is letter for letter, and the
 * fewest surprises come from leaving it that way.
 *
 * IT IS A SETTING, NOT THE HARDWARE. GammaOS ships an `abxy` quick-setting
 * whose whole job is to swap this pair, so what was measured is how the
 * owner's device is configured today and not a fact about the device. That is
 * why PC_ANDROID_FACE exists rather than a constant: =xbox gives the other
 * arrangement, for that toggle flipped or for an Xbox-labelled pad plugged
 * into one of these, where the letters would otherwise all be one position
 * out.
 */
static int face_xbox(void)
{
    static int v = -1;

    if (v < 0) {
        const char *e = getenv("PC_ANDROID_FACE");

        v = (e != NULL && e[0] == 'x') ? 1 : 0;
    }
    return v;
}

static uint32_t ds_key_for(int32_t code)
{
    switch (code) {
    /* By position. On this device the letters already agree with a DS's, so
     * the default is the identity; on an Xbox-labelled pad they do not. */
    case AKEYCODE_BUTTON_A:      return face_xbox() ? PLATREVAMP_VIEW_KEY_B
                                                    : PLATREVAMP_VIEW_KEY_A;
    case AKEYCODE_BUTTON_B:      return face_xbox() ? PLATREVAMP_VIEW_KEY_A
                                                    : PLATREVAMP_VIEW_KEY_B;
    case AKEYCODE_BUTTON_X:      return face_xbox() ? PLATREVAMP_VIEW_KEY_Y
                                                    : PLATREVAMP_VIEW_KEY_X;
    case AKEYCODE_BUTTON_Y:      return face_xbox() ? PLATREVAMP_VIEW_KEY_X
                                                    : PLATREVAMP_VIEW_KEY_Y;
    case AKEYCODE_BUTTON_L1:     return PLATREVAMP_VIEW_KEY_L;
    case AKEYCODE_BUTTON_R1:     return PLATREVAMP_VIEW_KEY_R;
    case AKEYCODE_BUTTON_START:  return PLATREVAMP_VIEW_KEY_START;
    case AKEYCODE_BUTTON_SELECT: return PLATREVAMP_VIEW_KEY_SELECT;
    /*
     * L2, R2 AND THE RIGHT STICK ARE LEFT FREE, and that is a decision rather
     * than an omission: a DS has neither, and inventing a use for them here
     * is a control this port would have to keep explaining.
     *
     * They were briefly mapped to START and SELECT on a false premise. A
     * press session appeared to show that one of the two small buttons never
     * reached the app -- it seemed to produce a touch at the screen's corner
     * instead of a keycode. It does not: raw kernel events show the left one
     * sending BTN_SELECT and the right one BTN_START, both arriving as
     * keycodes 109 and 108, and the corner touch was a finger resting on the
     * glass while hunting for buttons that are barely labelled. Nothing
     * intercepts anything.
     *
     * L2 and R2 do send a keycode AND an analogue axis, so whoever maps them
     * one day gets both spellings. The right stick idles noisily -- about 5%
     * of full scale on Z -- which is well under the half deflection anything
     * here reacts to.
     */
    case AKEYCODE_DPAD_UP:       return PLATREVAMP_VIEW_KEY_UP;
    case AKEYCODE_DPAD_DOWN:     return PLATREVAMP_VIEW_KEY_DOWN;
    case AKEYCODE_DPAD_LEFT:     return PLATREVAMP_VIEW_KEY_LEFT;
    case AKEYCODE_DPAD_RIGHT:    return PLATREVAMP_VIEW_KEY_RIGHT;
    /* A keyboard, because a device with one is a device somebody is
     * developing on and these cost nothing. */
    case AKEYCODE_Z:             return PLATREVAMP_VIEW_KEY_B;
    case AKEYCODE_X:             return PLATREVAMP_VIEW_KEY_A;
    case AKEYCODE_A:             return PLATREVAMP_VIEW_KEY_Y;
    case AKEYCODE_S:             return PLATREVAMP_VIEW_KEY_X;
    case AKEYCODE_Q:             return PLATREVAMP_VIEW_KEY_L;
    case AKEYCODE_W:             return PLATREVAMP_VIEW_KEY_R;
    case AKEYCODE_ENTER:         return PLATREVAMP_VIEW_KEY_START;
    case AKEYCODE_SHIFT_RIGHT:   return PLATREVAMP_VIEW_KEY_SELECT;
    default:                     return 0;
    }
}

static const char *ds_key_name(uint32_t m)
{
    switch (m) {
    case PLATREVAMP_VIEW_KEY_A: return "A";
    case PLATREVAMP_VIEW_KEY_B: return "B";
    case PLATREVAMP_VIEW_KEY_X: return "X";
    case PLATREVAMP_VIEW_KEY_Y: return "Y";
    case PLATREVAMP_VIEW_KEY_L: return "L";
    case PLATREVAMP_VIEW_KEY_R: return "R";
    case PLATREVAMP_VIEW_KEY_START: return "START";
    case PLATREVAMP_VIEW_KEY_SELECT: return "SELECT";
    case PLATREVAMP_VIEW_KEY_UP: return "UP";
    case PLATREVAMP_VIEW_KEY_DOWN: return "DOWN";
    case PLATREVAMP_VIEW_KEY_LEFT: return "LEFT";
    case PLATREVAMP_VIEW_KEY_RIGHT: return "RIGHT";
    default: return "-";
    }
}

/* The page is the only place input lives; in_seq is what tells the game a
 * viewer has ever spoken. */
static void push_input(void)
{
    struct platrevamp_view_shm *p = page();

    if (p == NULL) {
        return;
    }
    p->in_keys = g_keys | g_hat;
    __atomic_add_fetch(&p->in_seq, 1, __ATOMIC_RELEASE);
}

static void push_touch(int down, int x, int y)
{
    struct platrevamp_view_shm *p = page();

    if (p == NULL) {
        return;
    }
    if (down) {
        p->in_touch_x = (uint32_t)x;
        p->in_touch_y = (uint32_t)y;
    }
    p->in_touch = down ? 1u : 0u;
    __atomic_add_fetch(&p->in_seq, 1, __ATOMIC_RELEASE);
}

/*
 * THE PEN. The lower screen's quad is where the glass is the DS's touch
 * panel, so a finger anywhere else is not a pen-down at all -- which is what
 * makes the room around the game usable by 4.7 for a HUD without every tap on
 * it walking the player into a wall.
 */
static int touch_to_ds(float sx, float sy, int *dx, int *dy)
{
    struct platrevamp_view_shm *p = page();
    uint32_t w, h;
    struct layout lay;
    int qw, qh, x0, y0;

    if (p == NULL) {
        return 0;
    }
    w = p->width;
    h = p->height;
    if (w == 0 || h == 0) {
        return 0;
    }
    /* The lower screen's rect IS the touch panel, wherever the layout put it
     * and whatever scale it got -- which is why this asks the layout rather
     * than repeating its arithmetic. */
    layout_rects(g_egl.w, g_egl.h, w, h, &lay);
    x0 = lay.x[1];
    y0 = lay.y[1];
    qw = lay.w[1];
    qh = lay.h[1];

    if (qw <= 0 || qh <= 0
        || sx < x0 || sx >= x0 + qw || sy < y0 || sy >= y0 + qh) {
        return 0;
    }
    /* The pen's coordinates are the DS's own 256x192, whatever the frame's
     * width is this frame -- a wide frame is a wider FRUSTUM, not a wider
     * touch panel. */
    *dx = (int)(((sx - x0) / (float)qw) * (float)PLATREVAMP_VIEW_W);
    *dy = (int)(((sy - y0) / (float)qh) * (float)PLATREVAMP_VIEW_H);
    if (*dx < 0) *dx = 0;
    if (*dx > PLATREVAMP_VIEW_W - 1) *dx = PLATREVAMP_VIEW_W - 1;
    if (*dy < 0) *dy = 0;
    if (*dy > PLATREVAMP_VIEW_H - 1) *dy = PLATREVAMP_VIEW_H - 1;
    return 1;
}

/*
 * EVERY AXIS THAT MOVED, when the log is on.
 *
 * The d-pad on this device is not keycodes -- it is HAT_X/HAT_Y -- and the
 * sticks and triggers are axes too, so a probe that logs only key events sees
 * nothing when somebody pushes the d-pad. This names each axis that has left
 * its rest position since the last line, which turns a stream of sixty motion
 * events a second into one line per thing a person actually did.
 */
static void log_axes(AInputEvent *ev)
{
    static const struct { int32_t axis; const char *name; } kAxes[] = {
        { AMOTION_EVENT_AXIS_HAT_X,    "HAT_X (d-pad left/right)" },
        { AMOTION_EVENT_AXIS_HAT_Y,    "HAT_Y (d-pad up/down)" },
        { AMOTION_EVENT_AXIS_X,        "X (left stick)" },
        { AMOTION_EVENT_AXIS_Y,        "Y (left stick)" },
        { AMOTION_EVENT_AXIS_Z,        "Z (right stick or a trigger)" },
        { AMOTION_EVENT_AXIS_RZ,       "RZ (right stick or a trigger)" },
        { AMOTION_EVENT_AXIS_RX,       "RX" },
        { AMOTION_EVENT_AXIS_RY,       "RY" },
        { AMOTION_EVENT_AXIS_LTRIGGER, "LTRIGGER" },
        { AMOTION_EVENT_AXIS_RTRIGGER, "RTRIGGER" },
        { AMOTION_EVENT_AXIS_BRAKE,    "BRAKE (often L2)" },
        { AMOTION_EVENT_AXIS_GAS,      "GAS (often R2)" },
    };
    static float last[sizeof kAxes / sizeof kAxes[0]];
    unsigned i;

    for (i = 0; i < sizeof kAxes / sizeof kAxes[0]; i++) {
        float v = AMotionEvent_getAxisValue(ev, kAxes[i].axis, 0);

        /* A quarter deflection, so stick noise never speaks and a real push
         * always does. */
        if (v > -0.25f && v < 0.25f) {
            v = 0.0f;
        }
        if (v != last[i]) {
            LOGI("axis: %-28s %+.2f", kAxes[i].name, (double)v);
            last[i] = v;
        }
    }
}

/*
 * The pad as the viewer's game controller. view_input.c's PADMAP is
 * POSITIONAL for an Xbox-labelled pad -- SDL A (bottom) means DS B -- while
 * this device sends Nintendo-labelled keycodes (4.4 measured it), so the
 * translation here is by POSITION: the button on the right becomes SDL's
 * right-position button, and PADMAP puts the DS letter back. PC_ANDROID_FACE
 * =xbox flips the pair exactly as it does on the old path.
 */
static int sdl_button_for(int32_t code)
{
    switch (code) {
    case AKEYCODE_BUTTON_A:      return face_xbox() ? 0 /* A */ : 1 /* B */;
    case AKEYCODE_BUTTON_B:      return face_xbox() ? 1 : 0;
    case AKEYCODE_BUTTON_X:      return face_xbox() ? 2 /* X */ : 3 /* Y */;
    case AKEYCODE_BUTTON_Y:      return face_xbox() ? 3 : 2;
    case AKEYCODE_BUTTON_L1:     return 9;   /* LEFTSHOULDER */
    case AKEYCODE_BUTTON_R1:     return 10;  /* RIGHTSHOULDER */
    case AKEYCODE_BUTTON_START:  return 6;   /* START */
    case AKEYCODE_BUTTON_SELECT: return 4;   /* BACK */
    case AKEYCODE_DPAD_UP:       return 11;
    case AKEYCODE_DPAD_DOWN:     return 12;
    case AKEYCODE_DPAD_LEFT:     return 13;
    case AKEYCODE_DPAD_RIGHT:    return 14;
    default:                     return -1;
    }
}

/* A developer's keyboard (adb keyevent), as SDL scancodes: the desktop's own
 * keymap then applies, letters drive text fields, F12 takes a screenshot. */
static int sdl_scancode_for(int32_t code)
{
    if (code >= AKEYCODE_A && code <= AKEYCODE_Z)
        return 4 + (code - AKEYCODE_A);           /* SDL_SCANCODE_A.. */
    if (code >= AKEYCODE_0 && code <= AKEYCODE_9)
        return 0;                                 /* digits: unused keys */
    switch (code) {
    case AKEYCODE_ENTER:        return 40;        /* RETURN */
    case AKEYCODE_ESCAPE:       return 41;
    case AKEYCODE_DEL:          return 42;        /* backspace */
    case AKEYCODE_SPACE:        return 44;
    case AKEYCODE_F10:          return 67;
    case AKEYCODE_F11:          return 68;
    case AKEYCODE_F12:          return 69;
    case AKEYCODE_MOVE_HOME:    return 74;
    case AKEYCODE_MOVE_END:     return 77;
    case AKEYCODE_FORWARD_DEL:  return 76;        /* delete */
    default:                    return 0;
    }
}

static int32_t viewer_input(AInputEvent *ev)
{
    int32_t type = AInputEvent_getType(ev);
    int32_t src = AInputEvent_getSource(ev);

    if (type == AINPUT_EVENT_TYPE_KEY) {
        int32_t code = AKeyEvent_getKeyCode(ev);
        int32_t act = AKeyEvent_getAction(ev);
        int down = act == AKEY_EVENT_ACTION_DOWN;
        int b;

        if (code == AKEYCODE_BACK) {
            return 0;           /* the framework closes the activity */
        }
        if (key_log()) {
            LOGI("key: code %d %s (viewer)", code, down ? "down" : "up");
        }
        b = sdl_button_for(code);
        if (b >= 0) {
            /* A REAL BUTTON PUTS THE DRAWN ONE AWAY. This device has both
             * thumbs on hardware already; a phone never reaches this line at
             * all, which is what makes the pad's default answer automatic
             * rather than a variable somebody has to be told about. */
            if ((src & AINPUT_SOURCE_GAMEPAD) == AINPUT_SOURCE_GAMEPAD
                || (src & AINPUT_SOURCE_JOYSTICK) == AINPUT_SOURCE_JOYSTICK) {
                mmo_sdlshim_pad_saw_gamepad();
            }
            mmo_sdlshim_button(b, down);
            return 1;
        }
        b = sdl_scancode_for(code);
        if (b > 0) {
            mmo_sdlshim_scancode(b, down);
            return 1;
        }
        return 0;
    }
    if (type == AINPUT_EVENT_TYPE_MOTION) {
        if ((src & AINPUT_SOURCE_CLASS_JOYSTICK) != 0) {
            float hx = AMotionEvent_getAxisValue(ev, AMOTION_EVENT_AXIS_HAT_X, 0);
            float hy = AMotionEvent_getAxisValue(ev, AMOTION_EVENT_AXIS_HAT_Y, 0);
            float lx = AMotionEvent_getAxisValue(ev, AMOTION_EVENT_AXIS_X, 0);
            float ly = AMotionEvent_getAxisValue(ev, AMOTION_EVENT_AXIS_Y, 0);

            if (key_log()) {
                log_axes(ev);
            }
            mmo_sdlshim_pad_saw_gamepad();
            /* The hat wins where it is deflected; the stick where it is. */
            if (hx < -0.5f || hx > 0.5f) lx = hx;
            if (hy < -0.5f || hy > 0.5f) ly = hy;
            mmo_sdlshim_axis(lx, ly);
            return 1;
        }
        if ((src & AINPUT_SOURCE_CLASS_POINTER) != 0) {
            int32_t raw = AMotionEvent_getAction(ev);
            int32_t act = raw & AMOTION_EVENT_ACTION_MASK;
            size_t np = AMotionEvent_getPointerCount(ev);
            /*
             * EVERY POINTER, NOT JUST THE FIRST. The drawn pad needs two
             * fingers to be two fingers -- a direction held while A is
             * pressed is the ordinary way anyone walks up to an npc -- and
             * the shim's pen is a mouse, which can only ever be one. So the
             * whole set goes down and the shim decides what each one is.
             *
             * THE LEAVER IS NOT ON THE GLASS. A POINTER_UP still counts
             * itself in getPointerCount, and a released finger left in the
             * set is a button that never comes back up.
             */
            struct mmo_sdlshim_pt pts[MMO_SDLSHIM_PT_MAX];
            int leaver = -1, n = 0, action, act_index = -1;
            size_t i;

            switch (act) {
            case AMOTION_EVENT_ACTION_DOWN:
                action = 0;
                break;
            case AMOTION_EVENT_ACTION_POINTER_DOWN:
                action = 0;
                break;
            case AMOTION_EVENT_ACTION_UP:
            case AMOTION_EVENT_ACTION_CANCEL:
                action = 2;
                np = 0;
                break;
            case AMOTION_EVENT_ACTION_POINTER_UP:
                action = 1;
                leaver = (int)((raw & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK)
                               >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
                break;
            default:
                action = 1;
                break;
            }
            if (act == AMOTION_EVENT_ACTION_POINTER_DOWN) {
                act_index = (int)((raw
                                   & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK)
                                  >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
            } else if (act == AMOTION_EVENT_ACTION_DOWN) {
                act_index = 0;
            }
            for (i = 0; i < np && n < MMO_SDLSHIM_PT_MAX; i++) {
                if ((int)i == leaver)
                    continue;
                if ((int)i == act_index)
                    act_index = n;
                pts[n].x = AMotionEvent_getX(ev, i);
                pts[n].y = AMotionEvent_getY(ev, i);
                n++;
            }
            if (act_index >= n)
                act_index = -1;
            if (key_log() && action == 0 && n > 0) {
                LOGI("pen: screen %.0f,%.0f -> viewer (fingers %d)",
                     pts[0].x, pts[0].y, n);
            }
            mmo_sdlshim_pointers(action, pts, n, act_index);
            return 1;
        }
    }
    return 0;
}

static int32_t on_input(struct android_app *app, AInputEvent *ev)
{
    int32_t type = AInputEvent_getType(ev);
    int32_t src = AInputEvent_getSource(ev);

    (void)app;
    if (viewer_on()) {
        return viewer_input(ev);
    }
    if (type == AINPUT_EVENT_TYPE_KEY) {
        int32_t code = AKeyEvent_getKeyCode(ev);
        int32_t act = AKeyEvent_getAction(ev);
        uint32_t m = ds_key_for(code);

        if (key_log()) {
            /* Named as well as numbered, because the question a press answers
             * is "which button did I just hold", and a bare keycode does not
             * say. Hold each face button once with this on. */
            LOGI("key: code %d %s -> DS %s", code,
                 act == AKEY_EVENT_ACTION_DOWN ? "down" : "up", ds_key_name(m));
        }
        if (code == AKEYCODE_BACK) {
            return 0;               /* let the framework close the activity */
        }
        if (m == 0) {
            return 0;
        }
        if (act == AKEY_EVENT_ACTION_DOWN) {
            g_keys |= m;
        } else if (act == AKEY_EVENT_ACTION_UP) {
            g_keys &= ~m;
        }
        push_input();
        return 1;
    }

    if (type == AINPUT_EVENT_TYPE_MOTION) {
        if ((src & AINPUT_SOURCE_CLASS_JOYSTICK) != 0) {
            float hx = AMotionEvent_getAxisValue(ev, AMOTION_EVENT_AXIS_HAT_X, 0);
            float hy = AMotionEvent_getAxisValue(ev, AMOTION_EVENT_AXIS_HAT_Y, 0);
            float lx = AMotionEvent_getAxisValue(ev, AMOTION_EVENT_AXIS_X, 0);
            float ly = AMotionEvent_getAxisValue(ev, AMOTION_EVENT_AXIS_Y, 0);
            uint32_t was = g_hat;

            if (key_log()) {
                log_axes(ev);
            }

            /* The stick answers the d-pad, past half deflection. A DS has no
             * analogue anything, so there is nothing finer to report. */
            if (hx < -0.5f || lx < -0.5f) g_hat = (g_hat & ~PLATREVAMP_VIEW_KEY_RIGHT) | PLATREVAMP_VIEW_KEY_LEFT;
            else if (hx > 0.5f || lx > 0.5f) g_hat = (g_hat & ~PLATREVAMP_VIEW_KEY_LEFT) | PLATREVAMP_VIEW_KEY_RIGHT;
            else g_hat &= ~(PLATREVAMP_VIEW_KEY_LEFT | PLATREVAMP_VIEW_KEY_RIGHT);

            if (hy < -0.5f || ly < -0.5f) g_hat = (g_hat & ~PLATREVAMP_VIEW_KEY_DOWN) | PLATREVAMP_VIEW_KEY_UP;
            else if (hy > 0.5f || ly > 0.5f) g_hat = (g_hat & ~PLATREVAMP_VIEW_KEY_UP) | PLATREVAMP_VIEW_KEY_DOWN;
            else g_hat &= ~(PLATREVAMP_VIEW_KEY_UP | PLATREVAMP_VIEW_KEY_DOWN);

            if (g_hat != was) {
                push_input();
            }
            return 1;
        }
        if ((src & AINPUT_SOURCE_CLASS_POINTER) != 0) {
            int32_t act = AMotionEvent_getAction(ev) & AMOTION_EVENT_ACTION_MASK;
            float sx = AMotionEvent_getX(ev, 0);
            float sy = AMotionEvent_getY(ev, 0);
            int dx, dy;

            if (act == AMOTION_EVENT_ACTION_UP
                || act == AMOTION_EVENT_ACTION_CANCEL) {
                push_touch(0, 0, 0);
                if (key_log()) {
                    LOGI("pen: up");
                }
                return 1;
            }
            if (touch_to_ds(sx, sy, &dx, &dy)) {
                push_touch(1, dx, dy);
                if (key_log()) {
                    LOGI("pen: screen %.0f,%.0f -> DS %d,%d", sx, sy, dx, dy);
                }
            } else if (act == AMOTION_EVENT_ACTION_DOWN) {
                /* Outside the lower screen: not a pen press at all. The room
                 * around the game has to stay usable without walking the
                 * player into a wall. */
                push_touch(0, 0, 0);
                if (key_log()) {
                    LOGI("pen: screen %.0f,%.0f is outside the lower screen,"
                         " ignored", sx, sy);
                }
            }
            return 1;
        }
    }
    return 0;
}


/* ====================================================================== sound
 *
 * AAudio, pulling from the page's own ring.
 *
 * The game writes stereo 16-bit frames into the page at the rate the page
 * says -- the DS's own 32,728 Hz, 33,513,982/1024, or the 48,000 its mixer
 * is asked for, which every session now does -- and a reader keeps its own
 * tail, so a reader that stalls costs the game nothing and one that falls
 * a full ring behind skips itself forward. That is the desktop viewer's
 * arrangement and none of it changes here; what changes is the sink.
 *
 * THE RATE IS THE WHOLE QUESTION. AAudio will hand back a stream at the
 * device's rate whatever is asked for, so this asks for the page's rate,
 * reads back what it got, and resamples only if they differ. At the console's
 * rate on this device they do: 48,000 out, 32,728 in, linear interpolation,
 * the cost measured rather than assumed (`sound:` in the log, every ten
 * seconds). With the mixer at 48,000 they agree and the frames go through as
 * they are.
 *
 * STARVATION IS PADDED WITH SILENCE AND COUNTED, never waited on: an audio
 * callback that does not fill its buffer is a click, and one that blocks is a
 * dropout. The count is what says whether the game is keeping up.
 */
/* The page's rate, read when the stream opens; the constant until then. */
static uint32_t g_aa_in_rate = PLATREVAMP_VIEW_AUDIO_RATE;
#define AA_IN_RATE  g_aa_in_rate

static AAudioStream *g_aa;
static uint32_t g_aa_tail;
static int32_t  g_aa_rate;
static uint64_t g_aa_starved, g_aa_dropped, g_aa_frames;
static double   g_aa_pos;            /* fractional position between two
                                        input frames, when resampling */
static uint32_t g_aa_cushion;        /* frames to stay behind the writer */
static uint64_t g_aa_rebuffers;
static uint64_t g_aa_trimmed;      /* frames the governor dropped */
static int16_t  g_aa_prev[2];
static int      g_aa_have_prev;

/*
 * Pull `want` input frames out of the ring, padding with silence.
 *
 * THE CUSHION IS WHY THIS READS BEHIND THE WRITER. The game makes one frame's
 * audio per video frame and this callback asks for a burst every 20 ms; the
 * two are not in step, so a reader that starts level with the writer runs out
 * on almost every callback. Starting a couple of bursts behind gives the
 * writer that much slack and costs that much latency, and no more -- a large
 * cushion is its own bug, which this port has had before.
 *
 * AND IT REBUFFERS. A reader that starves and limps on stays starved: it is
 * still level with the writer next time.
 *
 * THE REBUFFER USED TO NEED THE RING TO COME UP COMPLETELY EMPTY, and that is
 * the bug behind "it cuts out, rather often". A callback that gets SOME of
 * what it asked for has still drained the ring to the writer's own head, so
 * the cushion is gone and the next callback starves too, and the one after
 * that: a run of small holes rather than one. Only `got == 0` re-established
 * the cushion, and a reader one frame short of its burst never reaches that.
 * So ANY short read rebuffers now, and the rebuffer is a WAIT rather than a
 * jump backwards -- silence until the writer is a cushion ahead again, which
 * delays the stream by that much instead of replaying what has been heard.
 *
 * AND IT TRIMS, which nothing here did. Producer and device share no clock,
 * so the backlog walks: down until it starves (the half above), and up
 * forever otherwise, until platrevamp_view_audio_read finds itself a whole ring
 * behind and drops a second of sound in one go. The desktop viewer has both
 * halves (viewer.c's governor); this had neither.
 */
static int g_aa_priming = 1;    /* silence until the cushion is back */

static unsigned aa_pull(int16_t *dst, unsigned want)
{
    uint32_t head = __atomic_load_n(&g_page->audio_head, __ATOMIC_ACQUIRE);
    uint32_t lost = 0, backlog;
    unsigned got;

    if (g_aa_priming) {
        if (head - g_aa_tail < g_aa_cushion) {
            memset(dst, 0, (size_t)want * 2 * sizeof(int16_t));
            g_aa_starved += want;
            return 0;
        }
        g_aa_priming = 0;
    }

    /* The governor. Four cushions of backlog is latency nobody asked for and
     * the way to the ring's own capacity; land back on one cushion and say
     * so. Trimming a whole cushion at once rather than a frame at a time
     * because this only fires on a real divergence -- the app parked in the
     * background, a stall -- and not on the ordinary swing. */
    backlog = head - g_aa_tail;
    if (backlog > g_aa_cushion * 4u) {
        g_aa_tail = head - g_aa_cushion;
        g_aa_trimmed += backlog - g_aa_cushion;
    }

    got = platrevamp_view_audio_read(g_page, &g_aa_tail, dst, want, &lost);
    g_aa_dropped += lost;
    if (got < want) {
        g_aa_starved += want - got;
        memset(dst + (size_t)got * 2, 0,
               (size_t)(want - got) * 2 * sizeof(int16_t));
        g_aa_rebuffers++;
        g_aa_priming = 1;
    }
    return got;
}

static aaudio_data_callback_result_t aa_cb(AAudioStream *stream, void *user,
                                           void *audioData, int32_t numFrames)
{
    int16_t *out = audioData;

    (void)stream;
    (void)user;
    if (g_page == NULL || numFrames <= 0) {
        memset(audioData, 0, (size_t)numFrames * 2 * sizeof(int16_t));
        return AAUDIO_CALLBACK_RESULT_CONTINUE;
    }
    g_aa_frames += (uint64_t)numFrames;

    if (g_aa_rate == (int32_t)AA_IN_RATE) {
        aa_pull(out, (unsigned)numFrames);
        return AAUDIO_CALLBACK_RESULT_CONTINUE;
    }

    {
        /* One input frame per step of AA_IN_RATE/out_rate, interpolated. The
         * scratch is sized for the worst case this can be asked for. */
        static int16_t scratch[2048 * 2];
        const double step = (double)AA_IN_RATE / (double)g_aa_rate;
        unsigned need, i;
        double pos = g_aa_pos;

        need = (unsigned)(pos + step * (double)numFrames) + 2;
        if (need > sizeof scratch / (2 * sizeof scratch[0])) {
            need = (unsigned)(sizeof scratch / (2 * sizeof scratch[0]));
        }
        aa_pull(scratch, need);

        for (i = 0; i < (unsigned)numFrames; i++) {
            unsigned k = (unsigned)pos;
            double f = pos - (double)k;
            const int16_t *a, *b;

            if (k + 1 >= need) {
                k = need >= 2 ? need - 2 : 0;
                f = 0.0;
            }
            a = &scratch[(size_t)k * 2];
            b = &scratch[(size_t)(k + 1) * 2];
            out[i * 2 + 0] = (int16_t)(a[0] + (b[0] - a[0]) * f);
            out[i * 2 + 1] = (int16_t)(a[1] + (b[1] - a[1]) * f);
            pos += step;
        }
        /* Carry the fraction, drop the whole frames consumed. */
        g_aa_pos = pos - (double)(unsigned)pos;
        (void)g_aa_prev;
        (void)g_aa_have_prev;
    }
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

static void audio_stop(void)
{
    if (g_aa != NULL) {
        AAudioStream_requestStop(g_aa);
        AAudioStream_close(g_aa);
        g_aa = NULL;
    }
}

static void audio_start(void)
{
    AAudioStreamBuilder *b = NULL;
    aaudio_result_t r;

    if (g_aa != NULL || g_page == NULL) {
        return;
    }
    /* audio_rate is 0 until the game has published once, which is how a reader
     * learns whether this game makes sound at all. */
    if (g_page->audio_rate == 0) {
        return;
    }
    g_aa_in_rate = g_page->audio_rate;
    r = AAudio_createStreamBuilder(&b);
    if (r != AAUDIO_OK) {
        LOGE("sound: no stream builder (%s)", AAudio_convertResultToText(r));
        return;
    }
    AAudioStreamBuilder_setDirection(b, AAUDIO_DIRECTION_OUTPUT);
    AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_I16);
    AAudioStreamBuilder_setChannelCount(b, 2);
    AAudioStreamBuilder_setSampleRate(b, (int32_t)AA_IN_RATE);
    AAudioStreamBuilder_setPerformanceMode(b, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    /* setUsage arrived at API 28 and the floor here is 26, which is where
     * AAudio itself arrived. Its default usage is media, which is the right
     * answer for a game anyway -- it ducks and routes the same way. */
    AAudioStreamBuilder_setDataCallback(b, aa_cb, NULL);

    r = AAudioStreamBuilder_openStream(b, &g_aa);
    AAudioStreamBuilder_delete(b);
    if (r != AAUDIO_OK) {
        LOGE("sound: cannot open a stream (%s); the picture still works",
             AAudio_convertResultToText(r));
        g_aa = NULL;
        return;
    }
    g_aa_rate = AAudioStream_getSampleRate(g_aa);
    /*
     * HOW FAR BEHIND THE WRITER TO READ, in milliseconds, and it is a real
     * trade rather than a constant to tune away. The game does not make audio
     * at a steady rate: the mixer makes one video frame's worth per video
     * frame, and a frame that takes longer makes none for that long. Measured
     * on this device the game's own publish rate swings between about 38 and
     * 60 a second while averaging near 60, so a cushion under that swing is a
     * click every time the game has a slow frame.
     *
     * It is latency, so it is not free, and a large one was its own bug in
     * this port's history. PC_ANDROID_AUDIO_MS moves it without a rebuild.
     */
    {
        const char *ms = getenv("PC_ANDROID_AUDIO_MS");
        unsigned want_ms = (ms != NULL && *ms != '\0') ? (unsigned)atoi(ms) : 100u;

        if (want_ms < 10u) want_ms = 10u;
        if (want_ms > 500u) want_ms = 500u;
        g_aa_cushion = (uint32_t)((uint64_t)AA_IN_RATE * want_ms / 1000u);
    }
    if (g_aa_cushion == 0 || g_aa_cushion > PLATREVAMP_VIEW_AUDIO_FRAMES / 4u) {
        g_aa_cushion = 2048u;
    }
    /* Start priming rather than level with the writer: the first callback
     * arrives before the engine has made a cushion's worth of anything. */
    g_aa_tail = __atomic_load_n(&g_page->audio_head, __ATOMIC_ACQUIRE);
    g_aa_priming = 1;
    g_aa_pos = 0.0;
    LOGI("sound: %d Hz out, %u Hz in%s, %d-frame burst, %u-frame cushion"
         " (%.0f ms)", g_aa_rate, (unsigned)AA_IN_RATE,
         g_aa_rate == (int32_t)AA_IN_RATE ? " (no resampling)" : " (resampled)",
         (int)AAudioStream_getFramesPerBurst(g_aa), g_aa_cushion,
         1000.0 * (double)g_aa_cushion / (double)AA_IN_RATE);
    r = AAudioStream_requestStart(g_aa);
    if (r != AAUDIO_OK) {
        LOGE("sound: cannot start (%s)", AAudio_convertResultToText(r));
        audio_stop();
    }
}

/*
 * The ledger, and it has to print WHILE THE GAME IS PLAYING or it answers
 * nothing. It used to sit below the main loop's `if (viewer_on()) continue;`,
 * which is every frame of a session, so the one instrument that says whether
 * the sound is starving was silent for exactly the runs anybody would ask
 * about. The heartbeat calls it now.
 *
 * The backlog is the whole latency between a sound existing and a player
 * hearing it, and its DRIFT over ten seconds is what says which way producer
 * and device disagree -- the number to read before touching the cushion.
 */
static void audio_report(void)
{
    static uint64_t last_frames;
    uint32_t head, backlog;
    int32_t xruns;

    if (g_aa == NULL || g_page == NULL) {
        return;
    }
    head = __atomic_load_n(&g_page->audio_head, __ATOMIC_ACQUIRE);
    backlog = head - g_aa_tail;
    xruns = AAudioStream_getXRunCount(g_aa);
    LOGI("sound: %llu frames out, backlog %u (%u ms) of %u cushion%s;"
         " %llu padded with silence, %llu dropped behind, %llu trimmed,"
         " %llu rebuffer(s), %d underrun(s) the device counted",
         (unsigned long long)(g_aa_frames - last_frames),
         (unsigned)backlog,
         (unsigned)((uint64_t)backlog * 1000u / (AA_IN_RATE ? AA_IN_RATE : 1u)),
         (unsigned)g_aa_cushion, g_aa_priming ? " (priming)" : "",
         (unsigned long long)g_aa_starved, (unsigned long long)g_aa_dropped,
         (unsigned long long)g_aa_trimmed,
         (unsigned long long)g_aa_rebuffers, (int)xruns);
    last_frames = g_aa_frames;
}

/* Whether this run has a session, asked exactly as the game asks it
 * (platrevamp_boot.c, session_configured): set, not empty, and not starting
 * with a zero. The front door writes its answer before the engine thread
 * starts, so by the time an activity command arrives this is the run's
 * settled answer and not a guess about one. */
static int session_configured(void)
{
    const char *s = getenv("PLATREVAMP_SESSION");

    return s != NULL && s[0] != '\0' && s[0] != '0';
}

/*
 * The engine's loop, parked while the app is away and only when there is no
 * server on the other end of it. Online the loop IS the session: parking it
 * stops the heartbeat, and the far side ends a client that has gone quiet, so
 * a player who glances at a message comes back to a dead link. Offline
 * nothing is waiting, and a game that keeps running behind another app walks
 * the character, mixes into a ring nobody drains and holds the cores up.
 *
 * Resuming never asks the question: whatever was parked is unparked, so this
 * cannot leave the game stopped on a run where the answer moved.
 */
static void engine_pause(int on)
{
    if (platrevamp_mod_pause == NULL) {
        return;
    }
    if (on && (!g_engine_started || session_configured())) {
        return;
    }
    platrevamp_mod_pause(on);
    LOGI("engine: %s", on ? "parked while the app is away" : "running again");
}

/*
 * WHAT THE SCALER AND THE CALIBRATION MAY LEARN FROM, AND WHEN.
 *
 * Away, nothing: a session that keeps running behind another app runs on
 * the little cores with no window (mmo_calibrate.h says what that once
 * taught the file). Back, not at once either. The resume arrives before the
 * window does, the scheduler has to move the game back onto the big cores,
 * and the first frames after it rebuild the surface -- late for reasons
 * that are not the scene's, and the scaler judges a try on a two-second
 * window. So the hold outlives the resume by LEARN_RESUME_NS, released by
 * the activity's own loop; a pause inside the wait cancels it, and the
 * calibration then drops the five-second block that straddles the release
 * as it always has. Five seconds is one pace block and a guess, not a
 * measurement -- meant to cover the window's return and the move back to
 * the big cores, and short enough that a real step-down is only delayed.
 *
 * Only the activity's thread touches g_learn_at: on_cmd runs on it, and so
 * does the loop that releases.
 */
#define LEARN_RESUME_NS 5000000000ull
static uint64_t g_learn_at;              /* when to release; 0 for none */

static void learn_hold(void)
{
    g_learn_at = 0;
    mmo_calibrate_pause(1);
    if (pc_view_hd_hold != NULL) {
        pc_view_hd_hold(1);
    }
}

static void learn_release_after(uint64_t at)
{
    g_learn_at = at != 0 ? at : 1;
}

/* Called from the loop: releases the hold once its time has come, and says
 * how many milliseconds are left otherwise (-1 for nothing pending), so the
 * loop's wait can be cut short to meet it. */
static int learn_tick(void)
{
    uint64_t now;

    if (g_learn_at == 0) {
        return -1;
    }
    now = now_ns();
    if (now < g_learn_at) {
        return (int)((g_learn_at - now) / 1000000ull) + 1;
    }
    g_learn_at = 0;
    mmo_calibrate_pause(0);
    if (pc_view_hd_hold != NULL) {
        pc_view_hd_hold(0);
    }
    LOGI("learn: the scaler and the calibration count frames again");
    return -1;
}

static void on_cmd(struct android_app *app, int32_t cmd)
{
    /* Unconditional and NOT behind key_log(): lifecycle commands arrive
     * before platrevamp.env is read, and asking would cache the answer early
     * and wrongly for the whole run. */
    LOGI("cmd: %d (window %p)", cmd, (void *)app->window);
    switch (cmd) {
    case APP_CMD_INIT_WINDOW:
        if (app->window == NULL) {
            break;
        }
        probe_guest_map();
        /* The surface's real size, ahead of the door that lays itself out
         * on it and the defaults that read the panel's rows. */
        mmo_device_note_window(ANativeWindow_getWidth(app->window),
                               ANativeWindow_getHeight(app->window));
        engine_start(app);      /* reads platrevamp.env, starts both threads */
        if (viewer_on()) {
            mmo_sdlshim_set_window(app->window);
        } else if (egl_up(app->window) == 0) {
            gl_up();
        }
        break;
    case APP_CMD_TERM_WINDOW:
        /* The surface is gone the moment this returns -- a home press, or
         * the far side of a rotation the activity did not keep. */
        if (viewer_on()) {
            mmo_sdlshim_set_window(NULL);
        } else {
            egl_down();
        }
        break;
    case APP_CMD_PAUSE:
        /* What the session has measured so far, written now: a paused app
         * is often a killed app a minute later. Nothing after this counts
         * until the app is back: a session that keeps running in the
         * background runs on the little cores with no window, and its
         * verdicts taught the file a cap the device never earned. */
        mmo_calibrate_flush();
        learn_hold();
        if (pc_gpu3d_gl_set_background != NULL) {
            pc_gpu3d_gl_set_background(1);
        }
        /* A backgrounded game that keeps playing is a game somebody hears
         * from another app. */
        if (viewer_on()) {
            mmo_sdlshim_background(1);
        } else {
            audio_stop();
        }
        engine_pause(1);
        break;
    case APP_CMD_RESUME:
        /* Drawing again at once; LEARNING again only after a while
         * (learn_release_after, the loop in android_main). */
        if (pc_gpu3d_gl_set_background != NULL) {
            pc_gpu3d_gl_set_background(0);
        }
        learn_release_after(now_ns() + LEARN_RESUME_NS);
        engine_pause(0);
        if (viewer_on()) {
            mmo_sdlshim_background(0);
        } else {
            audio_start();
        }
        break;
    case APP_CMD_WINDOW_RESIZED:
    case APP_CMD_CONFIG_CHANGED:
        /*
         * A CONTROLLER OR A KEYBOARD ARRIVING IS A CONFIGURATION CHANGE, and
         * the manifest now keeps the activity through it (configChanges
         * keyboard|keyboardHidden|navigation): before, a Bluetooth pad
         * pairing mid-session destroyed the activity, and with it the
         * session. Kept, it lands here, and there is nothing to rebuild --
         * the window and its surface are the same ones, and the new
         * device's keys arrive through the activity's one input queue like
         * any other -- so this only says what changed, for the log a report
         * arrives with.
         * app->config is already the new one (the glue refreshes it first).
         */
        if (cmd == APP_CMD_CONFIG_CHANGED && app->config != NULL) {
            LOGI("config: keyboard %d (keys hidden %d), navigation %d"
                 " (hidden %d), orientation %d",
                 AConfiguration_getKeyboard(app->config),
                 AConfiguration_getKeysHidden(app->config),
                 AConfiguration_getNavigation(app->config),
                 AConfiguration_getNavHidden(app->config),
                 AConfiguration_getOrientation(app->config));
        }
        if (g_egl.dpy != EGL_NO_DISPLAY) {
            EGLint w = 0, h = 0;
            eglQuerySurface(g_egl.dpy, g_egl.surf, EGL_WIDTH, &w);
            eglQuerySurface(g_egl.dpy, g_egl.surf, EGL_HEIGHT, &h);
            if (w != g_egl.w || h != g_egl.h) {
                g_egl.w = w;
                g_egl.h = h;
                LOGI("egl: surface now %dx%d", w, h);
            }
        }
        break;
    default:
        break;
    }
}

/* ==================================================================== picker
 *
 * THE SYSTEM DOCUMENT PICKER, reached over JNI. The one Java class this app
 * carries (java/.../platrevampActivity.java) fires the Intent and writes the
 * answer to picked.uri in the app's directory; everything here is the C side
 * of that handshake, exported for the front door, which owns the face but
 * has no ANativeActivity of its own to speak JNI through.
 *
 * Every call may run on the viewer's thread, so the JNIEnv is attached on
 * first use and stays attached: the thread lives for the process, and a
 * detach it never reaches would leak nothing anyway.
 */
static struct android_app *g_app;

static JNIEnv *pick_env(void)
{
    JavaVM *vm;
    JNIEnv *env = NULL;

    if (g_app == NULL) {
        return NULL;
    }
    vm = g_app->activity->vm;
    if ((*vm)->GetEnv(vm, (void **)&env, JNI_VERSION_1_6) == JNI_OK) {
        return env;
    }
    if ((*vm)->AttachCurrentThread(vm, &env, NULL) != JNI_OK) {
        return NULL;
    }
    return env;
}

/* One method by name, exceptions cleared rather than propagated: a JNI
 * exception left pending aborts the process at the next call, and every
 * failure here already has a C-side answer (the drawn fallback browser). */
static int pick_call(const char *name, const char *sig, jvalue *args,
                     jvalue *ret, char kind)
{
    JNIEnv *env = pick_env();
    jclass cls;
    jmethodID mid;

    if (env == NULL) {
        return -1;
    }
    cls = (*env)->GetObjectClass(env, g_app->activity->clazz);
    if (cls == NULL) {
        return -1;
    }
    mid = (*env)->GetMethodID(env, cls, name, sig);
    (*env)->DeleteLocalRef(env, cls);
    if (mid == NULL) {
        (*env)->ExceptionClear(env);
        return -1;
    }
    switch (kind) {
    case 'v':
        (*env)->CallVoidMethodA(env, g_app->activity->clazz, mid, args);
        break;
    case 'z':
        ret->z = (*env)->CallBooleanMethodA(env, g_app->activity->clazz, mid,
                                            args);
        break;
    case 'i':
        ret->i = (*env)->CallIntMethodA(env, g_app->activity->clazz, mid,
                                        args);
        break;
    }
    if ((*env)->ExceptionCheck(env)) {
        (*env)->ExceptionClear(env);
        return -1;
    }
    return 0;
}

/* Fire the picker. 0 when the Intent went out; -1 sends the caller to the
 * drawn fallback browser. */
int mmo_android_rom_pick(void)
{
    char stale[600];
    const char *ext = getenv("PLATREVAMP_EXTERNAL_DIR");

    if (ext != NULL) {
        /* A leftover answer from a run that died mid-pick must not be read
         * as this pick's result. */
        snprintf(stale, sizeof stale, "%s/picked.uri", ext);
        remove(stale);
    }
    return pick_call("pickRom", "()V", NULL, NULL, 'v');
}

/* Poll for the answer. 1 with the URI (empty string = the player cancelled),
 * 0 while the picker is still up. */
int mmo_android_rom_picked(char *out, size_t cap)
{
    char path[600];
    const char *ext = getenv("PLATREVAMP_EXTERNAL_DIR");
    FILE *f;
    size_t n;

    if (ext == NULL) {
        return 0;
    }
    snprintf(path, sizeof path, "%s/picked.uri", ext);
    f = fopen(path, "rb");
    if (f == NULL) {
        return 0;
    }
    n = fread(out, 1, cap - 1, f);
    fclose(f);
    remove(path);
    out[n] = '\0';
    return 1;
}

/* Is the granted file still there and readable? The launcher's footer asks
 * this to stay honest after the file behind it is deleted. */
int mmo_android_rom_uri_ok(const char *uri)
{
    jvalue arg, ret;
    JNIEnv *env = pick_env();

    if (env == NULL) {
        return 0;
    }
    arg.l = (*env)->NewStringUTF(env, uri);
    ret.z = 0;
    if (pick_call("romOk", "(Ljava/lang/String;)Z", &arg, &ret, 'z') != 0) {
        ret.z = 0;
    }
    (*env)->DeleteLocalRef(env, arg.l);
    return ret.z ? 1 : 0;
}

/* The URI as a detached file descriptor, or -1. The caller owns it. */
int mmo_android_rom_uri_fd(const char *uri)
{
    jvalue arg, ret;
    JNIEnv *env = pick_env();

    if (env == NULL) {
        return -1;
    }
    arg.l = (*env)->NewStringUTF(env, uri);
    ret.i = -1;
    if (pick_call("romFd", "(Ljava/lang/String;)I", &arg, &ret, 'i') != 0) {
        ret.i = -1;
    }
    (*env)->DeleteLocalRef(env, arg.l);
    return ret.i;
}

/*
 * Hand a URL to whatever browses on this device -- the update notice's last
 * resort (android/src/mmo_update_notice.c) when the installer will not take
 * the package it fetched.
 *
 * FIRE AND FORGET, AND 0 SAYS LESS THAN IT LOOKS: the Java side posts the
 * Intent to the UI thread, so 0 means the ask reached it, not that a page
 * opened. A device with no browser at all cannot be told apart from here,
 * and there is nothing this app could do about one if it could.
 */
int mmo_android_open_url(const char *url)
{
    jvalue arg;
    JNIEnv *env = pick_env();
    int rc;

    if (env == NULL || url == NULL || url[0] == '\0') {
        return -1;
    }
    arg.l = (*env)->NewStringUTF(env, url);
    rc = pick_call("openUrl", "(Ljava/lang/String;)V", &arg, NULL, 'v');
    (*env)->DeleteLocalRef(env, arg.l);
    return rc;
}

/*
 * Hand a downloaded, proven APK to the package installer -- the activity's
 * installApk (platrevampActivity.java), which streams it into an installer
 * session and asks the system to confirm. The verdict comes back to
 * update.result under the private directory, which mmo_android_install_result
 * reads. Runs on the notice's worker thread, attached like every JNI call
 * here. 0 when the ask reached Java.
 */
int mmo_android_install_apk(const char *path)
{
    jvalue arg;
    JNIEnv *env = pick_env();
    int rc;

    if (env == NULL || path == NULL || path[0] == '\0') {
        return -1;
    }
    arg.l = (*env)->NewStringUTF(env, path);
    rc = pick_call("installApk", "(Ljava/lang/String;)V", &arg, NULL, 'v');
    (*env)->DeleteLocalRef(env, arg.l);
    return rc;
}

/* The installer's verdict, if one has arrived: 1 with the line in `out`
 * (and the file consumed), 0 while nothing has been said yet. The lines are
 * the activity's: "pending", "denied", "done", or "failed <reason>". */
int mmo_android_install_result(char *out, size_t cap)
{
    char path[600];
    const char *dir = getenv("PLATREVAMP_INTERNAL_DIR");
    FILE *f;
    size_t n;

    if (dir == NULL) {
        return 0;
    }
    snprintf(path, sizeof path, "%s/update.result", dir);
    f = fopen(path, "rb");
    if (f == NULL) {
        return 0;
    }
    n = fread(out, 1, cap - 1, f);
    fclose(f);
    remove(path);
    out[n] = '\0';
    return 1;
}

/* ================================================================= keyboard
 *
 * THE SYSTEM KEYBOARD, through the same doorbell. The activity supplies the
 * InputConnection the input method types into (platrevampActivity.java, "The
 * keyboard") and writes what is typed down a pipe made here. The read end
 * sits on this thread's looper, so a keystroke wakes the loop the way an
 * input event does and is handed to the shim (mmo_sdlshim_ime_bytes), which
 * turns it into the viewer's events and lays the window out above the keys.
 * The shim asks for the keyboard to be raised or put away through
 * mmo_android_ime_show, which crosses to Java from whichever thread opened
 * the field -- the picker's arrangement, attached on first use.
 */
#define LOOPER_ID_IME (LOOPER_ID_USER + 1)

static int g_ime_rd = -1;

static void ime_open(struct android_app *app)
{
    int fds[2];
    jvalue arg;

    if (pipe(fds) != 0) {
        LOGE("ime: no pipe: %s", strerror(errno));
        return;
    }
    fcntl(fds[0], F_SETFD, FD_CLOEXEC);
    fcntl(fds[1], F_SETFD, FD_CLOEXEC);
    fcntl(fds[0], F_SETFL, fcntl(fds[0], F_GETFL) | O_NONBLOCK);
    if (ALooper_addFd(app->looper, fds[0], LOOPER_ID_IME, ALOOPER_EVENT_INPUT,
                      NULL, NULL) != 1) {
        LOGE("ime: the looper would not take the pipe");
        close(fds[0]);
        close(fds[1]);
        return;
    }
    arg.i = fds[1];
    if (pick_call("imeAttach", "(I)V", &arg, NULL, 'v') != 0) {
        /* An activity without the keyboard's half: nothing is ever typed on
         * the glass, and a field is still usable from a real keyboard. */
        LOGE("ime: the activity has no imeAttach; no system keyboard");
        ALooper_removeFd(app->looper, fds[0]);
        close(fds[0]);
        close(fds[1]);
        return;
    }
    /* Java adopted the write end; it is Java's to close. */
    g_ime_rd = fds[0];
    LOGI("ime: pipe up");
}

/* The looper said the pipe is readable: everything in it goes to the shim.
 * Before the viewer owns the screen there is no field to type into. */
static void ime_drain(void)
{
    unsigned char buf[4096];
    ssize_t n;

    if (g_ime_rd < 0) {
        return;
    }
    while ((n = read(g_ime_rd, buf, sizeof buf)) > 0) {
        if (viewer_on()) {
            mmo_sdlshim_ime_bytes(buf, (size_t)n);
        }
    }
}

/* Raise (1) or put away (0) the keyboard. The shim's; any thread. */
void mmo_android_ime_show(int on)
{
    jvalue arg;

    if (g_ime_rd < 0) {
        return;
    }
    arg.z = on ? JNI_TRUE : JNI_FALSE;
    if (pick_call("imeShow", "(Z)V", &arg, NULL, 'v') != 0) {
        LOGE("ime: imeShow did not reach the activity");
    } else if (key_log()) {
        LOGI("ime: %s", on ? "raise" : "put away");
    }
}

void android_main(struct android_app *app)
{
    g_app = app;
    uint64_t t0 = now_ns(), last = t0;
    unsigned frames = 0, presented = 0, seconds = 0;
    uint32_t last_seq = 0;

    app->onAppCmd = on_cmd;
    app->onInputEvent = on_input;
    /*
     * THE NAVIGATION BAR OVERLAYS THE BOTTOM OF THE SURFACE. 4.3 measured
     * mAppBounds at 1920x1003 against an EGL surface of 1920x1080 -- 77 rows
     * the system draws over. A game takes the whole panel rather than laying
     * itself out inside 1003, so ask for it here, before the first frame.
     */
    ANativeActivity_setWindowFlags(app->activity, AWINDOW_FLAG_FULLSCREEN, 0);
    /* What this device is -- panel, cores, memory -- before anything
     * defaults on it. The window and the GL driver report themselves later. */
    mmo_device_probe(app);
    {
        /* The load base, because every address in a stall report or a crash is
         * relative to it and an app's /proc/self/maps is readable by nobody
         * else. addr2line against build/android/fused/libpokeplatinum.so takes
         * (address - base) straight to a line. */
        Dl_info info;

        if (dladdr((void *)(uintptr_t)android_main, &info) != 0) {
            LOGI("android_main: up, pid %d, lib base %p", getpid(),
                 info.dli_fbase);
        } else {
            LOGI("android_main: up, pid %d", getpid());
        }
    }
    ime_open(app);

    for (;;) {
        int events = 0, id;
        struct android_poll_source *src = NULL;
        /*
         * Block only when there is nothing to draw. With a surface up this
         * polls with no timeout and the pacing comes from eglSwapBuffers,
         * which is what makes "the device's rate" the device's and not a
         * number written here. When the VIEWER owns the screen this thread
         * draws nothing at all: it wakes for events and a ten-second
         * heartbeat, and everything else happens on the viewer's thread.
         */
        int timeout = viewer_on() ? 10000
                      : (g_egl.dpy == EGL_NO_DISPLAY) ? -1 : 0;
        int learn_ms = learn_tick();

        /* A hold waiting to be released wakes the loop when it is due,
         * not ten seconds later or never. */
        if (learn_ms >= 0 && (timeout < 0 || timeout > learn_ms)) {
            timeout = learn_ms;
        }

        while ((id = ALooper_pollOnce(timeout, NULL, &events,
                                      (void **)&src)) >= 0) {
            if (id == LOOPER_ID_IME) {
                ime_drain();
            } else if (src != NULL) {
                src->process(app, src);
            }
            if (app->destroyRequested != 0) {
                LOGI("android_main: %u frames, %u presented", frames,
                     presented);
                mmo_calibrate_flush();
                audio_stop();
                egl_down();
                /* THE ACTIVITY ENDING IS THE GAME ENDING, and the port has
                 * to hear it: its card is written through a flush that runs
                 * at exit, and so is the report an offline save is offered
                 * back to the server with (platrevamp_import.c). Returning
                 * here left the process to be killed with neither written.
                 * So the game is asked to quit the way the desktop window
                 * asks it -- the page's own quit flag -- given a few seconds
                 * to run its exit, and then the process exits either way,
                 * which runs those handlers too. */
                if (g_engine_started) {
                    struct platrevamp_view_shm *p = page();
                    int waited;

                    if (p != NULL) {
                        p->in_quit = 1;
                    }
                    for (waited = 0; waited < 40 && !g_engine_done; waited++) {
                        struct timespec ts = { 0, 100000000 };

                        nanosleep(&ts, NULL);
                    }
                    LOGI("android_main: exiting so the game's save and report"
                         " are written (%s)", g_engine_done ? "the game quit"
                                                            : "after a wait");
                    exit(0);
                }
                return;
            }
            timeout = 0;
        }

        if (viewer_on()) {
            /* The heartbeat: the game's publish rate, ten-secondly, so a
             * frozen viewer and a frozen game can be told apart in the log. */
            uint64_t now = now_ns();

            if (now - last >= 10000000000ull) {
                struct platrevamp_view_shm *p =
                    pc_view_local_page != NULL
                        ? pc_view_local_page(VIEW_CHAN, NULL)
                        : NULL;
                uint32_t seq = p != NULL ? p->seq : 0;
                double secs = (double)(now - last) / 1e9;

                /* The page's seq bumps TWICE a frame -- odd while the
                 * writer is in it, even when it is stable -- so the halving
                 * is what makes this the guest's frame rate rather than
                 * twice it. Without it the line said 120 fps for a game
                 * holding a perfectly ordinary 60, which is a number
                 * somebody reads as a bug and then goes looking for. */
                LOGI("game: published %.1f fps over %.0f s (viewer %s)",
                     (double)(seq - last_seq) / 2.0 / secs, secs,
                     mmo_sdlshim_active() ? "up" : "starting");
                /* The sound's own ledger, on the same heartbeat: this branch
                 * returns to the top of the loop, so the report below the
                 * present path never ran during a session. */
                audio_report();
                last_seq = seq;
                last = now;
            }
            continue;
        }

        if (g_egl.dpy == EGL_NO_DISPLAY) {
            continue;
        }

        /*
         * A CLEAR THAT MOVES. A still colour cannot tell a surface that is
         * presenting from one that froze three seconds ago, and that is the
         * exact failure this task is about, so the clear cycles slowly and a
         * person can see it is alive from across the room.
         */
        glViewport(0, 0, g_egl.w, g_egl.h);
        if (present_game_ready()) {
            glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            present_game();
        } else {
            /* NO GAME YET -- no cartridge, or the engine has not published a
             * first frame. A still colour cannot tell a surface that is
             * presenting from one that froze, so this one moves. */
            double t = (double)(now_ns() - t0) / 1e9;
            float r = (float)(0.5 + 0.5 * sin(t * 1.1));
            float g = (float)(0.5 + 0.5 * sin(t * 1.7 + 2.0));
            float b = (float)(0.5 + 0.5 * sin(t * 2.3 + 4.0));

            glClearColor(r * 0.35f, g * 0.35f, b * 0.45f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
        }
        frames++;
        if (eglSwapBuffers(g_egl.dpy, g_egl.surf)) {
            presented++;
        } else {
            EGLint e = eglGetError();
            LOGW("egl: swap failed 0x%x", e);
            if (e == EGL_BAD_SURFACE || e == EGL_CONTEXT_LOST) {
                egl_down();
            }
        }

        {
            uint64_t now = now_ns();
            if (now - last >= 1000000000ull) {
                /*
                 * TWO RATES, AND THEY ARE NOT THE SAME NUMBER. The surface
                 * presents at the panel's rate whether or not the game made a
                 * new picture; the game publishes at its own. A gap between
                 * them is a game that is not keeping up, and it shows up in
                 * the sound long before it shows up in the picture -- the
                 * mixer makes one frame's audio per game frame, so a game at
                 * 56 fps makes 7% too little of it.
                 */
                uint32_t seq = (g_page != NULL) ? g_page->seq : 0;
                double secs = (double)(now - last) / 1e9;

                /*
                 * touch_wanted is the game saying, from inside its own
                 * process, that it has the SDK's touch auto-sampling running
                 * -- which nothing outside one can see. It is what says when
                 * the pen is worth trying, and 4.8's player wants to know.
                 */
                LOGI("surface: %u presented in %.2f s -- %.1f fps, %dx%d;"
                     " game published %.1f fps; pen %s",
                     presented, secs, presented / secs, g_egl.w, g_egl.h,
                     (double)(seq - last_seq) / secs,
                     (g_page != NULL && g_page->touch_wanted)
                         ? "WANTED" : "not asked for");
                last_seq = seq;
                presented = 0;
                last = now;
                audio_start();          /* no-op once it is up */
                if (++seconds % 10 == 0) {
                    audio_report();
                }
            }
        }
    }
}
