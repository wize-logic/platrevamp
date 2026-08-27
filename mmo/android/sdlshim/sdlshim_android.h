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

/* One controller button (SDL_CONTROLLER_BUTTON_*), as a level. */
void mmo_sdlshim_button(int button, int down);

/* The left stick / hat, -1..1 per axis. */
void mmo_sdlshim_axis(float lx, float ly);

/* A keyboard key by SDL scancode (adb / a developer's keyboard). */
void mmo_sdlshim_scancode(int scancode, int down);

/* App went to / came back from the background: silence and resume AAudio. */
void mmo_sdlshim_background(int paused);

/* Nonzero once SDL_CreateRenderer succeeded -- the frontend uses it to know
 * the viewer owns the screen and the fallback path must stay away. */
int mmo_sdlshim_active(void);

/* Ask the viewer loop to end (SDL_QUIT), for the app's exit hook. */
void mmo_sdlshim_push_quit(void);

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_SDLSHIM_ANDROID_H */
