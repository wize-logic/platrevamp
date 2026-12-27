/* launch_hand.h -- the front door on a Linux handheld: no mouse, no keyboard,
 * and perhaps two screens. launch_gui.c draws the same pages it always has and
 * calls these; launch_hand.c is only in a handheld's build (Makefile.anbernic,
 * PLATREVAMP_HANDHELD), and everywhere else they are nothing.
 */
#ifndef LAUNCH_HAND_H
#define LAUNCH_HAND_H

#include "raylib.h"

#if defined(PLATREVAMP_HANDHELD)
#define HAND_BUILD 1

/* Before InitWindow, and after it: the pads, then the window onto the panel
 * that takes touch and a picture onto the other one. */
void hand_begin(void);
void hand_open(const char *picture, const char *wordmark);
void hand_close(void);

/* How much larger than on a desktop a page `w` by `h` can be drawn. */
float hand_zoom(float w, float h);

/* A control the page has just drawn, for the D-pad to go to. `list` is 0, or
 * for a list which way there are still rows: 1 up, 2 down, 3 both. */
void hand_mark(Rectangle r, int list);

/* Once a frame, after the page: what the panel and the buttons did, as the
 * mouse and the keys the page looks at; and the ring round the control the
 * D-pad is on. `page` is any number that changes with the page. */
void hand_frame(int page, float zoom);

/* A session began, or ended: the screens are its, or this window's again. */
void hand_session(int on);

#else
#define HAND_BUILD 0

static inline void hand_begin(void) { }
static inline void hand_open(const char *a, const char *b) { (void)a; (void)b; }
static inline void hand_close(void) { }
static inline float hand_zoom(float w, float h) { (void)w; (void)h; return 1.0f; }
static inline void hand_frame(int page, float zoom) { (void)page; (void)zoom; }
static inline void hand_session(int on) { (void)on; }

#endif
#endif
