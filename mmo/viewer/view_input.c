/* view_input.c — see view_input.h. */

#include "view_input.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "handheld.h"
#include "platform.h"

/* ------------------------------------------------------------------ */
/* The maps                                                            */
/* ------------------------------------------------------------------ */

/*
 * BY SCANCODE, AND READ AS A LEVEL. A scancode is a physical key, so a binding
 * survives the player switching keyboard layout; and a level is what the
 * channel carries, so a missed release cannot leave a button stuck down the way
 * an event-tracked mask can when the window loses focus mid-press.
 *
 * WHERE EACH DEFAULT COMES FROM. Confirm and cancel are the retail MMO
 * client's, which is the keyboard a player arriving here already has in their
 * fingers: 31914 binds A to Z and B to X, the opposite way round from the base
 * port, and X and Y to S and A, which is the same. Its remaining twenty-two
 * bindings are for buttons and screens a DS does not have — it never binds L,
 * R, START or SELECT at all — so those four stay the port's. mmo/docs/SETTINGS.md
 * holds the whole table and where each half came from.
 *
 * origin: retail | VIEW_DEFAULT_MAP — the confirm/cancel keys are 31914's own
 * KEY_A and KEY_B defaults, read out of its bindable-action table
 */
static const struct { SDL_Scancode sc; uint32_t pad; } VIEW_DEFAULT_MAP[] = {
    { SDL_SCANCODE_UP,        PLATREVAMP_VIEW_KEY_UP     },
    { SDL_SCANCODE_DOWN,      PLATREVAMP_VIEW_KEY_DOWN   },
    { SDL_SCANCODE_LEFT,      PLATREVAMP_VIEW_KEY_LEFT   },
    { SDL_SCANCODE_RIGHT,     PLATREVAMP_VIEW_KEY_RIGHT  },
    { SDL_SCANCODE_Z,         PLATREVAMP_VIEW_KEY_A      },
    { SDL_SCANCODE_X,         PLATREVAMP_VIEW_KEY_B      },
    { SDL_SCANCODE_S,         PLATREVAMP_VIEW_KEY_X      },
    { SDL_SCANCODE_A,         PLATREVAMP_VIEW_KEY_Y      },
    { SDL_SCANCODE_Q,         PLATREVAMP_VIEW_KEY_L      },
    { SDL_SCANCODE_W,         PLATREVAMP_VIEW_KEY_R      },
    { SDL_SCANCODE_RETURN,    PLATREVAMP_VIEW_KEY_START  },
    { SDL_SCANCODE_BACKSPACE, PLATREVAMP_VIEW_KEY_SELECT },
};

/*
 * The gamepad, POSITIONALLY. A DS has X at the top and the Xbox layout SDL
 * names buttons for has Y there; matching letters would put confirm where
 * cancel is, so the mapping matches thumb positions instead. Not rebindable —
 * a pad has one layout and the whole point of the map above is that a keyboard
 * does not.
 */
static const struct { SDL_GameControllerButton button; uint32_t pad; } PADMAP[] = {
    { SDL_CONTROLLER_BUTTON_A,             PLATREVAMP_VIEW_KEY_B      },
    { SDL_CONTROLLER_BUTTON_B,             PLATREVAMP_VIEW_KEY_A      },
    { SDL_CONTROLLER_BUTTON_X,             PLATREVAMP_VIEW_KEY_Y      },
    { SDL_CONTROLLER_BUTTON_Y,             PLATREVAMP_VIEW_KEY_X      },
    { SDL_CONTROLLER_BUTTON_LEFTSHOULDER,  PLATREVAMP_VIEW_KEY_L      },
    { SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, PLATREVAMP_VIEW_KEY_R      },
    { SDL_CONTROLLER_BUTTON_START,         PLATREVAMP_VIEW_KEY_START  },
    { SDL_CONTROLLER_BUTTON_BACK,          PLATREVAMP_VIEW_KEY_SELECT },
    { SDL_CONTROLLER_BUTTON_DPAD_UP,       PLATREVAMP_VIEW_KEY_UP     },
    { SDL_CONTROLLER_BUTTON_DPAD_DOWN,     PLATREVAMP_VIEW_KEY_DOWN   },
    { SDL_CONTROLLER_BUTTON_DPAD_LEFT,     PLATREVAMP_VIEW_KEY_LEFT   },
    { SDL_CONTROLLER_BUTTON_DPAD_RIGHT,    PLATREVAMP_VIEW_KEY_RIGHT  },
};

#define PADMAP_N ((int)(sizeof PADMAP / sizeof PADMAP[0]))

/* A left stick reported as the d-pad past a deadzone. No oracle exists — a DS
 * has no stick — so the number is a preference, written once here. */
#define VIEW_STICK_DEADZONE 12000

/* The pad bits by name, for --bind. The DS's own button order rather than
 * alphabetical, because that is how a player thinks about them. */
static const struct { const char *name; uint32_t pad; } PADNAMES[] = {
    { "a", PLATREVAMP_VIEW_KEY_A }, { "b", PLATREVAMP_VIEW_KEY_B },
    { "x", PLATREVAMP_VIEW_KEY_X }, { "y", PLATREVAMP_VIEW_KEY_Y },
    { "l", PLATREVAMP_VIEW_KEY_L }, { "r", PLATREVAMP_VIEW_KEY_R },
    { "start", PLATREVAMP_VIEW_KEY_START }, { "select", PLATREVAMP_VIEW_KEY_SELECT },
    { "up", PLATREVAMP_VIEW_KEY_UP }, { "down", PLATREVAMP_VIEW_KEY_DOWN },
    { "left", PLATREVAMP_VIEW_KEY_LEFT }, { "right", PLATREVAMP_VIEW_KEY_RIGHT },
};

#define PADNAMES_N ((int)(sizeof PADNAMES / sizeof PADNAMES[0]))

void view_input_init(struct view_input *in)
{
    memset(in, 0, sizeof *in);
    memcpy(in->map, VIEW_DEFAULT_MAP, sizeof in->map);
    in->text_page.fd = -1;
}

#if defined(__ANDROID__)
/* The shim there makes a mouse of a finger by itself (android/sdlshim). */
void view_pointer(int *x, int *y)
{
    SDL_GetMouseState(x, y);
}
#else
static int touch_seen, touch_x, touch_y;
static SDL_FingerID touch_finger;
static int touch_down;
#if defined(__linux__)
/* The panel's own touches, posted as SDL's under a number of their own. */
#define PANEL_TOUCH ((SDL_TouchID)0x70616e65)
static struct hand_touch panel = { .fd = -1 };
#endif

void view_pointer(int *x, int *y)
{
    if (!touch_seen) {
        SDL_GetMouseState(x, y);
        return;
    }
    *x = touch_x;
    *y = touch_y;
}

int view_pointer_touch(SDL_Event *ev, Uint32 other, int win_w, int win_h)
{
    SDL_TouchFingerEvent t = ev->tfinger;
    Uint32 type = ev->type;

#if defined(__linux__)
    if (panel.fd >= 0 && t.touchId != PANEL_TOUCH)
        return 0;
#endif
    if (other != 0 && t.windowID == other)
        return 0;
    /* One finger is the pen; a second one is not another. */
    if (type == SDL_FINGERDOWN ? touch_down
                               : !touch_down || t.fingerId != touch_finger)
        return 0;
    if (!touch_seen)
        fprintf(stderr, "platrevamp-view: touch: the first is at %.2f, %.2f\n",
                t.x, t.y);
    touch_seen = 1;
    touch_finger = t.fingerId;
    touch_down = type != SDL_FINGERUP;
    touch_x = (int)(t.x * (float)win_w);
    touch_y = (int)(t.y * (float)win_h);
    if (touch_x >= win_w) touch_x = win_w - 1;
    if (touch_y >= win_h) touch_y = win_h - 1;

    memset(ev, 0, sizeof *ev);
    if (type == SDL_FINGERMOTION) {
        ev->type = SDL_MOUSEMOTION;
        ev->motion.timestamp = t.timestamp;
        ev->motion.state = SDL_BUTTON_LMASK;
        ev->motion.x = touch_x;
        ev->motion.y = touch_y;
    } else {
        ev->type = touch_down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
        ev->button.timestamp = t.timestamp;
        ev->button.button = SDL_BUTTON_LEFT;
        ev->button.state = touch_down ? SDL_PRESSED : SDL_RELEASED;
        ev->button.clicks = 1;
        ev->button.x = touch_x;
        ev->button.y = touch_y;
    }
    return 1;
}

void view_input_panel(Uint32 window)
{
#if defined(__linux__)
    static int tried;
    SDL_Event ev;
    float x = 0, y = 0;
    int what;

    if (!tried) {
        tried = 1;
        hand_touch_open(&panel);
    }
    what = hand_touch_next(&panel, &x, &y);
    if (what == HAND_NONE)
        return;
    memset(&ev, 0, sizeof ev);
    ev.type = what == HAND_DOWN ? SDL_FINGERDOWN
              : what == HAND_UP ? SDL_FINGERUP : SDL_FINGERMOTION;
    ev.tfinger.timestamp = SDL_GetTicks();
    ev.tfinger.touchId = PANEL_TOUCH;
    ev.tfinger.windowID = window;
    ev.tfinger.x = x;
    ev.tfinger.y = y;
    SDL_PushEvent(&ev);
#else
    (void)window;
#endif
}

void view_input_pads(void)
{
#if defined(__linux__)
    hand_pads("platrevamp-view");
#endif
}

/* Each button once, by the number and by what it was taken for: what the next
 * handheld's buttons are, in a log a player can send. */
static void pad_note(const SDL_Event *ev)
{
    static Uint32 joy, pad;
    int b = ev->type == SDL_JOYBUTTONDOWN ? ev->jbutton.button
                                          : ev->cbutton.button;
    Uint32 *seen = ev->type == SDL_JOYBUTTONDOWN ? &joy : &pad;

    if (b > 31 || (*seen & (1u << b)) != 0)
        return;
    *seen |= 1u << b;
    if (seen == &joy)
        fprintf(stderr, "platrevamp-view: button %d\n", b);
    else
        fprintf(stderr, "platrevamp-view:   is %s\n",
                SDL_GameControllerGetStringForButton(
                    (SDL_GameControllerButton)b));
}
#endif

void view_input_attach_present(struct view_input *in)
{
    int i, n;

    if (in->gc != NULL)
        return;
    n = SDL_NumJoysticks();
    for (i = 0; i < n; i++) {
        if (!SDL_IsGameController(i))
            continue;
        in->gc = SDL_GameControllerOpen(i);
        if (in->gc != NULL) {
#if defined(__ANDROID__)
            /* The SDL stand-in there reads the app's own buttons, unmapped. */
            fprintf(stderr, "platrevamp-view: gamepad: %s\n",
                    SDL_GameControllerName(in->gc));
#else
            char *map = SDL_GameControllerMapping(in->gc);

            fprintf(stderr, "platrevamp-view: gamepad: %s (%s)\n",
                    SDL_GameControllerName(in->gc), map != NULL ? map : "?");
            SDL_free(map);
#endif
            return;
        }
    }
}

int view_input_bind(struct view_input *in, const char *spec)
{
    char buf[512], *p;

    snprintf(buf, sizeof buf, "%s", spec);
    for (p = strtok(buf, ","); p != NULL; p = strtok(NULL, ",")) {
        char *eq = strchr(p, '=');
        SDL_Scancode sc;
        int i, found = -1;

        if (eq == NULL) {
            fprintf(stderr, "platrevamp-view: --bind wants PAD=KEY, got '%s'\n", p);
            return -1;
        }
        *eq = '\0';
        for (i = 0; i < PADNAMES_N; i++)
            if (SDL_strcasecmp(p, PADNAMES[i].name) == 0) found = i;
        if (found < 0) {
            fprintf(stderr, "platrevamp-view: --bind: no button named '%s'\n", p);
            return -1;
        }
        sc = SDL_GetScancodeFromName(eq + 1);
        if (sc == SDL_SCANCODE_UNKNOWN) {
            fprintf(stderr, "platrevamp-view: --bind: no key named '%s' (SDL's "
                            "names: a..z, Return, Space, Left Shift, "
                            "Keypad 5)\n", eq + 1);
            return -1;
        }
        for (i = 0; i < VIEW_INPUT_KEYS; i++)
            if (in->map[i].pad == PADNAMES[found].pad) in->map[i].sc = sc;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* The text page                                                       */
/* ------------------------------------------------------------------ */

/*
 * Created by the window and named after the frame channel, so a client that
 * wants characters opens "<channel>.text" and one that does not never notices.
 * Zeroed and stamped before the magic goes down: a client attaching in the
 * middle of this must not find a magic over a ring full of a previous session's
 * keystrokes.
 */
void view_input_open_text(struct view_input *in, const char *channel)
{
    struct platrevamp_text_shm *t = NULL;

    if (in->text != NULL) return;
    snprintf(in->text_name, sizeof in->text_name, "%s%s", channel,
             PLATREVAMP_TEXT_SUFFIX);
    if (mmo_shm_create(&in->text_page, in->text_name, sizeof *t) != 0) {
        fprintf(stderr, "platrevamp-view: no text channel '%s' (%s); the buttons "
                        "still work\n", in->text_name, mmo_plat_error());
        in->text_name[0] = '\0';
        return;
    }
    t = (struct platrevamp_text_shm *)in->text_page.addr;
    memset(t, 0, sizeof *t);
    t->version = PLATREVAMP_TEXT_VERSION;
    t->writer = (uint32_t)mmo_plat_pid();
    __atomic_store_n(&t->magic, PLATREVAMP_TEXT_MAGIC, __ATOMIC_RELEASE);
    in->text = t;
}

void view_input_close_text(struct view_input *in)
{
    if (in->text == NULL) return;
    /* The window owns this page: nothing else may be typing into it, so it goes
     * away with the window rather than being left for the next one to find with
     * a dead pid in it. */
    in->text->magic = 0;
    in->text->writer = 0;
    mmo_shm_close(&in->text_page);
    if (in->text_name[0] != '\0') mmo_shm_unlink(in->text_name);
    in->text = NULL;
}

int view_input_typing(const struct view_input *in)
{
    return in->text != NULL && in->text->want != 0;
}

/* ------------------------------------------------------------------ */
/* Events                                                              */
/* ------------------------------------------------------------------ */

static void view_input_push(struct view_input *in, uint32_t kind, uint32_t unit)
{
    platrevamp_text_push(in->text, kind, unit);
    if (kind == PLATREVAMP_TEXT_UNIT) in->units++;
}

int view_input_event(struct view_input *in, const SDL_Event *ev)
{
    int typing = view_input_typing(in);

    /*
     * A GAME THAT ASKED FOR THE KEYBOARD AND MOUSE (the development
     * first-person mods). While the pointer is held, its motion is look and
     * its buttons are fire, never a pen; the wheel changes weapon; and while
     * the mods are on at all, Escape is the game's menu key (read as a level
     * in view_input_publish) and does not end the session.
     */
    if (!typing && (in->fps & PLATREVAMP_VIEW_FPS_MODS)) {
        switch (ev->type) {
        case SDL_MOUSEMOTION:
            if (in->grabbed) {
                in->fps_dx += ev->motion.xrel;
                in->fps_dy += ev->motion.yrel;
                return 1;
            }
            break;
        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP:
            if (in->grabbed)
                return 1;
            break;
        case SDL_MOUSEWHEEL:
            if (in->fps & PLATREVAMP_VIEW_FPS_KEYS) {
                in->fps_wheel += ev->wheel.y;
                return 1;
            }
            break;
        case SDL_KEYDOWN:
            if (ev->key.keysym.sym == SDLK_ESCAPE)
                return 1;
            /* Tab lets the pointer go -- to click the chat, a window, the
             * touch screen -- and takes it back. The keys keep working. */
            if (ev->key.keysym.sym == SDLK_TAB && (in->fps & PLATREVAMP_VIEW_FPS_MOUSE)) {
                if (!ev->key.repeat)
                    in->released = !in->released;
                return 1;
            }
            break;
        default:
            break;
        }
    }

    switch (ev->type) {
    case SDL_MOUSEBUTTONDOWN:
        if (ev->button.button == SDL_BUTTON_LEFT) in->mouse_down = 1;
        return 0;
    case SDL_MOUSEBUTTONUP:
        if (ev->button.button == SDL_BUTTON_LEFT) in->mouse_down = 0;
        return 0;
#if !defined(__ANDROID__)
    case SDL_JOYBUTTONDOWN:
    case SDL_CONTROLLERBUTTONDOWN:
        if (getenv("PLATREVAMP_PAD_MAP") != NULL)
            pad_note(ev);
        return 0;
#endif
    case SDL_CONTROLLERDEVICEADDED:
        if (in->gc == NULL) {
            in->gc = SDL_GameControllerOpen(ev->cdevice.which);
            if (in->gc != NULL)
                fprintf(stderr, "platrevamp-view: gamepad: %s\n",
                        SDL_GameControllerName(in->gc));
        }
        return 0;
    case SDL_CONTROLLERDEVICEREMOVED:
        if (in->gc != NULL &&
            ev->cdevice.which ==
                SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(in->gc))) {
            SDL_GameControllerClose(in->gc);
            in->gc = NULL;
            fprintf(stderr, "platrevamp-view: gamepad removed\n");
        }
        return 0;
    case SDL_TEXTINPUT: {
        /*
         * THE CHARACTERS COME FROM SDL_TEXTINPUT AND NOT FROM KEYCODES, which
         * is the whole reason this path exists: a keycode is a key on a US
         * keyboard, while this is what the player's own layout, dead keys and
         * input method actually produced. UTF-8 in, UTF-16 code units out, one
         * event each, so a code point outside the BMP arrives as its surrogate
         * pair in order.
         */
        const unsigned char *s = (const unsigned char *)ev->text.text;
        unsigned len = (unsigned)strlen(ev->text.text), i = 0;

        if (!typing) return 0;
        while (i < len) {
            uint16_t u[2];
            unsigned used = 1, n;

            n = platrevamp_text_utf8_to_utf16(s + i, len - i, u, &used);
            for (unsigned k = 0; k < n; k++)
                view_input_push(in, PLATREVAMP_TEXT_UNIT, u[k]);
            i += used ? used : 1;
        }
        return 1;
    }
    case SDL_KEYDOWN: {
        /* The edits a character stream cannot express. Only while a field is
         * open: outside one these keys are the pad (Backspace is Select) and
         * Escape closes the window, which the caller still owns. */
        uint32_t kind = 0;

        if (!typing) return 0;
        switch (ev->key.keysym.sym) {
        case SDLK_BACKSPACE: kind = PLATREVAMP_TEXT_BACKSPACE; break;
        case SDLK_DELETE:    kind = PLATREVAMP_TEXT_DELETE;    break;
        case SDLK_LEFT:      kind = PLATREVAMP_TEXT_LEFT;      break;
        case SDLK_RIGHT:     kind = PLATREVAMP_TEXT_RIGHT;     break;
        case SDLK_HOME:      kind = PLATREVAMP_TEXT_HOME;      break;
        case SDLK_END:       kind = PLATREVAMP_TEXT_END;       break;
        case SDLK_ESCAPE:    kind = PLATREVAMP_TEXT_CANCEL;    break;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            /* Alt+Enter is the fullscreen chord and must not commit a line. */
            if ((ev->key.keysym.mod & KMOD_ALT) != 0) return 0;
            kind = PLATREVAMP_TEXT_COMMIT;
            break;
        default: return 0;
        }
        view_input_push(in, kind, 0);
        return 1;
    }
    default:
        return 0;
    }
}

/* ------------------------------------------------------------------ */
/* Publishing                                                          */
/* ------------------------------------------------------------------ */

static uint32_t view_keys_to_pad(const struct view_input *in,
                                 const Uint8 *state, int nkeys, int alt_held)
{
    uint32_t m = 0;
    int i;

    if (state == NULL) return 0;
    for (i = 0; i < VIEW_INPUT_KEYS; i++) {
        if ((int)in->map[i].sc >= nkeys || !state[in->map[i].sc]) continue;
        /* Alt+Enter is the fullscreen chord; it must not leak Start. */
        if (alt_held && in->map[i].sc == SDL_SCANCODE_RETURN) continue;
        m |= in->map[i].pad;
    }
    return m;
}

static uint32_t view_axes_to_pad(int lx, int ly)
{
    uint32_t m = 0;

    if (lx <= -VIEW_STICK_DEADZONE) m |= PLATREVAMP_VIEW_KEY_LEFT;
    if (lx >=  VIEW_STICK_DEADZONE) m |= PLATREVAMP_VIEW_KEY_RIGHT;
    if (ly <= -VIEW_STICK_DEADZONE) m |= PLATREVAMP_VIEW_KEY_UP;
    if (ly >=  VIEW_STICK_DEADZONE) m |= PLATREVAMP_VIEW_KEY_DOWN;
    return m;
}

static uint32_t view_controller_to_pad(SDL_GameController *gc)
{
    uint32_t m = 0;
    int i;

    if (gc == NULL) return 0;
    for (i = 0; i < PADMAP_N; i++)
        if (SDL_GameControllerGetButton(gc, PADMAP[i].button)) m |= PADMAP[i].pad;
    return m | view_axes_to_pad(
        SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_LEFTX),
        SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_LEFTY));
}

void view_input_publish(struct view_input *in, struct platrevamp_view_shm *shm,
                        const struct platrevamp_view_geom *g, int src_w, int src_h,
                        int sec, int win_w, int win_h)
{
    int nkeys = 0, alt, touch_on, tx, ty, typing;
    const Uint8 *state;
    uint32_t keys;

    if (shm == NULL) return;
    typing = view_input_typing(in);

    /*
     * ENTERING A TEXT FIELD RELEASES THE PAD. A player holding a direction when
     * a chat box opens would otherwise walk until they pressed and released it
     * again, because the level that would clear it is no longer being read.
     */
    if (typing != in->typing) {
        in->typing = typing;
        if (typing) SDL_StartTextInput();
        else        SDL_StopTextInput();
    }

    state = SDL_GetKeyboardState(&nkeys);
    alt = (SDL_GetModState() & KMOD_ALT) != 0;
    /* The keyboard is letters while a field is open; the gamepad is never
     * letters, so it keeps driving the game underneath one. */
    keys = (typing ? 0u : view_keys_to_pad(in, state, nkeys, alt))
         | view_controller_to_pad(in->gc);

    /*
     * THE KEYBOARD AND MOUSE PAST THE PAD. The game says what it wants in
     * out_fps; the answer is written every frame it asks. In free play the
     * pad's letter keys (W is R, A is Y, S is X...) give way to Quake's own
     * binds, and only the arrows, Return and Backspace stay the pad's; with
     * the mods on at all, Escape is the game's: its menu in free play, back
     * out of a menu otherwise.
     */
    in->fps = shm->out_fps;
    {
        int want = (in->fps & PLATREVAMP_VIEW_FPS_MOUSE) && !typing && !in->released
                   && SDL_GetKeyboardFocus() != NULL;

        if (want != in->grabbed) {
            SDL_SetRelativeMouseMode(want ? SDL_TRUE : SDL_FALSE);
            in->grabbed = want;
        }
    }
    if ((in->fps & PLATREVAMP_VIEW_FPS_MODS) && !typing) {
        int esc = SDL_SCANCODE_ESCAPE < nkeys && state[SDL_SCANCODE_ESCAPE];

        if (in->fps & PLATREVAMP_VIEW_FPS_KEYS) {
            static const struct { SDL_Scancode sc; uint32_t fk; } FK[] = {
                { SDL_SCANCODE_W, PLATREVAMP_VIEW_FK_FORWARD },
                { SDL_SCANCODE_S, PLATREVAMP_VIEW_FK_BACK },
                { SDL_SCANCODE_A, PLATREVAMP_VIEW_FK_LEFT },
                { SDL_SCANCODE_D, PLATREVAMP_VIEW_FK_RIGHT },
                { SDL_SCANCODE_SPACE, PLATREVAMP_VIEW_FK_JUMP },
                { SDL_SCANCODE_LCTRL, PLATREVAMP_VIEW_FK_FIRE },
                { SDL_SCANCODE_RCTRL, PLATREVAMP_VIEW_FK_FIRE },
                { SDL_SCANCODE_LSHIFT, PLATREVAMP_VIEW_FK_WALK },
                { SDL_SCANCODE_RSHIFT, PLATREVAMP_VIEW_FK_WALK },
                { SDL_SCANCODE_E, PLATREVAMP_VIEW_FK_USE },
                { SDL_SCANCODE_RIGHTBRACKET, PLATREVAMP_VIEW_FK_NEXT },
                { SDL_SCANCODE_LEFTBRACKET, PLATREVAMP_VIEW_FK_PREV },
                { SDL_SCANCODE_LALT, PLATREVAMP_VIEW_FK_STRAFE },
                { SDL_SCANCODE_RALT, PLATREVAMP_VIEW_FK_STRAFE },
            };
            uint32_t fk = 0, mb;
            int i;

            for (i = 0; i < (int)(sizeof FK / sizeof FK[0]); i++)
                if ((int)FK[i].sc < nkeys && state[FK[i].sc]) fk |= FK[i].fk;
            for (i = 0; i < 8; i++)
                if (SDL_SCANCODE_1 + i < nkeys && state[SDL_SCANCODE_1 + i])
                    fk |= PLATREVAMP_VIEW_FK_WEAPON1 << i;
            mb = SDL_GetMouseState(NULL, NULL);
            if (in->grabbed) {
                if (mb & SDL_BUTTON(SDL_BUTTON_LEFT)) fk |= PLATREVAMP_VIEW_FK_MOUSE1;
                if (mb & SDL_BUTTON(SDL_BUTTON_RIGHT)) fk |= PLATREVAMP_VIEW_FK_MOUSE2;
                if (mb & SDL_BUTTON(SDL_BUTTON_MIDDLE)) fk |= PLATREVAMP_VIEW_FK_MOUSE3;
            }
            shm->in_fps_keys = fk;
            shm->in_fps_dx = in->fps_dx;
            shm->in_fps_dy = in->fps_dy;
            shm->in_fps_wheel = in->fps_wheel;

            /* The pad: arrows, Return and Backspace from the keyboard, the
             * gamepad whole, and Escape as X, the field's menu. */
            keys = view_controller_to_pad(in->gc);
            if (SDL_SCANCODE_UP < nkeys && state[SDL_SCANCODE_UP]) keys |= PLATREVAMP_VIEW_KEY_UP;
            if (SDL_SCANCODE_DOWN < nkeys && state[SDL_SCANCODE_DOWN]) keys |= PLATREVAMP_VIEW_KEY_DOWN;
            if (SDL_SCANCODE_LEFT < nkeys && state[SDL_SCANCODE_LEFT]) keys |= PLATREVAMP_VIEW_KEY_LEFT;
            if (SDL_SCANCODE_RIGHT < nkeys && state[SDL_SCANCODE_RIGHT]) keys |= PLATREVAMP_VIEW_KEY_RIGHT;
            if (!alt && SDL_SCANCODE_RETURN < nkeys && state[SDL_SCANCODE_RETURN]) keys |= PLATREVAMP_VIEW_KEY_START;
            if (SDL_SCANCODE_BACKSPACE < nkeys && state[SDL_SCANCODE_BACKSPACE]) keys |= PLATREVAMP_VIEW_KEY_SELECT;
            if (esc) keys |= PLATREVAMP_VIEW_KEY_X;
        } else {
            shm->in_fps_keys = 0;
            if (esc) keys |= PLATREVAMP_VIEW_KEY_B;
        }
        /* The game reads the page only once a window has spoken. */
        if (shm->in_seq == 0) {
            __sync_synchronize();
            shm->in_seq++;
        }
    }

    /*
     * NOTHING PUBLISHES `in_turbo`. Tab and the shoulder triggers used to hold
     * the game's frame pacer open for as long as they were down; a client whose
     * world is on a server cannot run its own frames faster than the server
     * sends them, so the key bought a sped-up picture of a session going at the
     * same speed it always did. The page keeps the word because the engine's
     * own pc_view.h still declares it and the two structs are compared field by
     * field (viewer/channel_drift.c), so it stays at zero for the run.
     */

    touch_on = 0;
    tx = in->sent_tx;
    ty = in->sent_ty;
    if (in->mouse_down) {
        int mx = 0, my = 0;

        view_pointer(&mx, &my);
        if (platrevamp_view_window_to_touch(g, src_w, src_h, sec, win_w, win_h,
                                         mx, my, &tx, &ty) == 0)
            touch_on = 1;
    }

    /*
     * PUBLISHED ONLY ON CHANGE, and in_seq bumped after the words it describes:
     * the game reads that counter to tell a live player from a script, so a
     * bump with nothing behind it would silence a scripted run for nothing.
     */
    if (keys != in->sent_keys || touch_on != in->sent_touch ||
        (touch_on && (tx != in->sent_tx || ty != in->sent_ty))) {
        shm->in_keys = keys;
        shm->in_touch = (uint32_t)touch_on;
        shm->in_touch_x = (uint32_t)tx;
        shm->in_touch_y = (uint32_t)ty;
        __sync_synchronize();
        shm->in_seq++;
        in->sent_keys = keys;
        in->sent_touch = touch_on;
        in->sent_tx = tx;
        in->sent_ty = ty;
    }
}
