/*
 * view_input.h — what the player does, on its way to the game.
 *
 * The window is the only part of this client a person touches, so it is where a
 * keyboard, a mouse and a gamepad become the twelve buttons and the pen the
 * console had — and where the one input it did not have, typed characters,
 * enters the client at all (text_channel.h says why they travel separately).
 *
 * Split out of viewer.c because presentation and input have nothing to say to
 * each other beyond two words of window geometry, and because this half is the
 * half with a state machine in it: a keymap the player may replace, a gamepad
 * that comes and goes, and a mode in which the keyboard stops being a gamepad
 * and starts being a keyboard.
 *
 * Derived from the base engine's pc/sdl/pcview.c (GPLv3): its scancode
 * defaults, its positional gamepad map, its level-not-event reading and its
 * publish-on-change are carried as code rather than re-derived, because they
 * have an oracle we can run. Text is ours; the engine has none.
 *
 * origin: engine | view_input_bind — scancode defaults, the positional gamepad
 * map and the level-not-event reading from pc/sdl/pcview.c; see ORIGINS.md
 */

#ifndef PLATREVAMP_VIEW_INPUT_H
#define PLATREVAMP_VIEW_INPUT_H

#include <SDL.h>

#include "platform.h"
#include "text_channel.h"
#include "view_channel.h"
#include "view_geom.h"

/* The twelve, and no more: a keymap row per button the channel carries. */
#define VIEW_INPUT_KEYS 12

struct view_input {
    struct { SDL_Scancode sc; uint32_t pad; } map[VIEW_INPUT_KEYS];
    SDL_GameController *gc;
    int mouse_down;

    /* What was last published, so an idle window writes nothing. */
    uint32_t sent_keys;
    int sent_touch, sent_tx, sent_ty;

    /* The text page: ours to create, the client's to ask for. */
    struct platrevamp_text_shm *text;
    mmo_shm text_page;
    char text_name[128];
    int typing;              /* SDL_StartTextInput is on and keys are letters */
    unsigned long units;     /* code units sent this session */

    /* The keyboard and mouse past the pad, while the game asks for them
     * (PLATREVAMP_VIEW_FPS_*): what it last asked, whether the pointer is held,
     * and the motion and wheel totals the page carries. */
    uint32_t fps;
    int grabbed;
    int released;            /* Tab let the pointer go, to click on things */
    int32_t fps_dx, fps_dy, fps_wheel;
};

/* The defaults, the empty state, no page. Also the initializer. */
void view_input_init(struct view_input *in);

/* Open a pad that was already plugged in when the window started. SDL's
 * CONTROLLERDEVICEADDED is how a hot-plug arrives; a device that was there
 * first is just a joystick index, and waiting for an event that never comes
 * leaves it dark. */
void view_input_attach_present(struct view_input *in);

/* `--bind a=k,start=return`, SDL's own key names. Returns 0, or -1 having said
 * what it did not understand — a binding silently ignored is a key that does
 * nothing and a player with no way to find out why. */
int view_input_bind(struct view_input *in, const char *spec);

/* Create the text page for a frame channel of this name, so a client that opens
 * "<name>.text" finds it. Never fatal: a window with no text page is a window
 * that cannot type, which is what every session was until now. */
void view_input_open_text(struct view_input *in, const char *channel);
void view_input_close_text(struct view_input *in);

/* Nonzero while the client says a text field is open. */
int view_input_typing(const struct view_input *in);

/* Where the pointer is, in the window the UI is on: the mouse, or on a
 * touchscreen the last finger. Everything here asks this and not SDL, because
 * SDL moves its mouse for a finger only where the event names a window, and
 * on a bare display (KMS) it names none. */
void view_pointer(int *x, int *y);

/* A finger, as the left button of that pointer: rewrites a touch event into
 * the mouse event it stands for and returns 1, or 0 for an event to drop. The
 * window turns SDL's own such events off first (SDL_HINT_TOUCH_MOUSE_EVENTS).
 * `other` is a window whose touches are nobody's, or 0. */
int view_pointer_touch(SDL_Event *ev, Uint32 other, int win_w, int win_h);

/* The touch panel read past the compositor (handheld.h), once a frame before
 * the events: posts what a finger did as a touch of `window`, and from then on
 * SDL's own touches are dropped. Nothing without PLATREVAMP_TOUCH. */
void view_input_panel(Uint32 window);

/* A handheld's own button mapping (handheld.h), if it has one. In place of
 * starting SDL's pads, and before view_input_attach_present. */
void view_input_pads(void);

/* One SDL event. Returns nonzero if it was consumed as text — the window's own
 * chords (fullscreen, screenshot) are not, and Escape is only consumed while a
 * field is open, where it cancels the field rather than ending the session. */
int view_input_event(struct view_input *in, const SDL_Event *ev);

/* Read the keyboard, the gamepad and the mouse as levels and publish them to
 * the frame channel if anything changed. `g` and the sizes are what the window
 * is currently drawing, which is how a mouse position becomes a pen pixel. */
void view_input_publish(struct view_input *in, struct platrevamp_view_shm *shm,
                        const struct platrevamp_view_geom *g, int src_w, int src_h,
                        int sec, int win_w, int win_h);

#endif /* PLATREVAMP_VIEW_INPUT_H */
