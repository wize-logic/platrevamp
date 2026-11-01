/*
 * sdlshim_android.h -- the frontend's half of the shim.
 *
 * The viewer thread speaks SDL.h; the app's glue thread speaks this. The
 * frontend owns the activity, the input queue and the lifecycle, and feeds
 * them in here; the shim owns EGL, the GL state, AAudio and the event queue,
 * all on the viewer's own thread.
 */

#ifndef PLATREVAMP_SDLSHIM_ANDROID_H
#define PLATREVAMP_SDLSHIM_ANDROID_H

#include <android/native_window.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The surface, as the framework grants and revokes it. set_window(NULL)
 * BLOCKS until the render thread has released the EGL surface, because the
 * window is invalid the moment APP_CMD_TERM_WINDOW returns. */
void mmo_sdlshim_set_window(ANativeWindow *win);

/* A touch, in device pixels. action: 0 down, 1 move, 2 up/cancel.
 * `fingers` is the live pointer count; the second finger turns the gesture
 * into a wheel and the shim says so by ending the left drag. */
void mmo_sdlshim_touch(int action, float x, float y, int fingers, float y2);

/*
 * EVERY POINTER ON THE GLASS, which the single-mouse feeder above cannot
 * carry and the on-screen pad cannot do without: holding a direction while
 * pressing A is two fingers, and a shim that only ever knows about pointer
 * zero can express one of them. Device pixels, `n` live pointers, `action`
 * the same 0 down / 1 move / 2 up, and `act_index` which of the `n` the
 * action is about (-1 when it is about none of them, as on a plain move).
 *
 * The pad takes the pointers that landed on it and the rest fall through to
 * the pen and the wheel exactly as before, so a device with no pad shown
 * behaves as it did.
 */
#define MMO_SDLSHIM_PT_MAX 8    /* more fingers than a pad and a pen need */

struct mmo_sdlshim_pt { float x, y; };

void mmo_sdlshim_pointers(int action, const struct mmo_sdlshim_pt *pts, int n,
                          int act_index);

/*
 * A REAL PAD ARRIVED, so the drawn one is clutter and hides itself. Called
 * the first time a gamepad keycode or a joystick axis reaches the frontend:
 * an RG556 has its buttons under the player's thumbs already, and a phone
 * never sends this. PLATREVAMP_TOUCH_PAD=1 keeps it up anyway, =0 never draws
 * it at all.
 */
void mmo_sdlshim_pad_saw_gamepad(void);

/*
 * THE PAD BELONGS TO THE GAME, NOT TO EVERY SCREEN. It starts DISABLED and
 * the frontend turns it on when the viewer proper takes the renderer over.
 * The front door runs first on that same thread and same surface, and it is
 * a login form: a d-pad drawn across it would sit on top of the fields and,
 * worse, EAT the taps that land on them, because a pointer the pad claims is
 * a pointer nothing else ever sees. A phone would install this and be unable
 * to type its password.
 */
void mmo_sdlshim_pad_enable(int on);

/* One controller button (SDL_CONTROLLER_BUTTON_*), as a level. */
void mmo_sdlshim_button(int button, int down);

/* The left stick / hat, -1..1 per axis. */
void mmo_sdlshim_axis(float lx, float ly);

/* A keyboard key by SDL scancode (adb / a developer's keyboard). */
void mmo_sdlshim_scancode(int scancode, int down);

/*
 * WHAT THE SYSTEM KEYBOARD TYPED, as the bytes the activity wrote down its
 * pipe and the frontend read off its looper: UTF-8 text with a few control
 * bytes for the edits and one record for the rows the keyboard covers (the
 * values are in PlatRevampActivity.java and sdlshim.c, "The keyboard"). The
 * shim turns them into the viewer's events and lays the window out above
 * the keyboard; the shim asks for the keyboard through the frontend's
 * mmo_android_ime_show.
 */
void mmo_sdlshim_ime_bytes(const unsigned char *bytes, size_t n);

/* App went to / came back from the background: silence and resume AAudio. */
void mmo_sdlshim_background(int paused);

/* Nonzero once SDL_CreateRenderer succeeded -- the frontend uses it to know
 * the viewer owns the screen and the fallback path must stay away. */
int mmo_sdlshim_active(void);

/*
 * THE 3D LAYER ON THE GPU (the engine's pc_gpu3d_gl.h keep mode). The
 * engine draws the 3D layer into a texture it keeps and publishes the rest
 * of the picture natively with what its blend unit would have needed; this
 * shim binds that texture through an EGLImage, waits on the engine's fence,
 * runs the engine's own combine shader (pc_gpu3d_combine.h) at the grid, and
 * draws the result where the viewer draws the game. The frontend asks
 * _ready() once the renderer is up -- the program compiled, the image and
 * sync entry points resolved -- and only then asks the engine to keep, so a
 * device that cannot present this way runs the readback path as before --
 * and so does one whose context came up as ES 2, because the combine is
 * ES 3 (SDL_CreateRenderer asks for 3 first and says in the log what it
 * got). The viewer hands each kept frame over with _frame() (view_hd3d.h)
 * after uploading the native composite; a frame whose kept 3D and page are
 * byte for byte the last one's shows the last combined picture again
 * instead of combining it twice. The shim gives the slot back to the
 * engine with a fence after the swap, and with a fence on every other
 * path too.
 */
struct view_hd3d_frame;
int mmo_sdlshim_hd3d_ready(void);
int mmo_sdlshim_hd3d_frame(const struct view_hd3d_frame *f);

/* Ask the viewer loop to end (SDL_QUIT), for the app's exit hook. */
void mmo_sdlshim_push_quit(void);

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_SDLSHIM_ANDROID_H */
