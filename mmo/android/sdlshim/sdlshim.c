/*
 * sdlshim.c -- SDL.h's implementation: the desktop viewer on the app's GLES2.
 *
 * One GL program, four modes (texture as-is, .bgra, .bgr-opaque, solid),
 * because the viewer's whole vocabulary is "a coloured rectangle, a clipped
 * region, a tinted texture". Textures upload raw and the shader unswizzles,
 * so the per-frame game textures cost no CPU pass. Coordinates arrive in the
 * viewer's logical space and are multiplied by PLATREVAMP_UI_SCALE (default 2)
 * on the way to the glass: a 16 px desktop UI is unreadable at 403 dpi, and
 * an exact integer multiple keeps every game pixel square.
 *
 * THREADS. Every SDL_* call comes from the viewer's own thread, which also
 * owns the EGL context. The glue thread only pushes events and levels under
 * one mutex; the AAudio thread calls the viewer's callback under the audio
 * mutex, which is exactly the locking SDL_LockAudioDevice promises.
 *
 * THE SURFACE COMES AND GOES. Home tears the window down and back; the
 * context survives, the surface does not. Draw calls no-op while there is no
 * surface and RenderPresent waits for the next one, so the viewer's loop
 * simply stalls a frame instead of drawing on a corpse. set_window(NULL)
 * blocks until the render thread has let go, because the window is invalid
 * the moment APP_CMD_TERM_WINDOW returns.
 *
 * THE KEYBOARD IS THE SYSTEM'S. While SDL_StartTextInput is on, the device's
 * own input method is up, and what is typed on it arrives as bytes down a
 * pipe and becomes the SDL_TEXTINPUT / KEYDOWN events a desktop keyboard
 * makes, so view_input.c does not know the difference. The window lays
 * itself out above it. See "The keyboard" below.
 */

#include "SDL.h"
#include "sdlshim_android.h"

#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <EGL/eglext.h>
#include <GLES2/gl2ext.h>
#include "view_hd3d.h"
#include "pc_gpu3d_gl.h"
#include "pc_gpu3d_combine.h"
#include <aaudio/AAudio.h>
#include <android/log.h>
#include <dlfcn.h>
#include <errno.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

#include "view_font.h"   /* the 5x7: the pad's labels with no FreeType */

/* mmo_device.c, the app's own; declared here rather than through its header
 * because the shim's include path is the viewer's, not the app's. */
void mmo_device_note_gl(const char *renderer);

#define TAG "platrevamp.sdl"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, TAG, __VA_ARGS__)

static char g_err[256] = "no error";

static void set_err(const char *msg)
{
    snprintf(g_err, sizeof g_err, "%s", msg);
}

const char *SDL_GetError(void)
{
    return g_err;
}

int SDL_Init(Uint32 flags) { (void)flags; return 0; }
int SDL_InitSubSystem(Uint32 flags) { (void)flags; return 0; }
void SDL_Quit(void) {}

/* The one hint the viewer sets: the scale filter, read at texture creation. */
static int g_hint_linear = 1;

int SDL_SetHint(const char *name, const char *value)
{
    if (name != NULL && strcmp(name, SDL_HINT_RENDER_SCALE_QUALITY) == 0)
        g_hint_linear = value != NULL && strcmp(value, "nearest") != 0;
    return 1;
}

/* ------------------------------------------------------------------ */
/* Time                                                                */
/* ------------------------------------------------------------------ */

static uint64_t now_ns(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

static uint64_t ticks_base(void)
{
    static uint64_t base;

    if (base == 0)
        base = now_ns();
    return base;
}

Uint64 SDL_GetTicks64(void)
{
    return (now_ns() - ticks_base()) / 1000000ull;
}

Uint32 SDL_GetTicks(void)
{
    return (Uint32)SDL_GetTicks64();
}

void SDL_Delay(Uint32 ms)
{
    struct timespec ts;

    ts.tv_sec = ms / 1000u;
    ts.tv_nsec = (long)(ms % 1000u) * 1000000L;
    nanosleep(&ts, NULL);
}

Uint64 SDL_GetPerformanceCounter(void) { return now_ns(); }
Uint64 SDL_GetPerformanceFrequency(void) { return 1000000000ull; }

/* ------------------------------------------------------------------ */
/* Shared state: the glue thread's half                                */
/* ------------------------------------------------------------------ */

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_cond = PTHREAD_COND_INITIALIZER;

static ANativeWindow *g_window;         /* the framework's, under g_lock */
static int g_window_gen;                /* bumped every set_window() */
static int g_have_surface;              /* render thread holds an EGL surface */
static int g_release_asked;            /* set_window(NULL) is waiting */

static int g_active;                    /* SDL_CreateRenderer succeeded */

#define EVQ_MAX 256
static SDL_Event g_evq[EVQ_MAX];
static unsigned g_ev_head, g_ev_tail;

static Uint8 g_keystate[SDL_NUM_SCANCODES];
static Uint8 g_buttons[SDL_CONTROLLER_BUTTON_MAX];
/*
 * A LEVEL THAT NOBODY SAMPLED IS A PRESS THAT NEVER HAPPENED. The viewer
 * reads buttons and keys as levels once per frame; `adb shell input
 * keyevent` delivers down and up microseconds apart, entirely inside one
 * frame, and a real button can bounce the same way. So an up whose down no
 * frame has read yet is DEFERRED: Present ends a frame, and only a level
 * that survived one whole frame may clear. A held button is unaffected.
 */
static Uint8 g_button_frames[SDL_CONTROLLER_BUTTON_MAX];
static Uint8 g_button_pending_up[SDL_CONTROLLER_BUTTON_MAX];
static Uint8 g_key_frames[SDL_NUM_SCANCODES];
static Uint8 g_key_pending_up[SDL_NUM_SCANCODES];
static Sint16 g_axis_x, g_axis_y;
static int g_mouse_x, g_mouse_y;        /* logical */
static Uint32 g_mouse_mask;

static int g_textinput;                 /* SDL_StartTextInput level */
static int g_background;                /* app is paused */
static int g_ime_inset;                 /* device rows the keyboard covers */

static void push_event(const SDL_Event *ev)
{
    unsigned next = (g_ev_head + 1u) % EVQ_MAX;

    if (next == g_ev_tail) {
        g_ev_tail = (g_ev_tail + 1u) % EVQ_MAX;   /* drop the oldest */
    }
    g_evq[g_ev_head] = *ev;
    g_ev_head = next;
}

int SDL_PollEvent(SDL_Event *ev)
{
    int got = 0;

    pthread_mutex_lock(&g_lock);
    if (g_ev_tail != g_ev_head) {
        *ev = g_evq[g_ev_tail];
        g_ev_tail = (g_ev_tail + 1u) % EVQ_MAX;
        got = 1;
    }
    pthread_mutex_unlock(&g_lock);
    return got;
}

const Uint8 *SDL_GetKeyboardState(int *numkeys)
{
    if (numkeys != NULL)
        *numkeys = SDL_NUM_SCANCODES;
    return g_keystate;
}

SDL_Keymod SDL_GetModState(void) { return KMOD_NONE; }

Uint32 SDL_GetMouseState(int *x, int *y)
{
    Uint32 m;

    pthread_mutex_lock(&g_lock);
    if (x != NULL) *x = g_mouse_x;
    if (y != NULL) *y = g_mouse_y;
    m = g_mouse_mask;
    pthread_mutex_unlock(&g_lock);
    return m;
}

SDL_Scancode SDL_GetScancodeFromName(const char *name)
{
    static const struct { const char *n; SDL_Scancode sc; } kNames[] = {
        { "Return", SDL_SCANCODE_RETURN }, { "Space", SDL_SCANCODE_SPACE },
        { "Backspace", SDL_SCANCODE_BACKSPACE }, { "Tab", SDL_SCANCODE_TAB },
        { "Up", SDL_SCANCODE_UP }, { "Down", SDL_SCANCODE_DOWN },
        { "Left", SDL_SCANCODE_LEFT }, { "Right", SDL_SCANCODE_RIGHT },
    };
    unsigned i;

    if (name == NULL || name[0] == '\0')
        return SDL_SCANCODE_UNKNOWN;
    if (name[1] == '\0') {
        char c = name[0];

        if (c >= 'a' && c <= 'z') return (SDL_Scancode)(SDL_SCANCODE_A + c - 'a');
        if (c >= 'A' && c <= 'Z') return (SDL_Scancode)(SDL_SCANCODE_A + c - 'A');
    }
    for (i = 0; i < sizeof kNames / sizeof kNames[0]; i++)
        if (strcasecmp(kNames[i].n, name) == 0) return kNames[i].sc;
    return SDL_SCANCODE_UNKNOWN;
}

static int g_clipboard_only; /* nothing reads it back; keep the last set */

int SDL_SetClipboardText(const char *text)
{
    (void)text;
    g_clipboard_only = 1;
    return 0;
}

/* ------------------------------------------------------------------ */
/* Game controller: one pad, levels the glue thread writes             */
/* ------------------------------------------------------------------ */

static SDL_GameController *const GC = (SDL_GameController *)&g_buttons;

int SDL_NumJoysticks(void) { return 1; }
int SDL_IsGameController(int index) { return index == 0; }

SDL_GameController *SDL_GameControllerOpen(int index)
{
    return index == 0 ? GC : NULL;
}

void SDL_GameControllerClose(SDL_GameController *gc) { (void)gc; }

const char *SDL_GameControllerName(SDL_GameController *gc)
{
    (void)gc;
    return "RG556";
}

Uint8 SDL_GameControllerGetButton(SDL_GameController *gc,
                                  SDL_GameControllerButton button)
{
    (void)gc;
    if ((int)button < 0 || (int)button >= SDL_CONTROLLER_BUTTON_MAX)
        return 0;
    return g_buttons[button];
}

Sint16 SDL_GameControllerGetAxis(SDL_GameController *gc,
                                 SDL_GameControllerAxis axis)
{
    (void)gc;
    if (axis == SDL_CONTROLLER_AXIS_LEFTX) return g_axis_x;
    if (axis == SDL_CONTROLLER_AXIS_LEFTY) return g_axis_y;
    return 0;
}

SDL_Joystick *SDL_GameControllerGetJoystick(SDL_GameController *gc)
{
    (void)gc;
    return (SDL_Joystick *)GC;
}

SDL_JoystickID SDL_JoystickInstanceID(SDL_Joystick *js)
{
    (void)js;
    return 0;
}

/* ------------------------------------------------------------------ */
/* EGL + the one program                                               */
/* ------------------------------------------------------------------ */

static EGLDisplay g_dpy = EGL_NO_DISPLAY;
static EGLConfig g_cfg;
static EGLContext g_ctx = EGL_NO_CONTEXT;
static EGLSurface g_surf = EGL_NO_SURFACE;
static int g_surf_gen = -1;             /* window generation the surface is on */
static int g_dev_w, g_dev_h;            /* device pixels */
static int g_scale = 2;                 /* logical -> device */
static int g_gles_major;                /* the context's ES major, as GL_VERSION says */

static GLuint g_prog;
static GLint g_a_pos, g_a_uv, g_u_screen, g_u_mode, g_u_color, g_u_tex;

/* Draw state (viewer thread only). */
static Uint8 g_draw_r = 0, g_draw_g = 0, g_draw_b = 0, g_draw_a = 255;
static SDL_BlendMode g_draw_blend = SDL_BLENDMODE_NONE;
static SDL_Rect g_clip;                 /* logical; w<=0 means none */
static int g_blend_on = -1;             /* GL blend cache */

static const char kVert[] =
    "attribute vec2 a_pos;\n"
    "attribute vec2 a_uv;\n"
    "uniform vec2 u_screen;\n"
    "varying vec2 v_uv;\n"
    "void main() {\n"
    "  vec2 c = a_pos / u_screen * 2.0 - 1.0;\n"
    "  gl_Position = vec4(c.x, -c.y, 0.0, 1.0);\n"
    "  v_uv = a_uv;\n"
    "}\n";

static const char kFrag[] =
    "precision mediump float;\n"
    "varying vec2 v_uv;\n"
    "uniform sampler2D u_tex;\n"
    "uniform int u_mode;\n"
    "uniform vec4 u_color;\n"
    "void main() {\n"
    "  vec4 t;\n"
    "  if (u_mode == 0) t = texture2D(u_tex, v_uv);\n"
    "  else if (u_mode == 1) t = texture2D(u_tex, v_uv).bgra;\n"
    "  else if (u_mode == 2) t = vec4(texture2D(u_tex, v_uv).bgr, 1.0);\n"
    "  else t = vec4(1.0);\n"
    "  gl_FragColor = t * u_color;\n"
    "}\n";

static GLuint compile(GLenum type, const char *src)
{
    GLuint s = glCreateShader(type);
    GLint ok = 0;

    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[256];

        glGetShaderInfoLog(s, sizeof log, NULL, log);
        LOGE("shader: %s", log);
    }
    return s;
}

static int gl_ready(void)
{
    return g_surf != EGL_NO_SURFACE;
}

/*
 * THE PANEL AT THE GAME'S RATE, where the system lets a window say so. A 90
 * or 120 Hz phone otherwise refreshes this window at the panel's own rate,
 * and every refresh is a whole present -- the viewer's copy and upload, the
 * HD combine, the swap -- for a picture the game made once per sixtieth.
 * Nothing in the game's pacer changes: it reads the refreshes the viewer
 * marks (platform.h, "the display's own clock") and follows a panel that is
 * a whole multiple of the console's frame, as 60 and 120 are, and keeps its
 * own clock on one that is not, as 90 is. A 90 Hz panel the system moves to
 * 60 is therefore one it starts following, by the rule it already had.
 *
 * ANativeWindow_setFrameRate is API 30 and this library loads on 26, so it
 * is looked up rather than linked: an older device simply never asks. Plain
 * setFrameRate, which only switches the panel when the switch is seamless --
 * the variant that may blank the screen to switch would do it on every
 * return from Home. PLATREVAMP_WINDOW_HZ overrides the rate, and 0 leaves the
 * panel alone, for the A/B on a device. Asked once per surface, because the
 * vote belongs to the window and a new window has none.
 */
typedef int32_t (*shim_set_frame_rate_fn)(ANativeWindow *, float, int8_t);

static void window_frame_rate(ANativeWindow *win)
{
    static int looked;
    static shim_set_frame_rate_fn set_rate;
    /* The console's own frame, platform.c's VSYNC_GUEST_FRAME_NS. */
    static float hz = 1e9f / 16715113.0f;
    int32_t rc;

    if (!looked) {
        const char *e = getenv("PLATREVAMP_WINDOW_HZ");

        looked = 1;
        if (e != NULL && *e != '\0')
            hz = (float)atof(e);
        set_rate = (shim_set_frame_rate_fn)dlsym(RTLD_DEFAULT,
                                                 "ANativeWindow_setFrameRate");
        if (set_rate == NULL)
            LOGI("window: no ANativeWindow_setFrameRate before API 30; the"
                 " panel keeps its own rate");
    }
    if (set_rate == NULL || hz <= 0.0f)
        return;
    rc = set_rate(win, hz, ANATIVEWINDOW_FRAME_RATE_COMPATIBILITY_DEFAULT);
    LOGI("window: asked the panel for %.2f Hz (%s)", hz,
         rc == 0 ? "taken as a vote" : "refused");
}

/*
 * THE CONTEXT IS LOST, which Android may do after a GPU reset or a power
 * event, and which no other error here resembles: every object the context
 * held is gone, so retaking the surface cannot help -- eglMakeCurrent fails
 * on the dead context and the wait for a window that will take a surface
 * becomes a wait for ever. Rebuilding is not on offer. The shim's own
 * programs and textures could be made again, but the viewer's textures hold
 * pictures only the GPU ever had (the font atlases, the theme), the engine's
 * producer shares this display and its kept images and fences died with it,
 * and neither of them has a way back. A session that came back with blank
 * glyphs and no 3D would be worse than one that ends, so it ends: a line in
 * the log saying why, and exit(), which runs this library's handlers (the
 * card flush, the offline report -- mmo_android_main.c's __wrap_exit) and
 * not the driver's. Never called with g_lock held, so a handler that takes
 * it cannot deadlock behind the thread that is exiting.
 */
static void shim_context_lost(const char *where) __attribute__((noreturn));
static void shim_context_lost(const char *where)
{
    LOGE("egl: the context is lost (%s); nothing it held survives and"
         " nothing that drew through it can rebuild, so the app ends here",
         where);
    exit(1);
}

/* Take (or retake) the window surface. Called on the viewer thread with the
 * lock held; returns holding it too. 0 taken, -1 not taken (wait for another
 * window), -2 the context is lost (shim_context_lost, after the unlock). */
static int surface_up_locked(void)
{
    ANativeWindow *win = g_window;
    EGLint fmt = 0;

    if (win == NULL)
        return -1;
    eglGetConfigAttrib(g_dpy, g_cfg, EGL_NATIVE_VISUAL_ID, &fmt);
    ANativeWindow_setBuffersGeometry(win, 0, 0, fmt);
    g_surf = eglCreateWindowSurface(g_dpy, g_cfg, win, NULL);
    if (g_surf == EGL_NO_SURFACE) {
        LOGE("egl: no window surface (0x%x)", eglGetError());
        return -1;
    }
    if (!eglMakeCurrent(g_dpy, g_surf, g_surf, g_ctx)) {
        EGLint e = eglGetError();

        LOGE("egl: cannot make current (0x%x)", e);
        eglDestroySurface(g_dpy, g_surf);
        g_surf = EGL_NO_SURFACE;
        return e == EGL_CONTEXT_LOST ? -2 : -1;
    }
    eglSwapInterval(g_dpy, 1);
    window_frame_rate(win);
    {
        EGLint w = 0, h = 0;

        eglQuerySurface(g_dpy, g_surf, EGL_WIDTH, &w);
        eglQuerySurface(g_dpy, g_surf, EGL_HEIGHT, &h);
        g_dev_w = w;
        g_dev_h = h;
    }
    g_surf_gen = g_window_gen;
    g_have_surface = 1;
    g_blend_on = -1;
    LOGI("egl: surface %dx%d (ui scale %d)", g_dev_w, g_dev_h, g_scale);
    return 0;
}

static void surface_down_locked(void)
{
    if (g_surf == EGL_NO_SURFACE)
        return;
    eglMakeCurrent(g_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroySurface(g_dpy, g_surf);
    g_surf = EGL_NO_SURFACE;
    g_have_surface = 0;
    pthread_cond_broadcast(&g_cond);
}

void mmo_sdlshim_set_window(ANativeWindow *win)
{
    LOGI("window: %s (gen %d)", win != NULL ? "granted" : "revoked",
         g_window_gen + 1);
    pthread_mutex_lock(&g_lock);
    g_window = win;
    g_window_gen++;
    if (win == NULL)
        g_ime_inset = 0;        /* the keyboard went with the window */
    if (win == NULL && g_have_surface) {
        /* Block until the render thread lets the old surface go: the window
         * is invalid the moment the caller's TERM_WINDOW returns. Keyed on
         * the surface and not on g_active, because CreateRenderer takes a
         * surface before it declares the renderer up. */
        g_release_asked = 1;
        pthread_cond_broadcast(&g_cond);
        while (g_have_surface)
            pthread_cond_wait(&g_cond, &g_lock);
        g_release_asked = 0;
    }
    pthread_cond_broadcast(&g_cond);
    pthread_mutex_unlock(&g_lock);
}

int mmo_sdlshim_active(void)
{
    return g_active;
}

/* ------------------------------------------------------------------ */
/* Window & renderer objects                                           */
/* ------------------------------------------------------------------ */

static struct SDL_Window { int unused; } g_win_obj;
static struct SDL_Renderer { int unused; } g_ren_obj;

void mmo_sdlshim_push_quit(void);

static pthread_t g_render_thread;

/* The viewer loop answers SDL_QUIT by closing its renderer, and g_active
 * going down is that, seen from here. An exit() raised ON the render thread
 * itself needs none of it: that thread is in exit, not in the driver. */
static void shim_exit_sync(void)
{
    int i;

    if (!g_active)
        return;
    if (pthread_equal(pthread_self(), g_render_thread)) {
        LOGI("exit: from the render thread itself");
        return;
    }
    LOGI("exit: parking the viewer");
    mmo_sdlshim_push_quit();
    for (i = 0; i < 40 && g_active; i++)
        usleep(50 * 1000);
    LOGI("exit: viewer %s", g_active ? "is parked; leaving it" : "closed");
}

SDL_Window *SDL_CreateWindow(const char *title, int x, int y, int w, int h,
                             Uint32 flags)
{
    (void)title; (void)x; (void)y; (void)w; (void)h; (void)flags;
    return &g_win_obj;
}

void SDL_DestroyWindow(SDL_Window *win) { (void)win; }

/* The one window is always the one the keys go to. */
SDL_Window *SDL_GetKeyboardFocus(void) { return &g_win_obj; }

int SDL_SetRelativeMouseMode(SDL_bool enabled)
{
    return enabled ? -1 : 0;
}

void SDL_SetWindowTitle(SDL_Window *win, const char *title)
{
    (void)win;
    /* The desktop title bar is where "stalled" is said; here it is a line. */
    if (title != NULL)
        LOGI("title: %s", title);
}

void SDL_SetWindowSize(SDL_Window *win, int w, int h)
{
    (void)win; (void)w; (void)h;
}

/* The rows of glass the viewer may lay itself out on: the surface, less
 * whatever the keyboard covers ("The keyboard", below). An inset that would
 * leave under a quarter of the glass is not a keyboard and is ignored. */
static int out_h(void)
{
    int h = g_dev_h - g_ime_inset;

    return h > g_dev_h / 4 ? h : g_dev_h;
}

void SDL_GetWindowSize(SDL_Window *win, int *w, int *h)
{
    (void)win;
    if (w != NULL) *w = g_dev_w / g_scale;
    if (h != NULL) *h = out_h() / g_scale;
}

int SDL_SetWindowFullscreen(SDL_Window *win, Uint32 flags)
{
    (void)win; (void)flags;
    return 0;
}

Uint32 SDL_GetWindowFlags(SDL_Window *win)
{
    (void)win;
    return SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_INPUT_FOCUS;
}

int SDL_GetWindowDisplayIndex(SDL_Window *win) { (void)win; return 0; }

int SDL_GetDisplayUsableBounds(int display, SDL_Rect *rect)
{
    (void)display;
    if (rect == NULL)
        return -1;
    rect->x = 0;
    rect->y = 0;
    rect->w = g_dev_w > 0 ? g_dev_w / g_scale : 960;
    rect->h = g_dev_h > 0 ? out_h() / g_scale : 540;
    return 0;
}

void SDL_RaiseWindow(SDL_Window *win) { (void)win; }
int SDL_SetWindowInputFocus(SDL_Window *win) { (void)win; return 0; }
const char *SDL_GetCurrentVideoDriver(void) { return "android-gles2"; }

SDL_Renderer *SDL_CreateRenderer(SDL_Window *win, int index, Uint32 flags)
{
    const EGLint want3[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT_KHR,
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
        EGL_DEPTH_SIZE, 0,
        EGL_NONE
    };
    const EGLint want2[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
        EGL_DEPTH_SIZE, 0,
        EGL_NONE
    };
    const EGLint ctx3[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
    const EGLint ctx2[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
    EGLint n = 0;
    int asked = 3;

    (void)win; (void)index; (void)flags;
    /* The front door and the viewer both ask; the screen is one. The second
     * caller gets the renderer the first one brought up, GL state and all. */
    if (g_active)
        return &g_ren_obj;
    {
        const char *e = getenv("PLATREVAMP_UI_SCALE");

        if (e != NULL && *e != '\0') {
            g_scale = atoi(e);
            if (g_scale < 1) g_scale = 1;
            if (g_scale > 4) g_scale = 4;
        }
    }
    g_dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (g_dpy == EGL_NO_DISPLAY || !eglInitialize(g_dpy, NULL, NULL)) {
        set_err("no EGL display");
        return NULL;
    }
    /*
     * ES 3 FIRST, AND ASKED FOR BY NAME. The viewer's own program is ES 2,
     * but the HD combine (pc_gpu3d_combine.h) is `#version 300 es` with
     * integer textures and glUniform1ui, and a context asked for as ES 2 is
     * an ES 3 one only because Android's drivers happen to hand out the
     * newest they have -- which EGL does not promise. A display with no ES 3
     * config or context falls back to ES 2, and mmo_sdlshim_hd3d_ready then
     * refuses, so such a device keeps the readback path it always had.
     */
    g_ctx = EGL_NO_CONTEXT;
    if (eglChooseConfig(g_dpy, want3, &g_cfg, 1, &n) && n >= 1)
        g_ctx = eglCreateContext(g_dpy, g_cfg, EGL_NO_CONTEXT, ctx3);
    if (g_ctx == EGL_NO_CONTEXT) {
        asked = 2;
        n = 0;
        if (!eglChooseConfig(g_dpy, want2, &g_cfg, 1, &n) || n < 1) {
            set_err("no ES2 8888 window config");
            return NULL;
        }
        g_ctx = eglCreateContext(g_dpy, g_cfg, EGL_NO_CONTEXT, ctx2);
        if (g_ctx == EGL_NO_CONTEXT) {
            set_err("no ES2 context");
            return NULL;
        }
    }
    LOGI("renderer: EGL up (asked for ES %d), waiting for the window", asked);

    /* Wait for the framework's first window, then take it. */
    pthread_mutex_lock(&g_lock);
    while (g_window == NULL)
        pthread_cond_wait(&g_cond, &g_lock);
    if (surface_up_locked() != 0) {
        pthread_mutex_unlock(&g_lock);
        set_err("no EGL surface");
        return NULL;
    }
    pthread_mutex_unlock(&g_lock);

    g_prog = glCreateProgram();
    glAttachShader(g_prog, compile(GL_VERTEX_SHADER, kVert));
    glAttachShader(g_prog, compile(GL_FRAGMENT_SHADER, kFrag));
    glLinkProgram(g_prog);
    {
        GLint ok = 0;

        glGetProgramiv(g_prog, GL_LINK_STATUS, &ok);
        if (!ok) {
            set_err("GL program did not link");
            return NULL;
        }
    }
    g_a_pos = glGetAttribLocation(g_prog, "a_pos");
    g_a_uv = glGetAttribLocation(g_prog, "a_uv");
    g_u_screen = glGetUniformLocation(g_prog, "u_screen");
    g_u_mode = glGetUniformLocation(g_prog, "u_mode");
    g_u_color = glGetUniformLocation(g_prog, "u_color");
    g_u_tex = glGetUniformLocation(g_prog, "u_tex");
    glUseProgram(g_prog);
    glUniform1i(g_u_tex, 0);
    glActiveTexture(GL_TEXTURE0);
    glEnableVertexAttribArray((GLuint)g_a_pos);
    glEnableVertexAttribArray((GLuint)g_a_uv);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);

    g_clip.w = 0;
    g_render_thread = pthread_self();
    g_active = 1;
    /* Registered HERE, after eglInitialize, and the order is the point: the
     * Mali driver put its own exit-time destructors on the list when EGL
     * loaded it a moment ago, and exit() runs the list backwards. This hook
     * lands after them, so it runs first, parks the viewer, and only then
     * may the driver dismantle itself -- the other order was a segfault in
     * libGLES_mali on every dead session (the game ends one with exit(1)). */
    atexit(shim_exit_sync);
    /* What the driver GAVE, which is what the combine has to run on: an ES 2
     * ask may still come back as 3, and that device keeps the GPU combine
     * it always had. "OpenGL ES 3.2 ..." by the ES spec's own format. */
    {
        const char *ver = (const char *)glGetString(GL_VERSION);

        g_gles_major = 2;
        if (ver != NULL && sscanf(ver, "OpenGL ES %d", &g_gles_major) != 1)
            g_gles_major = 2;
        LOGI("renderer: asked for ES %d, got %s", asked,
             ver != NULL ? ver : "(no GL_VERSION)");
    }
    LOGI("renderer: up, %s", (const char *)glGetString(GL_RENDERER));
    /* The driver's name is a fact about the device the defaults read
     * (mmo_device.c): a software rasteriser caps the 3D scale. */
    mmo_device_note_gl((const char *)glGetString(GL_RENDERER));
    return &g_ren_obj;
}

void SDL_DestroyRenderer(SDL_Renderer *ren)
{
    (void)ren;
    pthread_mutex_lock(&g_lock);
    surface_down_locked();
    pthread_mutex_unlock(&g_lock);
    g_active = 0;
}

int SDL_GetRendererInfo(SDL_Renderer *ren, SDL_RendererInfo *info)
{
    (void)ren;
    if (info == NULL)
        return -1;
    info->name = "gles2-shim";
    info->flags = SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC;
    /* The three tex_mode() uploads, XRGB first: it is the frame's own. */
    info->num_texture_formats = 3;
    info->texture_formats[0] = SDL_PIXELFORMAT_XRGB8888;
    info->texture_formats[1] = SDL_PIXELFORMAT_ARGB8888;
    info->texture_formats[2] = SDL_PIXELFORMAT_ABGR8888;
    return 0;
}

const char *SDL_GetPixelFormatName(Uint32 format)
{
    switch (format) {
    case SDL_PIXELFORMAT_XRGB8888: return "SDL_PIXELFORMAT_XRGB8888";
    case SDL_PIXELFORMAT_ARGB8888: return "SDL_PIXELFORMAT_ARGB8888";
    case SDL_PIXELFORMAT_ABGR8888: return "SDL_PIXELFORMAT_ABGR8888";
    default:                       return "SDL_PIXELFORMAT_UNKNOWN";
    }
}

int SDL_GetRendererOutputSize(SDL_Renderer *ren, int *w, int *h)
{
    (void)ren;
    if (w != NULL) *w = g_dev_w / g_scale;
    if (h != NULL) *h = out_h() / g_scale;
    return 0;
}

/* ------------------------------------------------------------------ */
/* Textures                                                            */
/* ------------------------------------------------------------------ */

struct SDL_Texture {
    GLuint id;
    int w, h;
    Uint32 format;
    int access;
    SDL_BlendMode blend;
    Uint8 cr, cg, cb, ca;
    void *shadow;                /* streaming lock buffer, w*4 pitch */
    SDL_Rect locked;
    /* The last upload that started at the corner: the caller's pixels, its
     * pitch and size. Read only by the HD combine, in the same viewer frame
     * as the upload, to tell a composite that did not change (see "The 3D
     * layer on the GPU"); NULL after an upload anywhere else. */
    const unsigned char *up_px;
    int up_pitch, up_w, up_h;
};

static int tex_mode(const SDL_Texture *t)
{
    switch (t->format) {
    case SDL_PIXELFORMAT_ABGR8888: return 0;   /* memory R,G,B,A */
    case SDL_PIXELFORMAT_ARGB8888: return 1;   /* memory B,G,R,A */
    default:                       return 2;   /* XRGB: B,G,R,x, opaque */
    }
}

SDL_Texture *SDL_CreateTexture(SDL_Renderer *ren, Uint32 format, int access,
                               int w, int h)
{
    SDL_Texture *t;
    GLint filter = g_hint_linear ? GL_LINEAR : GL_NEAREST;

    (void)ren;
    if (!gl_ready() || w < 1 || h < 1) {
        set_err("no surface to create a texture on");
        return NULL;
    }
    t = calloc(1, sizeof *t);
    if (t == NULL)
        return NULL;
    t->w = w;
    t->h = h;
    t->format = format;
    t->access = access;
    t->blend = SDL_BLENDMODE_NONE;
    t->cr = t->cg = t->cb = t->ca = 255;
    glGenTextures(1, &t->id);
    glBindTexture(GL_TEXTURE_2D, t->id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA,
                 GL_UNSIGNED_BYTE, NULL);
    if (access == SDL_TEXTUREACCESS_STREAMING) {
        t->shadow = calloc((size_t)w * (size_t)h, 4);
        if (t->shadow == NULL) {
            glDeleteTextures(1, &t->id);
            free(t);
            return NULL;
        }
    }
    return t;
}

void SDL_DestroyTexture(SDL_Texture *tex)
{
    if (tex == NULL)
        return;
    if (gl_ready())
        glDeleteTextures(1, &tex->id);
    free(tex->shadow);
    free(tex);
}

static void tex_upload(SDL_Texture *t, int x, int y, int w, int h,
                       const void *pixels, int pitch)
{
    if (!gl_ready())
        return;
    if (x == 0 && y == 0) {
        t->up_px = pixels;
        t->up_pitch = pitch;
        t->up_w = w;
        t->up_h = h;
    } else {
        t->up_px = NULL;
    }
    glBindTexture(GL_TEXTURE_2D, t->id);
    if (pitch == w * 4) {
        glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, w, h, GL_RGBA,
                        GL_UNSIGNED_BYTE, pixels);
    } else {
        /* ES2 has no UNPACK_ROW_LENGTH; feed it row by row. */
        const unsigned char *p = pixels;
        int r;

        for (r = 0; r < h; r++)
            glTexSubImage2D(GL_TEXTURE_2D, 0, x, y + r, w, 1, GL_RGBA,
                            GL_UNSIGNED_BYTE, p + (size_t)r * (size_t)pitch);
    }
}

int SDL_UpdateTexture(SDL_Texture *tex, const SDL_Rect *rect,
                      const void *pixels, int pitch)
{
    int x = 0, y = 0, w, h;

    if (tex == NULL || pixels == NULL)
        return -1;
    w = tex->w;
    h = tex->h;
    if (rect != NULL) {
        x = rect->x;
        y = rect->y;
        w = rect->w;
        h = rect->h;
    }
    tex_upload(tex, x, y, w, h, pixels, pitch);
    return 0;
}

int SDL_LockTexture(SDL_Texture *tex, const SDL_Rect *rect, void **pixels,
                    int *pitch)
{
    if (tex == NULL || tex->shadow == NULL || pixels == NULL || pitch == NULL)
        return -1;
    if (rect != NULL)
        tex->locked = *rect;
    else {
        tex->locked.x = 0;
        tex->locked.y = 0;
        tex->locked.w = tex->w;
        tex->locked.h = tex->h;
    }
    *pitch = tex->w * 4;
    *pixels = (unsigned char *)tex->shadow
              + ((size_t)tex->locked.y * (size_t)tex->w
                 + (size_t)tex->locked.x) * 4;
    return 0;
}

void SDL_UnlockTexture(SDL_Texture *tex)
{
    if (tex == NULL || tex->shadow == NULL)
        return;
    tex_upload(tex, tex->locked.x, tex->locked.y, tex->locked.w,
               tex->locked.h,
               (unsigned char *)tex->shadow
                   + ((size_t)tex->locked.y * (size_t)tex->w
                      + (size_t)tex->locked.x) * 4,
               tex->w * 4);
}

int SDL_SetTextureColorMod(SDL_Texture *tex, Uint8 r, Uint8 g, Uint8 b)
{
    if (tex == NULL)
        return -1;
    tex->cr = r;
    tex->cg = g;
    tex->cb = b;
    return 0;
}

int SDL_SetTextureAlphaMod(SDL_Texture *tex, Uint8 a)
{
    if (tex == NULL)
        return -1;
    tex->ca = a;
    return 0;
}

int SDL_SetTextureBlendMode(SDL_Texture *tex, SDL_BlendMode mode)
{
    if (tex == NULL)
        return -1;
    tex->blend = mode;
    return 0;
}

/* ------------------------------------------------------------------ */
/* Surfaces                                                            */
/* ------------------------------------------------------------------ */

SDL_Surface *SDL_CreateRGBSurfaceWithFormat(Uint32 flags, int w, int h,
                                            int depth, Uint32 format)
{
    SDL_Surface *sf;

    (void)flags; (void)depth;
    if (w < 1 || h < 1)
        return NULL;
    sf = calloc(1, sizeof *sf);
    if (sf == NULL)
        return NULL;
    sf->format = format;
    sf->w = w;
    sf->h = h;
    sf->pitch = w * 4;
    sf->pixels = calloc((size_t)w * (size_t)h, 4);
    if (sf->pixels == NULL) {
        free(sf);
        return NULL;
    }
    return sf;
}

void SDL_FreeSurface(SDL_Surface *sf)
{
    if (sf == NULL)
        return;
    free(sf->pixels);
    free(sf);
}

int SDL_LockSurface(SDL_Surface *sf) { (void)sf; return 0; }
void SDL_UnlockSurface(SDL_Surface *sf) { (void)sf; }

SDL_Texture *SDL_CreateTextureFromSurface(SDL_Renderer *ren, SDL_Surface *sf)
{
    SDL_Texture *t;

    if (sf == NULL)
        return NULL;
    t = SDL_CreateTexture(ren, sf->format, SDL_TEXTUREACCESS_STATIC,
                          sf->w, sf->h);
    if (t == NULL)
        return NULL;
    tex_upload(t, 0, 0, sf->w, sf->h, sf->pixels, sf->pitch);
    return t;
}

/* ------------------------------------------------------------------ */
/* Drawing                                                             */
/* ------------------------------------------------------------------ */

int SDL_SetRenderDrawColor(SDL_Renderer *ren, Uint8 r, Uint8 g, Uint8 b,
                           Uint8 a)
{
    (void)ren;
    g_draw_r = r;
    g_draw_g = g;
    g_draw_b = b;
    g_draw_a = a;
    return 0;
}

int SDL_SetRenderDrawBlendMode(SDL_Renderer *ren, SDL_BlendMode mode)
{
    (void)ren;
    g_draw_blend = mode;
    return 0;
}

int SDL_GetRenderDrawBlendMode(SDL_Renderer *ren, SDL_BlendMode *mode)
{
    (void)ren;
    if (mode != NULL)
        *mode = g_draw_blend;
    return 0;
}

static void want_blend(int on)
{
    if (g_blend_on == on)
        return;
    g_blend_on = on;
    if (on) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    } else {
        glDisable(GL_BLEND);
    }
}

static void apply_clip(void)
{
    if (g_clip.w > 0 && g_clip.h > 0) {
        glEnable(GL_SCISSOR_TEST);
        glScissor(g_clip.x * g_scale,
                  g_dev_h - (g_clip.y + g_clip.h) * g_scale,
                  g_clip.w * g_scale, g_clip.h * g_scale);
    } else {
        glDisable(GL_SCISSOR_TEST);
    }
}

/* One quad in DEVICE pixels, current program state. */
static void quad(float x, float y, float w, float h, float u0, float v0,
                 float u1, float v1)
{
    GLfloat pos[8];
    GLfloat uv[8];

    pos[0] = x;     pos[1] = y;
    pos[2] = x + w; pos[3] = y;
    pos[4] = x;     pos[5] = y + h;
    pos[6] = x + w; pos[7] = y + h;
    uv[0] = u0; uv[1] = v0;
    uv[2] = u1; uv[3] = v0;
    uv[4] = u0; uv[5] = v1;
    uv[6] = u1; uv[7] = v1;
    glVertexAttribPointer((GLuint)g_a_pos, 2, GL_FLOAT, GL_FALSE, 0, pos);
    glVertexAttribPointer((GLuint)g_a_uv, 2, GL_FLOAT, GL_FALSE, 0, uv);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

static void solid_dev(float x, float y, float w, float h, Uint8 r, Uint8 g,
                      Uint8 b, Uint8 a, int blend)
{
    if (!gl_ready())
        return;
    glUseProgram(g_prog);
    glUniform2f(g_u_screen, (float)g_dev_w, (float)g_dev_h);
    glUniform1i(g_u_mode, 3);
    glUniform4f(g_u_color, r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f);
    want_blend(blend);
    apply_clip();
    quad(x, y, w, h, 0, 0, 1, 1);
}

int SDL_RenderClear(SDL_Renderer *ren)
{
    (void)ren;
    if (!gl_ready())
        return 0;
    glDisable(GL_SCISSOR_TEST);
    glViewport(0, 0, g_dev_w, g_dev_h);
    glClearColor(g_draw_r / 255.0f, g_draw_g / 255.0f, g_draw_b / 255.0f,
                 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    return 0;
}

int SDL_RenderFillRect(SDL_Renderer *ren, const SDL_Rect *rect)
{
    SDL_Rect r;

    (void)ren;
    if (rect == NULL) {
        r.x = 0;
        r.y = 0;
        r.w = g_dev_w / g_scale;
        r.h = out_h() / g_scale;
    } else {
        r = *rect;
    }
    solid_dev((float)r.x * g_scale, (float)r.y * g_scale,
              (float)r.w * g_scale, (float)r.h * g_scale,
              g_draw_r, g_draw_g, g_draw_b, g_draw_a,
              g_draw_blend == SDL_BLENDMODE_BLEND);
    return 0;
}

int SDL_RenderDrawRect(SDL_Renderer *ren, const SDL_Rect *rect)
{
    SDL_Rect e;

    if (rect == NULL || rect->w < 1 || rect->h < 1)
        return 0;
    e = *rect;
    e.h = 1;
    SDL_RenderFillRect(ren, &e);                    /* top */
    e.y = rect->y + rect->h - 1;
    SDL_RenderFillRect(ren, &e);                    /* bottom */
    e = *rect;
    e.w = 1;
    SDL_RenderFillRect(ren, &e);                    /* left */
    e.x = rect->x + rect->w - 1;
    SDL_RenderFillRect(ren, &e);                    /* right */
    return 0;
}

/* ------------------------------------------------------------------ */
/* The 3D layer on the GPU                                             */
/* ------------------------------------------------------------------ */

/* GLES3 enums the combine's inputs need; the entry points are ES2's. */
#ifndef GL_RGBA8UI
#define GL_RGBA8UI        0x8D7C
#define GL_RGBA32UI       0x8D70
#define GL_RGBA_INTEGER   0x8D99
#define GL_R8UI           0x8232
#define GL_R32UI          0x8236
#define GL_RED_INTEGER    0x8D94
#endif

static int g_hd_state = -1;              /* -1 unasked, 0 refused, 1 ready */
static GLuint g_hd_prog, g_hd_fbo, g_hd_out, g_hd_in[5], g_hd_slot_tex[3];
static void *g_hd_slot_img[3];
static unsigned g_hd_slot_serial[3];
static int g_hd_out_w, g_hd_out_h;
static unsigned g_hd_pw;                 /* the native columns it stands for */
static GLint g_hd_u[10];
static const SDL_Texture *g_hd_for;      /* the texture the picture stands in for */
static int g_hd_show;                    /* a combined picture awaits its draw   */
static int g_hd_held = -1;               /* the slot to give back after the swap */
static PFNEGLCREATESYNCKHRPROC p_eglCreateSyncKHR;
static PFNEGLDESTROYSYNCKHRPROC p_eglDestroySyncKHR;
static PFNEGLWAITSYNCKHRPROC p_eglWaitSyncKHR;
static PFNGLEGLIMAGETARGETTEXTURE2DOESPROC p_glEGLImageTargetTexture2DOES;
static void (*p_glUniform1ui)(GLint, GLuint);
/* The storage each of the five page inputs holds (hd_upload); 0 is none. */
static GLint g_hd_in_fmt[5];
static int g_hd_in_w[5], g_hd_in_h[5];

/*
 * WHAT THE LAST COMBINE WAS MADE FROM, so a present that brings nothing new
 * can show the picture already in g_hd_out instead of making it again. On a
 * panel faster than the game -- a 120 Hz phone the system would not move,
 * a device older than ANativeWindow_setFrameRate -- every other present is
 * the same page and the same kept frame, and the five uploads and the
 * grid-sized pass were all spent on a picture identical to the one on the
 * glass.
 *
 * THE SAME IS DECIDED BY CONTENT, not by a counter, because no counter here
 * says it. The kept frame has one (the producer's frame number, with its
 * slot and serial), but the page does not reach the shim with its sequence:
 * a page can move while the 3D stays put -- a menu over a map the field has
 * stopped redrawing -- and only its bytes say so. So the composite (as the
 * viewer just uploaded it) and the five inputs are compared with what the
 * last combine read, and copied over it when they differ. Once one input is
 * known to differ the rest are copied without being compared, so a present
 * that is new pays one copy of the block (about 640 KB) on top of its
 * combine, and a present that repeats pays one compare of it instead of the
 * uploads and the pass. Neither cost is measured on a device yet;
 * PLATREVAMP_HD3D_REUSE=0 combines every present and skips both, for the A/B,
 * and the 300-frame tally says how many presents were reused.
 */
static struct {
    int valid;
    int slot, w, h;
    unsigned serial, frame, mb, pw, rs;
    const SDL_Texture *tex;
    unsigned char *pix;                  /* pw*4 x 192, the composite */
    size_t pix_cap;
    uint32_t u1[192 * 256], u2[192 * 256];
    uint8_t st[192 * 256];
    uint32_t bl[192 * 4], ofs[192];
} g_hd_last;
static unsigned g_hd_combined, g_hd_reused;   /* the 300-frame tally's */

/* One input against what the last combine read: nonzero when `same` was
 * still true and the bytes match; the shadow holds `now` either way. */
static int hd_keep(void *shadow, const void *now, size_t n, int same)
{
    if (same && memcmp(shadow, now, n) == 0)
        return 1;
    memcpy(shadow, now, n);
    return 0;
}

/* The composite, row by row out of the viewer's own pixels (the texture's
 * last corner upload, made this same frame): 1 the same, 0 not, -1 when it
 * cannot be read -- no such upload, or one too small -- and the combine then
 * simply runs, with nothing recorded to compare the next one with. */
static int hd_keep_pix(const SDL_Texture *t, unsigned pw, int same)
{
    size_t row = (size_t)pw * 4u, need = row * 192u;
    int r;

    if (t->up_px == NULL || t->up_w < (int)pw || t->up_h < 192
        || t->up_pitch < (int)row) {
        return -1;
    }
    if (g_hd_last.pix_cap < need) {
        unsigned char *p = realloc(g_hd_last.pix, need);

        if (p == NULL)
            return -1;
        g_hd_last.pix = p;
        g_hd_last.pix_cap = need;
        same = 0;
    }
    for (r = 0; r < 192; r++)
        same = hd_keep(g_hd_last.pix + (size_t)r * row,
                       t->up_px + (size_t)r * (size_t)t->up_pitch, row, same);
    return same;
}

static int hd_reuse_on(void)
{
    static int v = -1;

    if (v < 0) {
        const char *e = getenv("PLATREVAMP_HD3D_REUSE");

        v = !(e != NULL && e[0] == '0');
        if (!v)
            LOGI("hd3d: PLATREVAMP_HD3D_REUSE=0 -- every present combines");
    }
    return v;
}

static void hd_tex_params(void)
{
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

int mmo_sdlshim_hd3d_ready(void)
{
    static const char *const names[] = { "u_pix", "u_u1", "u_u2", "u_st",
                                         "u_bl", "u_ofs", "u_tex", "u_mb",
                                         "u_pw", "u_rs" };
    const char *exts;
    GLint ok = 0;
    int i;

    if (g_hd_state >= 0)
        return g_hd_state;
    g_hd_state = 0;
    /* Asked before the window took the renderer up -- a scripted run, or a
     * saved sign-in, skips the door that would have -- so take it up now;
     * the viewer proper gets this same renderer afterwards. */
    if (!gl_ready() && SDL_CreateRenderer(NULL, -1, 0) == NULL) {
        LOGI("hd3d: no renderer; the readback path");
        return 0;
    }
    /* The combine is ES 3 (SDL_CreateRenderer, "ES 3 first"): on an ES 2
     * context it would not compile, and saying so is better than the log
     * of a shader that did not. */
    if (g_gles_major < 3) {
        LOGI("hd3d: the context is OpenGL ES %d and the combine needs 3; the"
             " readback path", g_gles_major);
        return 0;
    }
    exts = eglQueryString(g_dpy, EGL_EXTENSIONS);
    if (exts == NULL || strstr(exts, "EGL_KHR_image_base") == NULL
        || strstr(exts, "EGL_KHR_fence_sync") == NULL
        || strstr(exts, "EGL_KHR_wait_sync") == NULL) {
        LOGI("hd3d: the display lacks the image or sync extensions; the"
             " readback path");
        return 0;
    }
    p_eglCreateSyncKHR = (PFNEGLCREATESYNCKHRPROC)
        eglGetProcAddress("eglCreateSyncKHR");
    p_eglDestroySyncKHR = (PFNEGLDESTROYSYNCKHRPROC)
        eglGetProcAddress("eglDestroySyncKHR");
    p_eglWaitSyncKHR = (PFNEGLWAITSYNCKHRPROC)
        eglGetProcAddress("eglWaitSyncKHR");
    p_glEGLImageTargetTexture2DOES = (PFNGLEGLIMAGETARGETTEXTURE2DOESPROC)
        eglGetProcAddress("glEGLImageTargetTexture2DOES");
    p_glUniform1ui = (void (*)(GLint, GLuint))eglGetProcAddress("glUniform1ui");
    if (p_eglCreateSyncKHR == NULL || p_eglDestroySyncKHR == NULL
        || p_eglWaitSyncKHR == NULL || p_glEGLImageTargetTexture2DOES == NULL
        || p_glUniform1ui == NULL) {
        LOGI("hd3d: the image or sync entry points are missing; the readback"
             " path");
        return 0;
    }
    g_hd_prog = glCreateProgram();
    glAttachShader(g_hd_prog, compile(GL_VERTEX_SHADER, pc_gpu3d_combine_vs));
    glAttachShader(g_hd_prog, compile(GL_FRAGMENT_SHADER, pc_gpu3d_combine_fs));
    glBindAttribLocation(g_hd_prog, 0, "a_pos");
    glBindAttribLocation(g_hd_prog, 1, "a_uv");
    glLinkProgram(g_hd_prog);
    glGetProgramiv(g_hd_prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[256];

        glGetProgramInfoLog(g_hd_prog, sizeof log, NULL, log);
        LOGE("hd3d: the combine program did not link: %s", log);
        return 0;
    }
    for (i = 0; i < 10; i++)
        g_hd_u[i] = glGetUniformLocation(g_hd_prog, names[i]);
    glGenTextures(5, g_hd_in);
    glGenTextures(3, g_hd_slot_tex);
    glGenTextures(1, &g_hd_out);
    glGenFramebuffers(1, &g_hd_fbo);
    g_hd_state = 1;
    LOGI("hd3d: the combine runs here; the engine may keep its frames");
    return 1;
}

/*
 * One page input into texture unit 1 + i. STORAGE ONCE, CONTENTS EVERY
 * FRAME: glTexImage2D on a texture the previous frame's combine may still be
 * sampling asks the driver for new storage, and a tiler (Mali) answers by
 * shadowing the old copy or by waiting for that frame to finish -- five
 * times a present. The shapes never change in a run (the page's are fixed),
 * so the storage is made the first time and whenever a shape or format
 * does, and every other frame only replaces the texels.
 */
static void hd_upload(int i, GLint ifmt, int w, int h, GLenum fmt,
                      GLenum type, const void *data)
{
    glActiveTexture(GL_TEXTURE0 + 1u + (GLenum)i);
    glBindTexture(GL_TEXTURE_2D, g_hd_in[i]);
    if (g_hd_in_fmt[i] != ifmt || g_hd_in_w[i] != w || g_hd_in_h[i] != h) {
        glTexImage2D(GL_TEXTURE_2D, 0, ifmt, w, h, 0, fmt, type, data);
        hd_tex_params();
        g_hd_in_fmt[i] = ifmt;
        g_hd_in_w[i] = w;
        g_hd_in_h[i] = h;
        return;
    }
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, fmt, type, data);
}

/*
 * The held slot back to the producer, with a fence behind everything this
 * context has issued -- the combine that sampled it included -- so the
 * producer's next draw into it waits on the GPU for that sampling to end
 * (keep_pick in the engine's pc_gpu3d_gl.c waits on it server-side).
 * ALWAYS WITH A FENCE: a release with none does not merely skip the wait,
 * it replaces (and destroys) the fence an earlier release left on the slot,
 * so the producer could draw into a texture an earlier, still-queued
 * combine of this context has yet to read. Without a current context the
 * fence cannot be made and the slot goes back bare, which is the one case
 * left that trusts the producer's ordering.
 */
static void hd_give_back(void)
{
    EGLSyncKHR fence;

    if (g_hd_held < 0)
        return;
    fence = p_eglCreateSyncKHR(g_dpy, EGL_SYNC_FENCE_KHR, NULL);
    glFlush();
    pc_gpu3d_gl_release(g_hd_held,
                        fence != EGL_NO_SYNC_KHR ? (void *)fence : NULL);
    g_hd_held = -1;
}

int mmo_sdlshim_hd3d_frame(const struct view_hd3d_frame *f)
{
    static const GLfloat quad[] = { -1.f, -1.f, 0.f, 0.f,  1.f, -1.f, 1.f, 0.f,
                                    -1.f,  1.f, 0.f, 1.f,  1.f,  1.f, 1.f, 1.f };
    struct pc_gpu3d_gl_kept k;
    unsigned rs;

    g_hd_show = 0;
    if (g_hd_state != 1 || f == NULL || f->tex == NULL || !gl_ready()
        || f->pw == 0)
        return 0;
    /* A frame the viewer never drew: give the slot back -- fenced, because
     * its combine was issued and may not have run yet. */
    hd_give_back();
    /* The page's own slot first: the frame these 2D planes were composed
     * with. The latest is a map a frame ahead of the sprites whenever the
     * engine published before this read. */
    {
        /* WHICH 3D WENT UP WITH WHICH PAGE, tallied every 300 frames: the
         * page's own slot or the latest, and how the kept frame stepped
         * from the last present -- one is the map moving with the sprites,
         * anything else is the judder this measures. */
        static unsigned named, latest, step[4], last_frame;
        int by_name = pc_gpu3d_gl_acquire_slot((int)f->slot, f->serial, &k);

        if (!by_name && !pc_gpu3d_gl_acquire(&k))
            return 0;
        if (by_name) named++; else latest++;
        if (last_frame != 0) {
            unsigned d = k.frame - last_frame;

            step[d < 3u ? d : 3u]++;
        }
        last_frame = k.frame;
        if (named + latest >= 300u) {
            LOGI("hd3d: 300 frames -- page's slot %u, latest %u; kept frame"
                 " stepped +0 %u, +1 %u, +2 %u, more %u; combined %u,"
                 " reused %u",
                 named, latest, step[0], step[1], step[2], step[3],
                 g_hd_combined, g_hd_reused);
            named = latest = 0;
            step[0] = step[1] = step[2] = step[3] = 0;
            g_hd_combined = g_hd_reused = 0;
        }
    }
    g_hd_held = k.slot;
    if (k.w <= 0 || k.h <= 0 || k.slot < 0 || k.slot >= 3) {
        return 0;
    }
    rs = (unsigned)k.w / f->pw;
    if (rs < 1u)
        rs = 1u;

    /* Nothing new: the picture in g_hd_out is this one already (g_hd_last).
     * The slot stays held to the swap and goes back fenced like any other,
     * so the ring the producer sees is the same either way. */
    {
        int same = hd_reuse_on() && g_hd_last.valid
                   && g_hd_last.slot == k.slot && g_hd_last.serial == k.serial
                   && g_hd_last.frame == k.frame && g_hd_last.w == k.w
                   && g_hd_last.h == k.h && g_hd_last.pw == f->pw
                   && g_hd_last.rs == rs && g_hd_last.mb == f->mb
                   && g_hd_last.tex == f->tex
                   && g_hd_out_w == k.w && g_hd_out_h == k.h;
        int pix;

        g_hd_last.slot = k.slot;
        g_hd_last.serial = k.serial;
        g_hd_last.frame = k.frame;
        g_hd_last.w = k.w;
        g_hd_last.h = k.h;
        g_hd_last.pw = f->pw;
        g_hd_last.rs = rs;
        g_hd_last.mb = f->mb;
        g_hd_last.tex = f->tex;
        if (hd_reuse_on()) {
            pix = hd_keep_pix(f->tex, f->pw, same);
            same = pix > 0;
            same = hd_keep(g_hd_last.bl, f->bl, sizeof g_hd_last.bl, same);
            same = hd_keep(g_hd_last.ofs, f->ofs, sizeof g_hd_last.ofs, same);
            same = hd_keep(g_hd_last.st, f->st, sizeof g_hd_last.st, same);
            same = hd_keep(g_hd_last.u1, f->u1, sizeof g_hd_last.u1, same);
            same = hd_keep(g_hd_last.u2, f->u2, sizeof g_hd_last.u2, same);
            /* Comparable next time only if all of it was read this time. */
            g_hd_last.valid = pix >= 0;
        }
        if (same) {
            g_hd_reused++;
            g_hd_for = f->tex;
            g_hd_pw = f->pw;
            g_hd_show = 1;
            return 1;
        }
        g_hd_combined++;
    }

    /* The engine's draw goes first, on the GPU's own clock. */
    if (k.fence != NULL)
        p_eglWaitSyncKHR(g_dpy, (EGLSyncKHR)k.fence, 0);

    /* The slot's texture, bound to its image once per image. */
    glActiveTexture(GL_TEXTURE0 + 6);
    glBindTexture(GL_TEXTURE_2D, g_hd_slot_tex[k.slot]);
    if (g_hd_slot_img[k.slot] != k.image || g_hd_slot_serial[k.slot] != k.serial) {
        p_glEGLImageTargetTexture2DOES(GL_TEXTURE_2D, (GLeglImageOES)k.image);
        hd_tex_params();
        g_hd_slot_img[k.slot] = k.image;
        g_hd_slot_serial[k.slot] = k.serial;
    }

    /* The combined picture's own texture, at the grid. */
    if (g_hd_out_w != k.w || g_hd_out_h != k.h) {
        GLint filter = g_hint_linear ? GL_LINEAR : GL_NEAREST;

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, g_hd_out);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, k.w, k.h, 0, GL_RGBA,
                     GL_UNSIGNED_BYTE, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindFramebuffer(GL_FRAMEBUFFER, g_hd_fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                               GL_TEXTURE_2D, g_hd_out, 0);
        g_hd_out_w = k.w;
        g_hd_out_h = k.h;
    }

    /* The recording, as the page carries it. */
    hd_upload(0, GL_RGBA8UI, 256, 192, GL_RGBA_INTEGER, GL_UNSIGNED_BYTE,
              f->u1);
    hd_upload(1, GL_RGBA8UI, 256, 192, GL_RGBA_INTEGER, GL_UNSIGNED_BYTE,
              f->u2);
    hd_upload(2, GL_R8UI, 256, 192, GL_RED_INTEGER, GL_UNSIGNED_BYTE, f->st);
    hd_upload(3, GL_RGBA32UI, 192, 1, GL_RGBA_INTEGER, GL_UNSIGNED_INT,
              f->bl);
    hd_upload(4, GL_R32UI, 192, 1, GL_RED_INTEGER, GL_UNSIGNED_INT, f->ofs);
    /* The native composite is already in the viewer's texture, at its
     * corner, which is where the shader fetches it. */
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, f->tex->id);

    glBindFramebuffer(GL_FRAMEBUFFER, g_hd_fbo);
    glViewport(0, 0, k.w, k.h);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
    g_blend_on = -1;
    glUseProgram(g_hd_prog);
    glUniform1i(g_hd_u[0], 0);
    glUniform1i(g_hd_u[1], 1);
    glUniform1i(g_hd_u[2], 2);
    glUniform1i(g_hd_u[3], 3);
    glUniform1i(g_hd_u[4], 4);
    glUniform1i(g_hd_u[5], 5);
    glUniform1i(g_hd_u[6], 6);
    p_glUniform1ui(g_hd_u[7], f->mb);
    p_glUniform1ui(g_hd_u[8], f->pw);
    p_glUniform1ui(g_hd_u[9], rs);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), quad);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat),
                          quad + 2);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

    /* Back to the window and the viewer's program. */
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, g_dev_w, g_dev_h);
    glUseProgram(g_prog);
    glActiveTexture(GL_TEXTURE0);
    g_hd_for = f->tex;
    g_hd_pw = f->pw;
    g_hd_show = 1;
    return 1;
}

/* After the swap: the slot goes back with a fence behind everything this
 * context drew, so the engine's next draw into it waits for the panel. */
static void hd_release_after_swap(void)
{
    hd_give_back();
}

int SDL_RenderCopy(SDL_Renderer *ren, SDL_Texture *tex, const SDL_Rect *src,
                   const SDL_Rect *dst)
{
    float u0 = 0, v0 = 0, u1 = 1, v1 = 1;
    SDL_Rect d;

    (void)ren;
    if (tex == NULL || !gl_ready())
        return -1;
    if (g_hd_show && tex == g_hd_for) {
        /* The combined picture stands in. It spans exactly the native
         * composite, which sits at the corner of the viewer's texture, so a
         * source rect given in that texture's pixels maps by the
         * composite's own size: pw columns by 192 rows. */
        g_hd_show = 0;
        if (src != NULL && g_hd_pw != 0) {
            u0 = (float)src->x / (float)g_hd_pw;
            u1 = (float)(src->x + src->w) / (float)g_hd_pw;
            v0 = (float)src->y / 192.0f;
            v1 = (float)(src->y + src->h) / 192.0f;
        }
        if (dst != NULL) {
            d = *dst;
        } else {
            d.x = 0;
            d.y = 0;
            d.w = g_dev_w / g_scale;
            d.h = out_h() / g_scale;
        }
        glUseProgram(g_prog);
        glUniform2f(g_u_screen, (float)g_dev_w, (float)g_dev_h);
        glUniform1i(g_u_mode, 0);
        glUniform4f(g_u_color, tex->cr / 255.0f, tex->cg / 255.0f,
                    tex->cb / 255.0f, tex->ca / 255.0f);
        want_blend(tex->blend == SDL_BLENDMODE_BLEND);
        apply_clip();
        glBindTexture(GL_TEXTURE_2D, g_hd_out);
        quad((float)d.x * g_scale, (float)d.y * g_scale, (float)d.w * g_scale,
             (float)d.h * g_scale, u0, v0, u1, v1);
        return 0;
    }
    if (src != NULL) {
        u0 = (float)src->x / (float)tex->w;
        v0 = (float)src->y / (float)tex->h;
        u1 = (float)(src->x + src->w) / (float)tex->w;
        v1 = (float)(src->y + src->h) / (float)tex->h;
    }
    if (dst != NULL) {
        d = *dst;
    } else {
        d.x = 0;
        d.y = 0;
        d.w = g_dev_w / g_scale;
        d.h = out_h() / g_scale;
    }
    glUseProgram(g_prog);
    glUniform2f(g_u_screen, (float)g_dev_w, (float)g_dev_h);
    glUniform1i(g_u_mode, tex_mode(tex));
    glUniform4f(g_u_color, tex->cr / 255.0f, tex->cg / 255.0f,
                tex->cb / 255.0f, tex->ca / 255.0f);
    want_blend(tex->blend == SDL_BLENDMODE_BLEND);
    apply_clip();
    glBindTexture(GL_TEXTURE_2D, tex->id);
    quad((float)d.x * g_scale, (float)d.y * g_scale, (float)d.w * g_scale,
         (float)d.h * g_scale, u0, v0, u1, v1);
    return 0;
}

int SDL_RenderSetClipRect(SDL_Renderer *ren, const SDL_Rect *rect)
{
    (void)ren;
    if (rect == NULL || rect->w < 1 || rect->h < 1) {
        g_clip.x = g_clip.y = g_clip.w = g_clip.h = 0;
    } else {
        g_clip = *rect;
    }
    return 0;
}

void SDL_RenderGetClipRect(SDL_Renderer *ren, SDL_Rect *rect)
{
    (void)ren;
    if (rect != NULL)
        *rect = g_clip;
}

int SDL_RenderReadPixels(SDL_Renderer *ren, const SDL_Rect *rect,
                         Uint32 format, void *pixels, int pitch)
{
    int lw = g_dev_w / g_scale, lh = out_h() / g_scale;
    unsigned char *dev;
    int x, y;

    (void)ren; (void)format;
    if (!gl_ready() || pixels == NULL)
        return -1;
    if (rect != NULL) {
        /* Nothing in the viewer passes one; keep the claim honest. */
        set_err("rect readback not implemented");
        return -1;
    }
    dev = malloc((size_t)g_dev_w * (size_t)g_dev_h * 4);
    if (dev == NULL)
        return -1;
    glFinish();
    glReadPixels(0, 0, g_dev_w, g_dev_h, GL_RGBA, GL_UNSIGNED_BYTE, dev);
    /* GL reads bottom-up RGBA; the caller wants top-down XRGB words at the
     * LOGICAL size, so sample every scale-th pixel. */
    for (y = 0; y < lh; y++) {
        Uint32 *row = (Uint32 *)((char *)pixels + (size_t)y * (size_t)pitch);
        int dy = g_dev_h - 1 - y * g_scale;
        const unsigned char *src = dev + (size_t)dy * (size_t)g_dev_w * 4;

        for (x = 0; x < lw; x++) {
            const unsigned char *p = src + (size_t)x * (size_t)g_scale * 4;

            row[x] = ((Uint32)p[0] << 16) | ((Uint32)p[1] << 8) | p[2];
        }
    }
    free(dev);
    return 0;
}

/* ------------------------------------------------------------------ */
/* The keyboard                                                        */
/* ------------------------------------------------------------------ */
/*
 * THE SYSTEM'S, NOT A DRAWN ONE. While SDL_StartTextInput is on, the
 * activity is asked to raise the device's own input method (through the
 * frontend, mmo_android_ime_show), and what is typed on it comes back as
 * bytes down a pipe the frontend reads and hands here
 * (mmo_sdlshim_ime_bytes). The bytes are UTF-8 text, with the edits a
 * character stream cannot say as control bytes -- backspace, delete, the
 * send key, the caret keys -- and one record saying how many rows of the
 * glass the keyboard covers. Text becomes SDL_TEXTINPUT and an edit becomes
 * the SDL_KEYDOWN a desktop keyboard would have made. The Java half, and
 * the byte values, are in platrevampActivity.java.
 *
 * THE WINDOW SHRINKS ABOVE THE KEYBOARD. The keyboard takes the bottom of
 * the glass, which is where the chat line composes, so while it is up the
 * output size the viewer reads (SDL_GetRendererOutputSize, out_h) is the
 * glass above it. The viewer reads that size every frame and lays itself
 * out again, exactly as it does for a desktop window being resized, and the
 * rows under the keyboard are the keyboard's.
 *
 * A TAP RAISES IT AGAIN. The player can put the keyboard away with Back and
 * the field stays open, holding the half-typed line; the next finger on the
 * glass while a field is open and the keyboard is away asks for it back,
 * and still goes where it was going.
 */

/* The frontend's, declared here rather than through a header for the
 * reason mmo_device_note_gl is: the shim's include path is the viewer's. */
void mmo_android_ime_show(int on);

#define IME_BS     0x08
#define IME_DEL    0x7F
#define IME_SEND   0x0A
#define IME_LEFT   0x11
#define IME_RIGHT  0x12
#define IME_HOME   0x01
#define IME_END    0x05
#define IME_INSET  0x0E

/* One text event under construction. A code point split across two reads
 * of the pipe must not be split across two events, so an unfinished tail
 * waits here for its continuation bytes. */
static char g_ime_chunk[SDL_TEXTINPUTEVENT_TEXT_SIZE];
static int g_ime_chunk_len;
static int g_ime_rec_left;          /* inset record bytes still to come */
static uint32_t g_ime_rec;

/* PC_ANDROID_KEYLOG=1 -- the frontend's own knob for "name every key and pen
 * event" -- says here what the keyboard sent and which control took a
 * finger. A tap that reaches neither prints nothing and is the pen's. */
static int touch_log(void)
{
    static int v = -1;

    if (v < 0) {
        const char *e = getenv("PC_ANDROID_KEYLOG");

        v = (e != NULL && e[0] != '\0' && e[0] != '0') ? 1 : 0;
    }
    return v;
}

static int utf8_need(unsigned c)
{
    if (c < 0x80) return 1;
    if ((c & 0xE0) == 0xC0) return 2;
    if ((c & 0xF0) == 0xE0) return 3;
    return 4;
}

/* Push the chunk as one text event. With `all` clear, a trailing sequence
 * still short of its length stays behind for the next read. Lock held. */
static void ime_flush_locked(int all)
{
    int n = g_ime_chunk_len, keep = 0;
    SDL_Event ev;

    if (!all) {
        int i = n - 1;

        while (i >= 0 && ((unsigned char)g_ime_chunk[i] & 0xC0) == 0x80)
            i--;
        if (i >= 0 && n - i < utf8_need((unsigned char)g_ime_chunk[i]))
            keep = n - i;
    }
    n -= keep;
    if (n <= 0)
        return;
    memset(&ev, 0, sizeof ev);
    ev.type = SDL_TEXTINPUT;
    memcpy(ev.text.text, g_ime_chunk, (size_t)n);
    push_event(&ev);
    memmove(g_ime_chunk, g_ime_chunk + n, (size_t)keep);
    g_ime_chunk_len = keep;
    if (touch_log())
        LOGI("ime: text \"%s\"", ev.text.text);
}

static void ime_key_locked(int scancode, int sym)
{
    SDL_Event ev;

    ime_flush_locked(1);
    memset(&ev, 0, sizeof ev);
    ev.type = SDL_KEYDOWN;
    ev.key.keysym.scancode = (SDL_Scancode)scancode;
    ev.key.keysym.sym = sym;
    push_event(&ev);
    if (touch_log())
        LOGI("ime: key scancode %d", scancode);
}

/* The pipe's bytes, as the frontend read them. */
void mmo_sdlshim_ime_bytes(const unsigned char *b, size_t n)
{
    size_t i;

    if (b == NULL)
        return;
    pthread_mutex_lock(&g_lock);
    for (i = 0; i < n; i++) {
        unsigned c = b[i];

        if (g_ime_rec_left > 0) {
            g_ime_rec = (g_ime_rec << 8) | c;
            if (--g_ime_rec_left == 0) {
                int px = g_ime_rec > 0x7FFFFFFFu ? 0 : (int)g_ime_rec;

                if (px != g_ime_inset) {
                    g_ime_inset = px;
                    LOGI("ime: keyboard covers %d rows of %d", px, g_dev_h);
                }
            }
            continue;
        }
        if (c >= 0x20 && c != IME_DEL) {
            if ((c & 0xC0) != 0x80) {
                /* A lead byte ends the sequence before it; make room for
                 * the whole of this one. */
                if (g_ime_chunk_len + utf8_need(c)
                        > SDL_TEXTINPUTEVENT_TEXT_SIZE - 1)
                    ime_flush_locked(1);
            } else if (g_ime_chunk_len == 0) {
                continue;               /* a stray continuation byte */
            }
            if (g_ime_chunk_len < SDL_TEXTINPUTEVENT_TEXT_SIZE - 1)
                g_ime_chunk[g_ime_chunk_len++] = (char)c;
            continue;
        }
        switch (c) {
        case IME_BS:
            ime_key_locked(SDL_SCANCODE_BACKSPACE, SDLK_BACKSPACE);
            break;
        case IME_DEL:
            ime_key_locked(SDL_SCANCODE_DELETE, SDLK_DELETE);
            break;
        case IME_SEND:
            ime_key_locked(SDL_SCANCODE_RETURN, SDLK_RETURN);
            break;
        case IME_LEFT:
            ime_key_locked(SDL_SCANCODE_LEFT, SDLK_LEFT);
            break;
        case IME_RIGHT:
            ime_key_locked(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
            break;
        case IME_HOME:
            ime_key_locked(SDL_SCANCODE_HOME, SDLK_HOME);
            break;
        case IME_END:
            ime_key_locked(SDL_SCANCODE_END, SDLK_END);
            break;
        case IME_INSET:
            ime_flush_locked(1);
            g_ime_rec_left = 4;
            g_ime_rec = 0;
            break;
        default:
            break;                      /* an unknown control: nothing */
        }
    }
    ime_flush_locked(0);
    pthread_mutex_unlock(&g_lock);
}

/* ------------------------------------------------------------------ */
/* The on-screen pad                                                   */
/* ------------------------------------------------------------------ */
/*
 * WHY IT EXISTS. The RG556 this port was written on has real sticks and real
 * face buttons, so every control question so far has been "which keycode is
 * that thumb". A phone has no thumbs to read: the glass is the only input it
 * owns, and without a drawn pad the app installs, boots, draws the world and
 * cannot walk out of the bedroom.
 *
 * WHY IT IS HERE AND NOT IN THE VIEWER. Two fingers. Holding a direction
 * while pressing A is the ordinary case -- it is how anyone walks and talks
 * to an npc -- and the shim's pen path is a MOUSE: one pointer, one position,
 * one button. Everything above this file speaks that abstraction and should
 * keep speaking it, so the pad sits underneath, reads the raw pointer set the
 * frontend hands down (mmo_sdlshim_pointers), takes the pointers that landed
 * on it, and passes the rest to the mouse exactly as before: an overlay
 * drawn inside RenderPresent and touches claimed before they become
 * anything else.
 *
 * WHAT IT FEEDS. mmo_sdlshim_button, which is the virtual game controller the
 * viewer already reads as levels every frame (view_input.c's PADMAP). So
 * nothing in the viewer changes, the deferred-release rule that keeps a
 * one-frame tap alive applies to a drawn button as much as a real one, and a
 * drawn press and a physical press are indistinguishable by the time they
 * reach the game -- which is the point.
 *
 * THE LETTERS ARE SDL'S, NOT THE DS'S. PADMAP maps positionally: SDL's
 * bottom button is DS B, SDL's right is DS A. So the button drawn "A" sends
 * SDL_CONTROLLER_BUTTON_B, and the table below is written in the numbers
 * rather than the names to keep that visible at the one place it matters.
 *
 * READ AS A LEVEL, REBUILT EVERY EVENT. Every pointer is re-tested against
 * every button on every motion event and the held mask is the union, rather
 * than tracking which finger pressed what. A finger that slides off a button
 * releases it, a finger that slides on presses it, and an up that Android
 * merges or drops cannot leave a button stuck down -- which is the same
 * reason view_input.c reads the keyboard as a level and not as events.
 */

/* SDL_CONTROLLER_BUTTON_* by number: see the note above about the letters. */
#define PAD_SDL_A       1   /* the button drawn "A" -> SDL B -> DS A */
#define PAD_SDL_B       0
#define PAD_SDL_X       3
#define PAD_SDL_Y       2
#define PAD_SDL_L       9
#define PAD_SDL_R      10
#define PAD_SDL_START   6
#define PAD_SDL_SELECT  4
#define PAD_SDL_UP     11
#define PAD_SDL_DOWN   12
#define PAD_SDL_LEFT   13
#define PAD_SDL_RIGHT  14

/* The buttons that are plain rectangles. The d-pad is not one of them: it is
 * a single square read by direction, which is what makes its whole area live
 * instead of five thin arms with dead seams between them. */
struct pad_btn {
    int x, y, w, h;
    int sdl;
    const char *label;
};

#define PAD_BTN_N 8
/* The label atlas holds the eight buttons plus the toggle's two captions,
 * which are picked between at draw time rather than rebuilt on every press. */
#define PAD_CELL_HIDE (PAD_BTN_N)
#define PAD_CELL_SHOW (PAD_BTN_N + 1)
#define PAD_CELLS     (PAD_BTN_N + 2)

struct pad_state {
    int built_w, built_h;        /* the surface the geometry was cut for */
    int shown;
    GLuint tex;                  /* the labels, one cell per button, in a row */
    int cell_w, cell_h;          /* atlas cell, texels */
    struct pad_btn b[PAD_BTN_N];
    int cell_lw[PAD_CELLS], cell_lh[PAD_CELLS];  /* each label's real extent */
    /* THE TOGGLE. Top centre, and the one control that stays on the glass
     * when everything else is put away -- a hide button that hides itself is
     * a pad you cannot get back. */
    int hide_x, hide_y, hide_w, hide_h;
    int hidden;
    int hide_finger;             /* a finger is on it NOW, for edge detection:
                                    a press toggles once, not once per motion
                                    event for as long as it is held */
    int dp_x, dp_y, dp_side;     /* the d-pad square */
    uint32_t held;               /* bit per PAD_BTN_N, plus the four below */
    uint32_t held_dir;           /* PLATREVAMP-independent: bit 0..3 U D L R */
    int saw_gamepad;
    int enabled;                 /* the frontend has handed over the game */
};

static struct pad_state g_pad;

/* mmo_sdlshim_button's body without the lock. The pad already holds it, and
 * the deferred-release counters below are the same ones a real button uses:
 * a drawn tap shorter than a frame has to survive to be sampled, exactly as
 * an `adb shell input keyevent` one does. */
static void pad_set_locked(int button, int down)
{
    if (button < 0 || button >= SDL_CONTROLLER_BUTTON_MAX)
        return;
    if (down) {
        g_buttons[button] = 1;
        g_button_frames[button] = 0;
        g_button_pending_up[button] = 0;
    } else if (g_button_frames[button] < 3) {
        g_button_pending_up[button] = 1;
    } else {
        g_buttons[button] = 0;
    }
}

/* Let go of everything the pad was holding. Called with g_lock HELD. */
static void pad_release_locked(void)
{
    static const int kAll[] = { PAD_SDL_A, PAD_SDL_B, PAD_SDL_X, PAD_SDL_Y,
                                PAD_SDL_L, PAD_SDL_R, PAD_SDL_START,
                                PAD_SDL_SELECT, PAD_SDL_UP, PAD_SDL_DOWN,
                                PAD_SDL_LEFT, PAD_SDL_RIGHT };
    int i;

    if (g_pad.held == 0 && g_pad.held_dir == 0)
        return;
    for (i = 0; i < (int)(sizeof kAll / sizeof kAll[0]); i++)
        pad_set_locked(kAll[i], 0);
    g_pad.held = 0;
    g_pad.held_dir = 0;
}

/*
 * PLATREVAMP_TOUCH_PAD=1 always, =0 never, unset (or anything else) is AUTO:
 * drawn until a real gamepad speaks, then never again this run. Auto is the
 * default because the two devices this build ships to want opposite answers
 * and neither owner should have to be told about a variable -- a phone never
 * sends a gamepad keycode and keeps the pad, an RG556 sends one on the first
 * press and drops it.
 *
 * ASKED EVERY TIME, NOT ONCE. This used to cache the first answer in a
 * static, and the first answer is the one from before the front door has
 * had a word: the door draws on this shim, so the pad is already answering
 * for its own touches while the settings that decide the pad are still in a
 * file. Whichever way the player had it set, the run got the default until
 * the app was killed and started again -- and the reading is a getenv, so
 * there was nothing to cache it for.
 */
static int pad_mode(void)
{
    const char *e = getenv("PLATREVAMP_TOUCH_PAD");

    if (e == NULL || *e == '\0') return 2;      /* auto */
    if (e[0] == '0')             return 0;
    if (e[0] == '1')             return 1;
    return 2;
}

static int pad_on(void)
{
    int m = pad_mode();

    if (!g_pad.enabled)
        return 0;
    /*
     * NOT WHILE A FIELD IS OPEN. The keyboard takes the bottom of the glass,
     * which is exactly where the face buttons and Start/Select sit, and a
     * d-pad does nothing while a text field is open anyway -- the same
     * reason view_input.c releases the pad on entering one. The buttons are
     * let go as it goes down (pad_draw), so a direction held when chat
     * opens does not walk.
     */
    if (g_textinput)
        return 0;
    if (m == 0) return 0;
    if (m == 1) return 1;
    return !g_pad.saw_gamepad;
}

void mmo_sdlshim_pad_enable(int on)
{
    pthread_mutex_lock(&g_lock);
    g_pad.enabled = on ? 1 : 0;
    if (!on)
        pad_release_locked();
    pthread_mutex_unlock(&g_lock);
}

void mmo_sdlshim_pad_saw_gamepad(void)
{
    pthread_mutex_lock(&g_lock);
    if (!g_pad.saw_gamepad) {
        g_pad.saw_gamepad = 1;
        /* Whatever it was holding goes with it, or a pad that vanishes
         * mid-press leaves the button down forever. */
        pad_release_locked();
    }
    pthread_mutex_unlock(&g_lock);
}

/*
 * TUNING KNOBS, read once. platrevamp.env is where an app with no command line
 * gets them, and they exist because the right answer here is a matter of the
 * hand holding the device and cannot be settled from this side of the glass.
 *
 *   PLATREVAMP_TOUCH_ALPHA=0..100   how present the pad is (default 100 = the
 *                                tuning below; 40 is a ghost, 0 invisible
 *                                but still live, which is a real thing to
 *                                want once the positions are in the fingers)
 *   PLATREVAMP_TOUCH_SIZE=50..200   button size, percent of the default
 *   PLATREVAMP_TOUCH_FACES=X,Y      top left of the ABXY block, device pixels
 *   PLATREVAMP_TOUCH_DPAD=X,Y       top left of the d-pad square
 *   PLATREVAMP_TOUCH_MENU=X,Y       top left of the SELECT/START pair
 *
 * A position may be given as a percentage of the screen instead (`80%,4%`),
 * which is what makes one written down on this panel mean the same place on
 * a panel of another size.
 */
static int pad_pct(const char *name, int dflt)
{
    const char *e = getenv(name);
    int v;

    if (e == NULL || *e == '\0')
        return dflt;
    v = atoi(e);
    return v < 0 ? 0 : v > 400 ? 400 : v;
}

/* "X,Y" or "X%,Y%" into device pixels. Returns 0 if unset or unreadable, so
 * a typo falls back to the built-in place rather than to the corner. */
static int pad_pos(const char *name, int *x, int *y)
{
    const char *e = getenv(name);
    char buf[64], *comma;
    double fx, fy;

    if (e == NULL || *e == '\0')
        return 0;
    snprintf(buf, sizeof buf, "%s", e);
    comma = strchr(buf, ',');
    if (comma == NULL)
        return 0;
    *comma = '\0';
    fx = atof(buf);
    fy = atof(comma + 1);
    if (strchr(buf, '%') != NULL)
        fx = fx * (double)g_dev_w / 100.0;
    if (strchr(comma + 1, '%') != NULL)
        fy = fy * (double)g_dev_h / 100.0;
    *x = (int)fx;
    *y = (int)fy;
    return 1;
}

/*
 * WHERE THE CONTROLS GO. 
 *
 * THE SIZES ARE A THUMB, NOT A PIXEL COUNT. `u` is a ninth of the short edge
 * -- 120 device pixels on this 1080p panel, about 7.5mm at its density --
 * because a fingertip contact patch is eight to ten and a target under that
 * is a target you miss. Everything below is in units of u for the same
 * reason, so a denser or smaller panel gets thumb-sized buttons too rather
 * than the ones that happened to suit this one.
 *
 * ABXY IS A DIAMOND UNDER THE THUMB, LIFTED. A pad wants its faces at the
 * bottom right where the thumb already rests, and that is where these are.
 * The lift is the compromise: the viewer draws the console's two screens side
 * by side and the right-hand one is the LOWER screen, which is the DS's touch
 * panel and so where menus, the bag and the Poketch live. Sitting at the
 * bottom the diamond covered the message box that runs along that screen --
 * and because the pad claims a pointer before the pen ever sees it, a covered
 * menu is one that cannot be tapped at all, not merely one you cannot see.
 * Measured on the device, then said plainly by the owner playing it: "they're
 * blocking menus".
 *
 * So the cluster rides 1.2u above where a diamond would naturally sit, which
 * clears the box along the bottom of that screen while keeping the shape and
 * the reach. It does not clear the whole panel -- nothing at the bottom right
 * can -- and that is what the knobs above are for: this is a default, and the
 * hand holding the device is the only thing that can settle it.
 */
static void pad_geometry(void)
{
    int u = g_dev_h / 9;
    int m, cx, cy, s, d, mid, i, ox, oy;

    u = u * pad_pct("PLATREVAMP_TOUCH_SIZE", 100) / 100;
    if (u < 8)
        u = 8;
    if (u > g_dev_h / 4)
        u = g_dev_h / 4;
    m = u / 2;

    /* The d-pad, bottom left, under the left thumb. It stays there: the
     * screen it covers is the UPPER one, which is drawn at and never
     * touched, so it blocks nothing a finger wants. */
    g_pad.dp_side = 3 * u;
    g_pad.dp_x = m;
    g_pad.dp_y = g_dev_h - m - g_pad.dp_side;
    if (pad_pos("PLATREVAMP_TOUCH_DPAD", &ox, &oy)) {
        g_pad.dp_x = ox;
        g_pad.dp_y = oy;
    }

    /* The four faces as a diamond, bottom right, in the DS's arrangement:
     * A right, B bottom, X top, Y left -- lifted clear of the message box
     * that runs along the bottom of the touch screen. */
    s = u * 6 / 5;
    d = u * 23 / 20;
    cx = g_dev_w - m - 3 * u / 2;
    cy = g_dev_h - m - 3 * u / 2 - 6 * u / 5;
    if (pad_pos("PLATREVAMP_TOUCH_FACES", &ox, &oy)) {
        /* The knob names the block's top left, so the centre follows from
         * it -- a player reads a position off a screenshot, not a centre. */
        cx = ox + d + s / 2;
        cy = oy + d + s / 2;
    }
    i = 0;
    g_pad.b[i++] = (struct pad_btn){ cx - s / 2, cy - d - s / 2, s, s,
                                     PAD_SDL_X, "X" };
    g_pad.b[i++] = (struct pad_btn){ cx - s / 2, cy + d - s / 2, s, s,
                                     PAD_SDL_B, "B" };
    g_pad.b[i++] = (struct pad_btn){ cx - d - s / 2, cy - s / 2, s, s,
                                     PAD_SDL_Y, "Y" };
    g_pad.b[i++] = (struct pad_btn){ cx + d - s / 2, cy - s / 2, s, s,
                                     PAD_SDL_A, "A" };

    /* The shoulders at the top corners, where a hand holding the device in
     * landscape already rests its index fingers. */
    g_pad.b[i++] = (struct pad_btn){ m, m, 2 * u, 9 * u / 10, PAD_SDL_L,
                                     "L" };
    g_pad.b[i++] = (struct pad_btn){ g_dev_w - m - 2 * u, m, 2 * u,
                                     9 * u / 10, PAD_SDL_R, "R" };

    /* Start and Select share the bottom centre, small on purpose: they are
     * pressed between things, never during them, and the middle of the glass
     * is where the game is. Lifted with the faces and by the same amount --
     * they sat on the bottom edge of the picture, and a pair of buttons the
     * screen runs underneath is the same complaint in a quieter place. */
    {
        int my_ = g_dev_h - m - 7 * u / 10 - 6 * u / 5;
        int mw = 8 * u / 5, mh = 7 * u / 10;

        mid = g_dev_w / 2;
        if (pad_pos("PLATREVAMP_TOUCH_MENU", &ox, &oy)) {
            mid = ox + 17 * u / 10;
            my_ = oy;
        }
        g_pad.b[i++] = (struct pad_btn){ mid - 17 * u / 10, my_, mw, mh,
                                         PAD_SDL_SELECT, "SELECT" };
        g_pad.b[i++] = (struct pad_btn){ mid + u / 10, my_, mw, mh,
                                         PAD_SDL_START, "START" };
    }

    /* Nothing may leave the glass, however a knob was written. */
    for (i = 0; i < PAD_BTN_N; i++) {
        struct pad_btn *b = &g_pad.b[i];

        if (b->x + b->w > g_dev_w) b->x = g_dev_w - b->w;
        if (b->y + b->h > g_dev_h) b->y = g_dev_h - b->h;
        if (b->x < 0) b->x = 0;
        if (b->y < 0) b->y = 0;
    }
    if (g_pad.dp_x + g_pad.dp_side > g_dev_w)
        g_pad.dp_x = g_dev_w - g_pad.dp_side;
    if (g_pad.dp_y + g_pad.dp_side > g_dev_h)
        g_pad.dp_y = g_dev_h - g_pad.dp_side;
    if (g_pad.dp_x < 0) g_pad.dp_x = 0;
    if (g_pad.dp_y < 0) g_pad.dp_y = 0;

    /* THE TOGGLE, at the very top centre -- the one place no control and
     * neither screen wants, and the same place on every layout. */
    g_pad.hide_w = 8 * u / 5;
    g_pad.hide_h = 7 * u / 10;
    g_pad.hide_x = g_dev_w / 2 - g_pad.hide_w / 2;
    g_pad.hide_y = m / 4;
    if (g_pad.hide_x < 0) g_pad.hide_x = 0;
    if (g_pad.hide_y < 0) g_pad.hide_y = 0;

    g_pad.built_w = g_dev_w;
    g_pad.built_h = g_dev_h;
}

/*
 * The labels, one cell per button in a single row.
 *
 * THE CELL IS WIDER THAN IT IS TALL because two of these are words. "SELECT"
 * is six characters and a square cell that fits an A at a readable size cuts
 * the ends off it; a 2:1 cell fits both, and each label's real extent is
 * recorded so the draw can letterbox it into a button of any shape rather
 * than stretching a letter to fill one.
 */
static void pad_build(void)
{
    const int cw = 128, ch = 64;
    int i;
    uint32_t *px;

    /* UNDER THE LOCK, because the rects this cuts are the ones the glue
     * thread is hit-testing fingers against on its own thread. Only the
     * frame a surface changes size can catch it, and the cost of losing that
     * race is a press attributed to the wrong button, which is exactly the
     * kind of thing nobody ever reproduces. */
    pthread_mutex_lock(&g_lock);
    pad_geometry();
    pthread_mutex_unlock(&g_lock);
    g_pad.cell_w = cw;
    g_pad.cell_h = ch;
    px = calloc((size_t)cw * PAD_CELLS * (size_t)ch, 4);
    if (px == NULL)
        return;
    for (i = 0; i < PAD_CELLS; i++) {
        const char *l = i < PAD_BTN_N ? g_pad.b[i].label
                      : (i == PAD_CELL_HIDE ? "HIDE" : "SHOW");
        /* The largest whole scale that still leaves a margin. Whole, because
         * the face is a bitmap and a fractional one is a blurred letter. */
        int scale = 8;

        while (scale > 1 && (platrevamp_font_width(l, scale) > cw - 8
                             || 7 * scale > ch - 8)) {
            scale--;
        }
        g_pad.cell_lw[i] = platrevamp_font_width(l, scale);
        g_pad.cell_lh[i] = 7 * scale;
        platrevamp_font_draw_centred(px, cw * PAD_CELLS, ch,
                                  i * cw + cw / 2, (ch - 7 * scale) / 2,
                                  l, scale, 0xFFFFFFFFu);
    }
    if (g_pad.tex == 0)
        glGenTextures(1, &g_pad.tex);
    glBindTexture(GL_TEXTURE_2D, g_pad.tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, cw * PAD_CELLS, ch, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, px);
    free(px);
}

/* PLATREVAMP_TOUCH_ALPHA scales every part of the pad at once, so the knob is
 * one number rather than a palette. Read once, like the rest. */
static float pad_alpha(void)
{
    static float v = -1.0f;

    if (v < 0.0f)
        v = (float)pad_pct("PLATREVAMP_TOUCH_ALPHA", 100) / 100.0f;
    return v;
}

/* A filled rectangle over everything, ignoring the viewer's clip -- which is
 * why this is not solid_dev, whose whole job is to honour it. */
static void pad_fill(int x, int y, int w, int h, uint32_t rgb, float a)
{
    glUseProgram(g_prog);
    glUniform2f(g_u_screen, (float)g_dev_w, (float)g_dev_h);
    glDisable(GL_SCISSOR_TEST);
    glUniform1i(g_u_mode, 3);
    glUniform4f(g_u_color, ((rgb >> 16) & 0xFF) / 255.0f,
                ((rgb >> 8) & 0xFF) / 255.0f, (rgb & 0xFF) / 255.0f,
                a * pad_alpha());
    want_blend(1);
    quad((float)x, (float)y, (float)w, (float)h, 0, 0, 1, 1);
}

/* One button's face: a translucent slab, brighter while it is held, with a
 * one-pixel-ish rim so it reads as a button against a bright map. */
static void pad_face(int x, int y, int w, int h, int held)
{
    int e = h / 16 + 1;

    /* A DARK SLAB WITH A LIGHT RIM, not a light slab: the world behind this
     * is a bright outdoor map most of the time, and a pale fill over it
     * washes out both. The rim is what says "button"; the fill only has to
     * hold the letter. Held is the one state that may shout. */
    pad_fill(x, y, w, h, 0x0E1116, held ? 0.62f : 0.30f);
    pad_fill(x, y, w, e, 0xE8ECF0, held ? 0.85f : 0.42f);
    pad_fill(x, y + h - e, w, e, 0xE8ECF0, held ? 0.85f : 0.42f);
    pad_fill(x, y, e, h, 0xE8ECF0, held ? 0.85f : 0.42f);
    pad_fill(x + w - e, y, e, h, 0xE8ECF0, held ? 0.85f : 0.42f);
}

/*
 * One label, letterboxed into its button.
 *
 * A PAD IS NOT A SIGN. The first cut drew each label across the whole button
 * at nearly full opacity, and on the device it read as huge white letters
 * lying on top of the game rather than as controls beside it -- the letters
 * were louder than the world. So the glyph gets a little over half the
 * button and rather less alpha than the face's rim: enough to say which
 * button this is when a thumb is hunting for it, not enough to compete with
 * what the player is actually looking at.
 */
static void pad_label(int i, int x, int y, int w, int h)
{
    float u0 = (float)i / (float)PAD_CELLS;
    float u1 = (float)(i + 1) / (float)PAD_CELLS;
    float fit_w = (float)w * 0.62f, fit_h = (float)h * 0.62f;
    float lw = (float)g_pad.cell_lw[i], lh = (float)g_pad.cell_lh[i];
    float sc, dw, dh;

    if (lw <= 0.0f || lh <= 0.0f)
        return;
    /* Fit the glyph, then carry the cell's whole width around it so the uv
     * rect stays the cell -- the transparent margin costs nothing and keeps
     * the letter the shape it was rastered at. */
    sc = fit_w / lw;
    if (fit_h / lh < sc)
        sc = fit_h / lh;
    dw = (float)g_pad.cell_w * sc;
    dh = (float)g_pad.cell_h * sc;

    glUseProgram(g_prog);
    glUniform2f(g_u_screen, (float)g_dev_w, (float)g_dev_h);
    glDisable(GL_SCISSOR_TEST);
    glUniform1i(g_u_mode, 1);            /* the raster is 0xAARRGGBB */
    glUniform4f(g_u_color, 1, 1, 1, 0.5f * pad_alpha());
    want_blend(1);
    glBindTexture(GL_TEXTURE_2D, g_pad.tex);
    quad((float)x + ((float)w - dw) / 2.0f, (float)y + ((float)h - dh) / 2.0f,
         dw, dh, u0, 0, u1, 1);
}

static void pad_draw(void)
{
    int i, u, arm;

    if (!pad_on() || !gl_ready()) {
        if (g_pad.shown) {
            pthread_mutex_lock(&g_lock);
            pad_release_locked();
            pthread_mutex_unlock(&g_lock);
        }
        g_pad.shown = 0;
        return;
    }
    if (g_pad.built_w != g_dev_w || g_pad.built_h != g_dev_h || g_pad.tex == 0)
        pad_build();
    if (g_pad.tex == 0)
        return;
    g_pad.shown = 1;

    /* The toggle first and ALWAYS, hidden or not: it is the way back. */
    {
        int cell = g_pad.hidden ? PAD_CELL_SHOW : PAD_CELL_HIDE;

        pad_face(g_pad.hide_x, g_pad.hide_y, g_pad.hide_w, g_pad.hide_h, 0);
        pad_label(cell, g_pad.hide_x, g_pad.hide_y, g_pad.hide_w,
                  g_pad.hide_h);
    }
    if (g_pad.hidden) {
        return;
    }

    /* The d-pad as a cross of two bars, so the shape says "directions" while
     * the hit test stays the whole square. */
    u = g_pad.dp_side / 3;
    arm = g_pad.dp_side;
    pad_fill(g_pad.dp_x + u, g_pad.dp_y, u, arm, 0x0E1116, 0.30f);
    pad_fill(g_pad.dp_x, g_pad.dp_y + u, arm, u, 0x0E1116, 0.30f);
    if (g_pad.held_dir & 1u)
        pad_fill(g_pad.dp_x + u, g_pad.dp_y, u, u, 0xE8ECF0, 0.42f);
    if (g_pad.held_dir & 2u)
        pad_fill(g_pad.dp_x + u, g_pad.dp_y + 2 * u, u, u, 0xE8ECF0, 0.42f);
    if (g_pad.held_dir & 4u)
        pad_fill(g_pad.dp_x, g_pad.dp_y + u, u, u, 0xE8ECF0, 0.42f);
    if (g_pad.held_dir & 8u)
        pad_fill(g_pad.dp_x + 2 * u, g_pad.dp_y + u, u, u, 0xE8ECF0, 0.42f);

    for (i = 0; i < PAD_BTN_N; i++) {
        const struct pad_btn *b = &g_pad.b[i];

        pad_face(b->x, b->y, b->w, b->h, (g_pad.held & (1u << i)) != 0);
        pad_label(i, b->x, b->y, b->w, b->h);
    }
}

static int pad_in(const struct pad_btn *b, float x, float y)
{
    return x >= (float)b->x && x < (float)(b->x + b->w)
        && y >= (float)b->y && y < (float)(b->y + b->h);
}

/*
 * Re-read every button from every pointer and push the changes. Called with
 * g_lock HELD. Returns a bitmask of the pointers this consumed, so the caller
 * knows which are left for the pen.
 *
 * THE D-PAD IS READ BY ANGLE, not by cell: the dominant axis of the offset
 * from the square's centre wins, with a small dead middle. A DS cannot walk
 * diagonally, so a thumb halfway between up and left has to mean ONE of them,
 * and picking the larger component is the answer that never sticks.
 */
static uint32_t pad_take_locked(const struct mmo_sdlshim_pt *pts, int n)
{
    uint32_t taken = 0, held = 0, dir = 0;
    int i, j;

    if (!pad_on() || !g_pad.shown)
        return 0;

    /*
     * THE TOGGLE, ON THE EDGE. pad_take_locked runs for every motion event
     * while a finger is down, so a level test here would flip the pad tens of
     * times per second for as long as it was held. Only the transition from
     * no-finger to finger counts.
     */
    {
        int on_hide = 0;

        for (i = 0; i < n; i++) {
            if (pts[i].x >= (float)g_pad.hide_x
                && pts[i].x < (float)(g_pad.hide_x + g_pad.hide_w)
                && pts[i].y >= (float)g_pad.hide_y
                && pts[i].y < (float)(g_pad.hide_y + g_pad.hide_h)) {
                on_hide = 1;
                taken |= 1u << i;
            }
        }
        if (on_hide && !g_pad.hide_finger) {
            g_pad.hidden = !g_pad.hidden;
            if (g_pad.hidden) {
                /* Everything it was holding goes with it, or a direction held
                 * as the pad went away would walk forever. */
                pad_release_locked();
            }
        }
        g_pad.hide_finger = on_hide;
    }
    /* PUT AWAY MEANS PUT AWAY: every pointer that is not on the toggle falls
     * straight through to the pen, which is the whole point of hiding it. */
    if (g_pad.hidden)
        return taken;

    for (i = 0; i < n; i++) {
        int on_pad = 0;

        if ((taken & (1u << i)) != 0)
            continue;              /* the toggle already claimed this one */

        for (j = 0; j < PAD_BTN_N; j++) {
            if (pad_in(&g_pad.b[j], pts[i].x, pts[i].y)) {
                held |= 1u << j;
                on_pad = 1;
                break;
            }
        }
        if (!on_pad && pts[i].x >= (float)g_pad.dp_x
            && pts[i].x < (float)(g_pad.dp_x + g_pad.dp_side)
            && pts[i].y >= (float)g_pad.dp_y
            && pts[i].y < (float)(g_pad.dp_y + g_pad.dp_side)) {
            float half = (float)g_pad.dp_side / 2.0f;
            float dx = pts[i].x - ((float)g_pad.dp_x + half);
            float dy = pts[i].y - ((float)g_pad.dp_y + half);
            float ax = dx < 0 ? -dx : dx;
            float ay = dy < 0 ? -dy : dy;
            float dead = half / 5.0f;

            on_pad = 1;
            if (ax > dead || ay > dead) {
                if (ax >= ay)
                    dir |= dx < 0 ? 4u : 8u;
                else
                    dir |= dy < 0 ? 1u : 2u;
            }
        }
        if (on_pad)
            taken |= 1u << i;
    }

    /* Push only the transitions: mmo_sdlshim_button takes g_lock itself, so
     * the levels are written straight here and the deferred-release counters
     * kept the same way it does. */
    {
        static const int kDir[4] = { PAD_SDL_UP, PAD_SDL_DOWN, PAD_SDL_LEFT,
                                     PAD_SDL_RIGHT };
        uint32_t was = g_pad.held, wasd = g_pad.held_dir;

        for (j = 0; j < PAD_BTN_N; j++)
            if (((held ^ was) & (1u << j)) != 0) {
                if (touch_log())
                    LOGI("pad: %s %s", g_pad.b[j].label,
                         (held & (1u << j)) != 0 ? "down" : "up");
                pad_set_locked(g_pad.b[j].sdl, (held & (1u << j)) != 0);
            }
        for (j = 0; j < 4; j++)
            if (((dir ^ wasd) & (1u << j)) != 0)
                pad_set_locked(kDir[j], (dir & (1u << j)) != 0);
        g_pad.held = held;
        g_pad.held_dir = dir;
    }
    return taken;
}

void SDL_RenderPresent(SDL_Renderer *ren)
{
    (void)ren;
    pthread_mutex_lock(&g_lock);
    /* The framework revoked the window (or wants it back): let go, then
     * wait for the next one and retake it -- the viewer's loop stalls
     * rather than draws on a corpse. */
    if (g_release_asked || (g_have_surface && g_surf_gen != g_window_gen))
        surface_down_locked();
    while (!g_have_surface) {
        if (g_window != NULL && !g_release_asked) {
            int up = surface_up_locked();

            if (up == 0)
                break;
            if (up == -2) {
                /* No window will ever take a surface on this context. */
                pthread_mutex_unlock(&g_lock);
                shim_context_lost("make current");
            }
            /* A window that will not take a surface: wait for a new one. */
            g_window = NULL;
        }
        pthread_cond_wait(&g_cond, &g_lock);
    }
    pthread_mutex_unlock(&g_lock);

    pad_draw();
    if (!eglSwapBuffers(g_dpy, g_surf)) {
        EGLint e = eglGetError();

        LOGE("egl: swap failed 0x%x", e);
        if (e == EGL_CONTEXT_LOST)
            shim_context_lost("swap");
        /* The slot first, while the context is still current and a fence
         * can still be made; once the surface is down it could not be. */
        hd_release_after_swap();
        pthread_mutex_lock(&g_lock);
        surface_down_locked();
        pthread_mutex_unlock(&g_lock);
    }
    hd_release_after_swap();

    /* The frame boundary: levels have now been sampled once, so deferred
     * releases may land and held levels age. */
    pthread_mutex_lock(&g_lock);
    {
        int i;

        for (i = 0; i < SDL_CONTROLLER_BUTTON_MAX; i++) {
            if (g_buttons[i] && g_button_frames[i] < 255)
                g_button_frames[i]++;
            if (g_button_pending_up[i] && g_button_frames[i] >= 3) {
                g_buttons[i] = 0;
                g_button_pending_up[i] = 0;
            }
        }
        for (i = 0; i < SDL_NUM_SCANCODES; i++) {
            if (g_keystate[i] && g_key_frames[i] < 255)
                g_key_frames[i]++;
            if (g_key_pending_up[i] && g_key_frames[i] >= 3) {
                g_keystate[i] = 0;
                g_key_pending_up[i] = 0;
            }
        }
    }
    pthread_mutex_unlock(&g_lock);
}

/* ------------------------------------------------------------------ */
/* Text input                                                          */
/* ------------------------------------------------------------------ */

/* Both ask the activity outside the lock: the ask crosses into Java and is
 * posted to the UI thread, and nothing here needs the lock for it. */
void SDL_StartTextInput(void)
{
    pthread_mutex_lock(&g_lock);
    g_textinput = 1;
    g_ime_chunk_len = 0;
    pthread_mutex_unlock(&g_lock);
    mmo_android_ime_show(1);
}

void SDL_StopTextInput(void)
{
    pthread_mutex_lock(&g_lock);
    g_textinput = 0;
    g_ime_chunk_len = 0;
    pthread_mutex_unlock(&g_lock);
    mmo_android_ime_show(0);
}

/* ------------------------------------------------------------------ */
/* The glue thread's feeders                                           */
/* ------------------------------------------------------------------ */

static int g_wheel_mode;         /* two fingers down: drags are a wheel */
static float g_wheel_y;          /* the gesture's accumulated device y */

/* The pen and the wheel, with g_lock HELD: everything mmo_sdlshim_touch used
 * to be below its own locking. Split out so the multi-pointer feeder can run
 * the pad first and then hand what is left down here unchanged. */
static void touch_locked(int action, float x, float y, int fingers, float y2)
{
    SDL_Event ev;

    if (fingers >= 2 && !g_wheel_mode) {
        /* The second finger turns the gesture into a wheel; the drag that
         * may already be in flight ends where it stands. */
        g_wheel_mode = 1;
        g_wheel_y = y2;
        if (g_mouse_mask & SDL_BUTTON_LMASK) {
            memset(&ev, 0, sizeof ev);
            ev.type = SDL_MOUSEBUTTONUP;
            ev.button.button = SDL_BUTTON_LEFT;
            ev.button.x = g_mouse_x;
            ev.button.y = g_mouse_y;
            push_event(&ev);
            g_mouse_mask = 0;
        }
    }
    if (g_wheel_mode) {
        if (action == 2 || fingers < 2) {
            g_wheel_mode = 0;
        } else {
            float dy = y2 - g_wheel_y;

            while (dy > 60.0f || dy < -60.0f) {
                memset(&ev, 0, sizeof ev);
                ev.type = SDL_MOUSEWHEEL;
                ev.wheel.y = dy < 0 ? 1 : -1;   /* fingers up: scroll down */
                push_event(&ev);
                dy += dy < 0 ? 60.0f : -60.0f;
                g_wheel_y = y2 - dy;
            }
        }
        /* NO UNLOCK HERE. This body was mmo_sdlshim_touch, which took the
         * lock itself; every caller it has now takes it and drops it, and the
         * one left behind was a second unlock of a mutex this thread no
         * longer held -- on bionic, a lock somebody else was inside. */
        return;
    }

    {
        int lx = (int)x / g_scale, ly = (int)y / g_scale;

        memset(&ev, 0, sizeof ev);
        switch (action) {
        case 0:
            g_mouse_x = lx;
            g_mouse_y = ly;
            ev.type = SDL_MOUSEMOTION;
            ev.motion.x = lx;
            ev.motion.y = ly;
            push_event(&ev);
            memset(&ev, 0, sizeof ev);
            ev.type = SDL_MOUSEBUTTONDOWN;
            ev.button.button = SDL_BUTTON_LEFT;
            ev.button.clicks = 1;
            ev.button.x = lx;
            ev.button.y = ly;
            push_event(&ev);
            g_mouse_mask = SDL_BUTTON_LMASK;
            break;
        case 1:
            ev.type = SDL_MOUSEMOTION;
            ev.motion.state = g_mouse_mask;
            ev.motion.x = lx;
            ev.motion.y = ly;
            ev.motion.xrel = lx - g_mouse_x;
            ev.motion.yrel = ly - g_mouse_y;
            g_mouse_x = lx;
            g_mouse_y = ly;
            push_event(&ev);
            break;
        default:
            if (g_mouse_mask & SDL_BUTTON_LMASK) {
                ev.type = SDL_MOUSEBUTTONUP;
                ev.button.button = SDL_BUTTON_LEFT;
                ev.button.x = g_mouse_x;
                ev.button.y = g_mouse_y;
                push_event(&ev);
            }
            g_mouse_mask = 0;
            /*
             * AND THE POINTER LEAVES THE GLASS WITH THE FINGER.
             *
             * A mouse is always somewhere; a finger is not. The UI layer
             * draws its hover from the pointer position every frame
             * (view_ui_bar.c: `hot = view_ui_hit(&L.btn[i], mx, my)`), so a
             * synthetic mouse left sitting where the finger lifted leaves
             * that button lit for the rest of the session -- press Bag once
             * and Bag stays highlighted forever, with nothing to un-hover it
             * because no second touch is a "move away".
             *
             * So the pointer is parked off the surface on release, and the
             * motion is PUSHED as well as stored, because a consumer that
             * tracks hover from events rather than by asking would otherwise
             * never hear about it. -1,-1 is outside every rect the layer can
             * build, which is what view_ui_hit needs to answer no.
             */
            g_mouse_x = -1;
            g_mouse_y = -1;
            memset(&ev, 0, sizeof ev);
            ev.type = SDL_MOUSEMOTION;
            ev.motion.x = -1;
            ev.motion.y = -1;
            push_event(&ev);
            break;
        }
    }
}

void mmo_sdlshim_touch(int action, float x, float y, int fingers, float y2)
{
    struct mmo_sdlshim_pt p;

    int raise;

    p.x = x;
    p.y = y;
    pthread_mutex_lock(&g_lock);
    raise = action == 0 && g_textinput && g_ime_inset == 0;
    touch_locked(action, x, y, fingers, y2);
    pthread_mutex_unlock(&g_lock);
    if (raise)
        mmo_android_ime_show(1);
}

/*
 * THE ORDER IS PAD, THEN PEN, which is the order they are drawn in, back to
 * front, read backwards. A finger belongs to the topmost thing under it and
 * to nothing else. The keyboard is a window of the system's above this one
 * and a finger on it never arrives here at all.
 *
 * WHAT HAPPENS TO THE ACTION when something above ate the pointer the action
 * was about: a down or an up that the pen never saw the other half of would
 * move or release its drag for no reason, so it is demoted to a move. If
 * nothing is left on the glass at all, the pen is simply released.
 */
void mmo_sdlshim_pointers(int action, const struct mmo_sdlshim_pt *pts, int n,
                          int act_index)
{
    struct mmo_sdlshim_pt rest[MMO_SDLSHIM_PT_MAX];
    struct mmo_sdlshim_pt left[MMO_SDLSHIM_PT_MAX];
    uint32_t taken;
    int i, nrest = 0, rest_act = -1, nleft = 0, act_left = 1, lact, raise;

    if (pts == NULL || n < 0)
        return;
    if (n > MMO_SDLSHIM_PT_MAX)
        n = MMO_SDLSHIM_PT_MAX;

    pthread_mutex_lock(&g_lock);
    /* A finger while a field is open and the keyboard is away: ask for it
     * back, after the lock, and let the finger go on to whatever it hit. */
    raise = action == 0 && g_textinput && g_ime_inset == 0;
    for (i = 0; i < n; i++) {
        if (i == act_index)
            rest_act = nrest;
        rest[nrest++] = pts[i];
    }

    taken = pad_take_locked(rest, nrest);
    for (i = 0; i < nrest; i++) {
        if ((taken & (1u << i)) != 0) {
            if (i == rest_act)
                act_left = 0;
            continue;
        }
        left[nleft++] = rest[i];
    }

    if (nleft == 0) {
        /* Nothing but the pad is on the glass. Release the pen if it was
         * down; a gesture that never reached it is not a tap on the touch
         * screen. */
        if (g_mouse_mask != 0)
            touch_locked(2, 0, 0, 0, 0);
        pthread_mutex_unlock(&g_lock);
        if (raise)
            mmo_android_ime_show(1);
        return;
    }

    lact = act_left ? action : 1;
    if (lact == 2)
        lact = 1;              /* somebody is still down; this is a move */
    touch_locked(lact, left[0].x, left[0].y, nleft,
                 nleft > 1 ? left[1].y : 0.0f);
    pthread_mutex_unlock(&g_lock);
    if (raise)
        mmo_android_ime_show(1);
}

void mmo_sdlshim_button(int button, int down)
{
    pthread_mutex_lock(&g_lock);
    pad_set_locked(button, down);
    pthread_mutex_unlock(&g_lock);
}

void mmo_sdlshim_axis(float lx, float ly)
{
    pthread_mutex_lock(&g_lock);
    g_axis_x = (Sint16)(lx * 32767.0f);
    g_axis_y = (Sint16)(ly * 32767.0f);
    pthread_mutex_unlock(&g_lock);
}

void mmo_sdlshim_scancode(int scancode, int down)
{
    SDL_Event ev;

    if (scancode <= 0 || scancode >= SDL_NUM_SCANCODES)
        return;
    pthread_mutex_lock(&g_lock);
    if (down) {
        g_keystate[scancode] = 1;
        g_key_frames[scancode] = 0;
        g_key_pending_up[scancode] = 0;
    } else if (g_key_frames[scancode] < 3 && g_keystate[scancode]) {
        g_key_pending_up[scancode] = 1;
    } else {
        g_keystate[scancode] = 0;
    }
    memset(&ev, 0, sizeof ev);
    ev.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    ev.key.keysym.scancode = (SDL_Scancode)scancode;
    if (scancode >= SDL_SCANCODE_A && scancode <= SDL_SCANCODE_Z)
        ev.key.keysym.sym = 'a' + (scancode - SDL_SCANCODE_A);
    else if (scancode == SDL_SCANCODE_RETURN)
        ev.key.keysym.sym = SDLK_RETURN;
    else if (scancode == SDL_SCANCODE_BACKSPACE)
        ev.key.keysym.sym = SDLK_BACKSPACE;
    else if (scancode == SDL_SCANCODE_ESCAPE)
        ev.key.keysym.sym = SDLK_ESCAPE;
    else
        ev.key.keysym.sym = SDL_SCANCODE_TO_KEYCODE(scancode);
    push_event(&ev);
    pthread_mutex_unlock(&g_lock);
}

/* ------------------------------------------------------------------ */
/* Audio: the SDL callback contract on an AAudio stream                */
/* ------------------------------------------------------------------ */

static pthread_mutex_t g_audio_lock = PTHREAD_MUTEX_INITIALIZER;
static AAudioStream *g_stream;
static SDL_AudioSpec g_spec;
static int g_audio_paused = 1;          /* SDL opens devices paused */
static int g_audio_open;                /* a device is open: reopens allowed */
static int g_audio_reopens;             /* consecutive ones that delivered
                                           nothing; only AAudio's own
                                           callbacks touch it, and AAudio.h
                                           promises never two at once */
static int g_out_rate;
static double g_res_pos;
static int16_t g_res_scratch[4096 * 2];
/* The device's own underrun count, and the buffer we have grown to answer it
 * -- see audio_tune() below. Touched only from the data callback, which
 * AAudio.h promises is never two at once. */
static int32_t g_audio_xruns;
static int32_t g_audio_bufsize;
static int g_audio_grown;

/* How many reopens in a row may deliver no audio at all before the shim
 * stops trying. A route change that works resets this from the data
 * callback, so this is only ever reached by a stream that dies as fast as
 * it can be opened -- and answering that with silence and a line in the log
 * beats answering it with a thread every 200 ms for the rest of the run. */
/*
 * THE TAP, for a session under measurement: every byte this stream hands
 * the device, and when each callback ran. PLATREVAMP_AUDIO_TAP=<prefix> writes
 * <prefix>.pcm (16-bit stereo at the device's rate, exactly what AAudio was
 * given, the silence of a paused callback included) and <prefix>.txt, one
 * line a callback: monotonic ns, frames, the device's own underrun count,
 * and whether the game was paused or in the background. The callback only
 * copies into a ring; a thread of its own does the writing, so the tap
 * cannot be the stall it is there to catch. Off unless the variable is set,
 * and costs one memcpy of a burst when it is.
 */
enum { TAP_RING = 8u << 20, TAP_EVENTS = 8192 };
struct tap_event { int64_t ns; int32_t frames; int32_t xruns; int32_t paused;
                   uint32_t step, tail, frac; };
/* The viewer's reader state, for the event line: weak, so a shim linked
 * without the viewer still builds. */
extern volatile uint32_t platrevamp_view_audio_step __attribute__((weak));
extern volatile uint32_t platrevamp_view_audio_tail __attribute__((weak));
extern volatile uint32_t platrevamp_view_audio_frac __attribute__((weak));
static uint8_t *g_tap_ring;
static struct tap_event *g_tap_events;
static uint32_t g_tap_w;                 /* bytes the callback appended */
static uint32_t g_tap_ev_w;              /* events the callback recorded */
static uint32_t g_tap_lost;
static FILE *g_tap_pcm, *g_tap_txt;
static pthread_t g_tap_thread;
static int g_tap_stop;
static int g_tap_on;

static void tap_note(AAudioStream *stream, const void *data, int32_t frames,
                     int paused)
{
    uint32_t w, n, off, first, ew;
    struct timespec ts;
    struct tap_event *ev;

    if (!g_tap_on || frames <= 0)
        return;
    n = (uint32_t)frames * 4u;
    w = g_tap_w;
    off = w % TAP_RING;
    first = TAP_RING - off < n ? TAP_RING - off : n;
    memcpy(g_tap_ring + off, data, first);
    if (first < n)
        memcpy(g_tap_ring, (const uint8_t *)data + first, n - first);
    __atomic_store_n(&g_tap_w, w + n, __ATOMIC_RELEASE);
    clock_gettime(CLOCK_MONOTONIC, &ts);
    ew = g_tap_ev_w;
    ev = &g_tap_events[ew % TAP_EVENTS];
    ev->ns = (int64_t)ts.tv_sec * 1000000000LL + ts.tv_nsec;
    ev->frames = frames;
    ev->xruns = AAudioStream_getXRunCount(stream);
    ev->paused = paused;
    ev->step = &platrevamp_view_audio_step != NULL ? platrevamp_view_audio_step : 0;
    ev->tail = &platrevamp_view_audio_tail != NULL ? platrevamp_view_audio_tail : 0;
    ev->frac = &platrevamp_view_audio_frac != NULL ? platrevamp_view_audio_frac : 0;
    __atomic_store_n(&g_tap_ev_w, ew + 1, __ATOMIC_RELEASE);
}

static void *tap_writer(void *arg)
{
    uint32_t r = 0, er = 0;

    (void)arg;
    for (;;) {
        uint32_t w = __atomic_load_n(&g_tap_w, __ATOMIC_ACQUIRE);
        uint32_t ew = __atomic_load_n(&g_tap_ev_w, __ATOMIC_ACQUIRE);
        int stop = __atomic_load_n(&g_tap_stop, __ATOMIC_ACQUIRE);

        if (w - r > TAP_RING) {
            g_tap_lost += (w - r) - TAP_RING;
            r = w - TAP_RING;
        }
        while (r != w) {
            uint32_t off = r % TAP_RING;
            uint32_t n = w - r;

            if (n > TAP_RING - off)
                n = TAP_RING - off;
            fwrite(g_tap_ring + off, 1, n, g_tap_pcm);
            r += n;
        }
        if (ew - er > TAP_EVENTS)
            er = ew - TAP_EVENTS;
        while (er != ew) {
            const struct tap_event *ev = &g_tap_events[er % TAP_EVENTS];

            fprintf(g_tap_txt, "%lld %d %d %d %u %u %u\n", (long long)ev->ns,
                    (int)ev->frames, (int)ev->xruns, (int)ev->paused,
                    (unsigned)ev->step, (unsigned)ev->tail, (unsigned)ev->frac);
            er++;
        }
        fflush(g_tap_pcm);
        fflush(g_tap_txt);
        if (stop)
            break;
        usleep(100000);
    }
    return NULL;
}

static void tap_open(int rate)
{
    const char *prefix = getenv("PLATREVAMP_AUDIO_TAP");
    char path[1024];

    if (prefix == NULL || prefix[0] == '\0' || g_tap_on)
        return;
    g_tap_ring = malloc(TAP_RING);
    g_tap_events = calloc(TAP_EVENTS, sizeof *g_tap_events);
    snprintf(path, sizeof path, "%s.pcm", prefix);
    g_tap_pcm = fopen(path, "wb");
    snprintf(path, sizeof path, "%s.txt", prefix);
    g_tap_txt = fopen(path, "w");
    if (g_tap_ring == NULL || g_tap_events == NULL || g_tap_pcm == NULL
        || g_tap_txt == NULL) {
        LOGE("audio: tap %s could not be opened", prefix);
        free(g_tap_ring); free(g_tap_events);
        if (g_tap_pcm) fclose(g_tap_pcm);
        if (g_tap_txt) fclose(g_tap_txt);
        g_tap_ring = NULL; g_tap_events = NULL;
        g_tap_pcm = NULL; g_tap_txt = NULL;
        return;
    }
    fprintf(g_tap_txt, "# rate %d ns frames xruns paused step tail frac\n", rate);
    g_tap_w = 0; g_tap_ev_w = 0; g_tap_lost = 0; g_tap_stop = 0;
    if (pthread_create(&g_tap_thread, NULL, tap_writer, NULL) != 0) {
        LOGE("audio: tap has no writer thread");
        fclose(g_tap_pcm); fclose(g_tap_txt);
        free(g_tap_ring); free(g_tap_events);
        g_tap_ring = NULL; g_tap_events = NULL;
        g_tap_pcm = NULL; g_tap_txt = NULL;
        return;
    }
    __atomic_store_n(&g_tap_on, 1, __ATOMIC_RELEASE);
    LOGI("audio: tap on, %s.pcm at %d Hz", prefix, rate);
}

static void tap_close(void)
{
    if (!g_tap_on)
        return;
    __atomic_store_n(&g_tap_on, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&g_tap_stop, 1, __ATOMIC_RELEASE);
    pthread_join(g_tap_thread, NULL);
    fclose(g_tap_pcm); fclose(g_tap_txt);
    free(g_tap_ring); free(g_tap_events);
    g_tap_ring = NULL; g_tap_events = NULL;
    g_tap_pcm = NULL; g_tap_txt = NULL;
    LOGI("audio: tap off, %u bytes appended, %u lost to the writer",
         (unsigned)g_tap_w, (unsigned)g_tap_lost);
}

enum { AUDIO_REOPEN_MAX = 8 };

/*
 * DYNAMIC BUFFER SIZING, which a LOW_LATENCY stream on a busy device needs
 * and this shim did not have.
 *
 * AAudio opens a low-latency stream with the smallest buffer the device will
 * take -- one or two bursts, a few milliseconds -- and every callback that
 * misses its deadline is then an underrun the player hears as a click. This
 * app is not a music player: an emulator, four worker threads and a GL
 * compositor share the device with the audio callback, so missing a 4 ms
 * deadline is ordinary rather than exceptional. The ring above was measured
 * clean at the same time as the crackle was audible -- `trimmed 0 starved 0
 * dropped 0` across a whole run -- which is what says the gap is below the
 * ring and in the stream.
 *
 * The cure is the one AAudio is designed for and Oboe's LatencyTuner does:
 * start at a couple of bursts and grow the buffer by one burst whenever the
 * device's own underrun counter moves, up to the stream's capacity. It costs
 * latency only on a device that was going to click without it, and it stops
 * growing the moment the clicks do -- so a device that never underruns keeps
 * the low-latency stream it opened with.
 */
static void audio_tune(AAudioStream *stream)
{
    int32_t xruns = AAudioStream_getXRunCount(stream);
    int32_t burst, cap, want;

    if (xruns <= g_audio_xruns)
        return;
    g_audio_xruns = xruns;
    burst = AAudioStream_getFramesPerBurst(stream);
    cap = AAudioStream_getBufferCapacityInFrames(stream);
    if (burst <= 0 || cap <= 0)
        return;
    want = AAudioStream_getBufferSizeInFrames(stream) + burst;
    if (want > cap)
        want = cap;
    if (want == g_audio_bufsize)
        return;
    g_audio_bufsize = AAudioStream_setBufferSizeInFrames(stream, want);
    /* Said once a growth rather than once an underrun: a device that clicks
     * steadily would otherwise fill the log from the audio thread. */
    if (++g_audio_grown <= 16)
        LOGI("audio: %d underrun(s); buffer now %d frames of %d (burst %d)",
             (int)xruns, (int)g_audio_bufsize, (int)cap, (int)burst);
}

static aaudio_data_callback_result_t audio_cb(AAudioStream *stream,
                                              void *user, void *data,
                                              int32_t frames)
{
    int16_t *out = data;

    (void)stream; (void)user;
    if (frames <= 0)
        return AAUDIO_CALLBACK_RESULT_CONTINUE;
    audio_tune(stream);
    /* This stream is delivering, so whatever it took to get here worked and
     * the next disconnection starts its own count. */
    g_audio_reopens = 0;
    pthread_mutex_lock(&g_audio_lock);
    if (g_audio_paused || g_background || g_spec.callback == NULL) {
        memset(data, 0, (size_t)frames * 4);
        pthread_mutex_unlock(&g_audio_lock);
        tap_note(stream, data, frames, 1);
        return AAUDIO_CALLBACK_RESULT_CONTINUE;
    }
    if (g_out_rate == g_spec.freq) {
        g_spec.callback(g_spec.userdata, (Uint8 *)out, (int)frames * 4);
    } else {
        /* The device refused the game's rate: pull at the game's, hand out
         * at the device's, linearly -- the frontend's own arrangement. */
        const double step = (double)g_spec.freq / (double)g_out_rate;
        double pos = g_res_pos;
        unsigned need, i;

        need = (unsigned)(pos + step * (double)frames) + 2;
        if (need > sizeof g_res_scratch / (2 * sizeof g_res_scratch[0]))
            need = (unsigned)(sizeof g_res_scratch
                              / (2 * sizeof g_res_scratch[0]));
        g_spec.callback(g_spec.userdata, (Uint8 *)g_res_scratch,
                        (int)need * 4);
        for (i = 0; i < (unsigned)frames; i++) {
            unsigned k = (unsigned)pos;
            double f = pos - (double)k;
            const int16_t *a, *b;

            if (k + 1 >= need) {
                k = need >= 2 ? need - 2 : 0;
                f = 0.0;
            }
            a = &g_res_scratch[(size_t)k * 2];
            b = &g_res_scratch[(size_t)(k + 1) * 2];
            out[i * 2 + 0] = (int16_t)(a[0] + (b[0] - a[0]) * f);
            out[i * 2 + 1] = (int16_t)(a[1] + (b[1] - a[1]) * f);
            pos += step;
        }
        g_res_pos = pos - (double)(unsigned)pos;
    }
    pthread_mutex_unlock(&g_audio_lock);
    tap_note(stream, out, frames, 0);
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

/*
 * A STREAM THAT DIES IS OPENED AGAIN, ON A THREAD OF ITS OWN.
 *
 * AAudio reports every disconnection through the error callback -- headphones
 * pulled, a bluetooth speaker taken away, the route changed under the app --
 * and the stream is finished from that moment: no further data callback ever
 * arrives, so the game plays to nobody for the rest of the session and the
 * only cure is killing the app. Nothing above notices, because the mixer is
 * still being asked for samples right up to the disconnection and never
 * again after it.
 *
 * WHERE the recovery happens is not ours to choose. AAudio.h forbids
 * requestStop, requestPause, close and waitForStateChange inside the error
 * callback and says in as many words: "In response, this function should
 * signal or create another thread to stop and close this stream. The other
 * thread could then reopen a stream on another device." So the callback
 * hands the dead stream to a detached thread and returns.
 */
static void audio_err_cb(AAudioStream *stream, void *user,
                         aaudio_result_t err);

/* Build, open and start a stream for the rate the game asked for, and say
 * what the device gave back. Holds no lock: opening blocks, and the data
 * callback wants that lock. */
static AAudioStream *audio_stream_open(int freq, int *rate)
{
    AAudioStreamBuilder *b = NULL;
    AAudioStream *s = NULL;

    if (AAudio_createStreamBuilder(&b) != AAUDIO_OK)
        return NULL;
    AAudioStreamBuilder_setDirection(b, AAUDIO_DIRECTION_OUTPUT);
    AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_I16);
    AAudioStreamBuilder_setChannelCount(b, 2);
    AAudioStreamBuilder_setSampleRate(b, freq);
    AAudioStreamBuilder_setPerformanceMode(b,
                                           AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setDataCallback(b, audio_cb, NULL);
    AAudioStreamBuilder_setErrorCallback(b, audio_err_cb, NULL);
    if (AAudioStreamBuilder_openStream(b, &s) != AAUDIO_OK) {
        AAudioStreamBuilder_delete(b);
        return NULL;
    }
    AAudioStreamBuilder_delete(b);
    *rate = AAudioStream_getSampleRate(s);
    /* Four bursts to begin with -- one is what a device hands back by
     * default and leaves no room at all for a late callback, and two was
     * measured on the RG556 (2026-09-10, the tap) with callbacks arriving
     * up to 10.6 ms after a 10 ms burst: the whole buffer, nothing spare.
     * Forty milliseconds sits under a cushion the game already holds at
     * two hundred, so it costs nothing a player can hear, and audio_tune()
     * still grows it from here if this device underruns anyway. A fresh
     * stream is a fresh count, including the one a disconnection
     * reopened. */
    {
        int32_t burst = AAudioStream_getFramesPerBurst(s);

        g_audio_xruns = 0;
        g_audio_grown = 0;
        g_audio_bufsize = burst > 0
            ? AAudioStream_setBufferSizeInFrames(s, burst * 4)
            : AAudioStream_getBufferSizeInFrames(s);
        LOGI("audio: stream open, buffer %d frames of %d (burst %d)",
             (int)g_audio_bufsize,
             (int)AAudioStream_getBufferCapacityInFrames(s), (int)burst);
    }
    if (AAudioStream_requestStart(s) != AAUDIO_OK) {
        AAudioStream_close(s);
        return NULL;
    }
    return s;
}

/* The recovery. `arg` is the stream the error arrived on, which is this
 * thread's to stop and close and nobody else's. */
static void *audio_restart(void *arg)
{
    AAudioStream *dead = arg, *fresh;
    struct timespec ts;
    int freq, rate = 0;

    pthread_mutex_lock(&g_audio_lock);
    if (g_stream != dead) {        /* closed, or already replaced */
        pthread_mutex_unlock(&g_audio_lock);
        return NULL;
    }
    g_stream = NULL;
    freq = g_spec.freq;
    pthread_mutex_unlock(&g_audio_lock);

    AAudioStream_requestStop(dead);
    AAudioStream_close(dead);

    /* A moment for the route to settle. A device in the middle of being
     * swapped refuses the open, and the wait is also what stops a stream
     * that dies the instant it starts from spinning threads here. */
    ts.tv_sec = 0;
    ts.tv_nsec = 200 * 1000 * 1000;
    nanosleep(&ts, NULL);

    fresh = audio_stream_open(freq, &rate);
    pthread_mutex_lock(&g_audio_lock);
    if (fresh == NULL) {
        pthread_mutex_unlock(&g_audio_lock);
        LOGE("audio: the stream disconnected and would not reopen");
        return NULL;
    }
    if (!g_audio_open || g_stream != NULL) {
        /* The game closed the device while this was opening, or something
         * else got there first: this stream has no owner. */
        pthread_mutex_unlock(&g_audio_lock);
        AAudioStream_requestStop(fresh);
        AAudioStream_close(fresh);
        return NULL;
    }
    g_stream = fresh;
    g_out_rate = rate;
    g_res_pos = 0.0;
    pthread_mutex_unlock(&g_audio_lock);
    LOGI("audio: reopened, device at %d Hz (%d wanted)", rate, freq);
    return NULL;
}

static void audio_err_cb(AAudioStream *stream, void *user,
                         aaudio_result_t err)
{
    pthread_t t;

    (void)user;
    LOGI("audio: stream error %s", AAudio_convertResultToText(err));
    if (++g_audio_reopens > AUDIO_REOPEN_MAX) {
        LOGE("audio: %d reopens delivered nothing; leaving it silent",
             AUDIO_REOPEN_MAX);
        return;
    }
    if (pthread_create(&t, NULL, audio_restart, stream) != 0)
        LOGE("audio: no thread to reopen the stream on");
    else
        pthread_detach(t);
}

SDL_AudioDeviceID SDL_OpenAudioDevice(const char *device, int iscapture,
                                      const SDL_AudioSpec *want,
                                      SDL_AudioSpec *obtained,
                                      int allowed_changes)
{
    AAudioStream *s;
    int rate = 0;

    (void)device; (void)iscapture; (void)allowed_changes;
    if (want == NULL || g_stream != NULL) {
        set_err("audio: already open");
        return 0;
    }
    g_spec = *want;
    g_res_pos = 0.0;
    g_audio_paused = 1;
    g_audio_reopens = 0;
    s = audio_stream_open(want->freq, &rate);
    if (s == NULL) {
        set_err("audio: cannot open a stream");
        return 0;
    }
    pthread_mutex_lock(&g_audio_lock);
    g_stream = s;
    g_out_rate = rate;
    g_audio_open = 1;
    pthread_mutex_unlock(&g_audio_lock);
    tap_open(rate);
    if (obtained != NULL) {
        *obtained = *want;
        /* The resampler above keeps the callback at want->freq whatever the
         * device runs, which is SDL's own no-changes-allowed promise. */
    }
    LOGI("audio: %d Hz wanted, device at %d Hz%s", want->freq, rate,
         rate == want->freq ? "" : " (resampled)");
    return 1;
}

void SDL_CloseAudioDevice(SDL_AudioDeviceID dev)
{
    AAudioStream *s;

    (void)dev;
    /* Cleared under the lock and closed outside it: closing waits for the
     * data callback to return, and that callback holds this lock. */
    pthread_mutex_lock(&g_audio_lock);
    s = g_stream;
    g_stream = NULL;
    g_audio_open = 0;
    pthread_mutex_unlock(&g_audio_lock);
    if (s != NULL) {
        AAudioStream_requestStop(s);
        AAudioStream_close(s);
    }
    tap_close();
}

void SDL_PauseAudioDevice(SDL_AudioDeviceID dev, int pause_on)
{
    (void)dev;
    pthread_mutex_lock(&g_audio_lock);
    g_audio_paused = pause_on;
    pthread_mutex_unlock(&g_audio_lock);
}

void SDL_LockAudioDevice(SDL_AudioDeviceID dev)
{
    (void)dev;
    pthread_mutex_lock(&g_audio_lock);
}

void SDL_UnlockAudioDevice(SDL_AudioDeviceID dev)
{
    (void)dev;
    pthread_mutex_unlock(&g_audio_lock);
}

int SDL_GetNumAudioDevices(int iscapture)
{
    return iscapture ? 0 : 1;
}

const char *SDL_GetAudioDeviceName(int index, int iscapture)
{
    (void)index; (void)iscapture;
    return "AAudio";
}

void mmo_sdlshim_background(int paused)
{
    pthread_mutex_lock(&g_audio_lock);
    g_background = paused;
    pthread_mutex_unlock(&g_audio_lock);
}

/* Any thread may queue an event, as SDL allows; the viewer's
 * platrevamp_viewer_request_quit is the caller. */
int SDL_PushEvent(SDL_Event *ev)
{
    pthread_mutex_lock(&g_lock);
    push_event(ev);
    pthread_cond_broadcast(&g_cond);
    pthread_mutex_unlock(&g_lock);
    return 1;
}

/* A QUIT, from outside the event feeders: the app's exit hook uses it to ask
 * the viewer to leave before the process is torn down under its GL calls. */
void mmo_sdlshim_push_quit(void)
{
    SDL_Event ev;

    memset(&ev, 0, sizeof ev);
    ev.type = SDL_QUIT;
    SDL_PushEvent(&ev);
}
