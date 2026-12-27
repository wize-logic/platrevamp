/* launch_hand.c -- see launch_hand.h.
 *
 * EVERYTHING BECOMES THE MOUSE. The pages are raygui's, which knows a pointer
 * and nothing else, so a finger is the left button where it lands and the
 * D-pad moves the pointer from one control to the next, with A its button. B
 * is Escape, which every page already takes for Back.
 *
 * raylib draws on SDL2 in this build and reads its events from SDL's queue, so
 * that is where these go. It turns SDL's own finger-to-mouse events off.
 */

#include "launch_hand.h"

#include "SDL.h"
#include "handheld.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MARKS 96

struct mark {
    Rectangle r;
    int list;
};

static struct hand_touch panel = { .fd = -1 };
static SDL_Window *top;
static SDL_Renderer *top_ren;
static SDL_Texture *top_tex[2];
/* raylib's own, which it made current once and counts on finding so. Anything
 * done to the other window can leave that one's in its place. */
static SDL_Window *ours;
static SDL_GLContext our_gl;
static SDL_GameController *pad;

static struct mark marks[MARKS];
static int marks_n;
static Vector2 at;          /* the middle of the control the D-pad is on */
static int steering;        /* the D-pad was used last, and not a finger */
static float page_was[3];   /* the page, and the size it was drawn at */
static Uint32 held;         /* the pad's buttons at the last frame */
static int settled;         /* every button was let go since a session */
static Uint64 repeat_at;
static int click_up, key_up;    /* what to let go of at the next frame */

/* ------------------------------------------------------------------ */
/* Events                                                              */
/* ------------------------------------------------------------------ */

static void post_mouse(Uint32 type, float x, float y)
{
    SDL_Event ev;

    memset(&ev, 0, sizeof ev);
    ev.type = SDL_MOUSEMOTION;
    ev.motion.x = (int)x;
    ev.motion.y = (int)y;
    SDL_PushEvent(&ev);
    if (type == SDL_MOUSEMOTION)
        return;
    memset(&ev, 0, sizeof ev);
    ev.type = type;
    ev.button.button = SDL_BUTTON_LEFT;
    ev.button.state = type == SDL_MOUSEBUTTONDOWN ? SDL_PRESSED : SDL_RELEASED;
    ev.button.x = (int)x;
    ev.button.y = (int)y;
    SDL_PushEvent(&ev);
}

static void post_key(SDL_Scancode sc, int down)
{
    SDL_Event ev;

    memset(&ev, 0, sizeof ev);
    ev.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    ev.key.state = down ? SDL_PRESSED : SDL_RELEASED;
    ev.key.keysym.scancode = sc;
    ev.key.keysym.sym = SDL_GetKeyFromScancode(sc);
    SDL_PushEvent(&ev);
    key_up = down ? (int)sc : 0;
}

/* ------------------------------------------------------------------ */
/* The two screens                                                     */
/* ------------------------------------------------------------------ */

static void top_draw(void)
{
    int i, ow = 0, oh = 0;

    if (top_ren == NULL)
        return;
    SDL_RenderSetViewport(top_ren, NULL);
    SDL_GetRendererOutputSize(top_ren, &ow, &oh);
    SDL_SetRenderDrawColor(top_ren, 18, 28, 36, 255);
    SDL_RenderClear(top_ren);
    for (i = 0; i < 2; i++) {
        int tw = 0, th = 0;
        SDL_Rect to;
        float k;

        if (top_tex[i] == NULL)
            continue;
        SDL_QueryTexture(top_tex[i], NULL, NULL, &tw, &th);
        /* The picture over all of it, the name across the middle. */
        k = i == 0 ? fmaxf((float)ow / (float)tw, (float)oh / (float)th)
                   : (float)ow * 0.7f / (float)tw;
        to.w = (int)((float)tw * k);
        to.h = (int)((float)th * k);
        to.x = (ow - to.w) / 2;
        to.y = (oh - to.h) / 2;
        SDL_RenderCopy(top_ren, top_tex[i], NULL, &to);
    }
    SDL_RenderPresent(top_ren);
    SDL_GL_MakeCurrent(ours, our_gl);
}

static SDL_Texture *top_load(const char *path)
{
    Image im = { 0 };
    SDL_Texture *t = NULL;

    if (path != NULL && path[0] != '\0')
        im = LoadImage(path);
    if (im.data == NULL)
        return NULL;
    ImageFormat(&im, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
    t = SDL_CreateTexture(top_ren, SDL_PIXELFORMAT_RGBA32,
                          SDL_TEXTUREACCESS_STATIC, im.width, im.height);
    if (t != NULL) {
        SDL_UpdateTexture(t, NULL, im.data, im.width * 4);
        SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    }
    UnloadImage(im);
    return t;
}

/* raylib takes every window's comings and goings for its own window's, and
 * SDL's renderer answers its own by drawing, in the middle of raylib's frame. */
static int SDLCALL not_the_tops(void *unused, SDL_Event *ev)
{
    (void)unused;
    return ev->type != SDL_WINDOWEVENT || top == NULL
           || ev->window.windowID != SDL_GetWindowID(top);
}

/* The window onto its screen, and shown there before the picture goes on the
 * other: Weston has a new window on the first screen for a moment, and SDL
 * then minimizes whatever was fullscreen there. */
static void bottom_place(int display)
{
    SDL_Window *w = (SDL_Window *)GetWindowHandle();
    int i;

    SDL_HideWindow(w);
    SDL_SetWindowFullscreen(w, 0);
    SDL_SetWindowPosition(w, SDL_WINDOWPOS_CENTERED_DISPLAY(display),
                          SDL_WINDOWPOS_CENTERED_DISPLAY(display));
    SDL_SetWindowFullscreen(w, SDL_WINDOW_FULLSCREEN_DESKTOP);
    SDL_ShowWindow(w);
    for (i = 0; i < 10; i++) {
        BeginDrawing();
        ClearBackground((Color){ 18, 28, 36, 255 });
        EndDrawing();
        SDL_Delay(10);
    }
}

void hand_begin(void)
{
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    hand_pads("platrevamp-launch");
}

void hand_open(const char *picture, const char *wordmark)
{
    const char *e = getenv("PLATREVAMP_DISPLAYS");
    int world = 0, touch = 0, i, n;

    hand_touch_open(&panel);
    n = SDL_NumJoysticks();
    for (i = 0; i < n && pad == NULL; i++)
        if (SDL_IsGameController(i))
            pad = SDL_GameControllerOpen(i);
    steering = pad != NULL;
    SDL_ShowCursor(SDL_DISABLE);

    n = SDL_GetNumVideoDisplays();
    if (e == NULL || sscanf(e, "%d,%d", &world, &touch) != 2 || world < 0
        || touch < 0 || world >= n || touch >= n || world == touch)
        return;
    ours = SDL_GL_GetCurrentWindow();
    our_gl = SDL_GL_GetCurrentContext();
    bottom_place(touch);
    SDL_SetEventFilter(not_the_tops, NULL);
    top = SDL_CreateWindow("Platinum Revamped picture",
                           SDL_WINDOWPOS_CENTERED_DISPLAY(world),
                           SDL_WINDOWPOS_CENTERED_DISPLAY(world), 0, 0,
                           SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_SHOWN);
    if (top != NULL)
        top_ren = SDL_CreateRenderer(top, -1, SDL_RENDERER_ACCELERATED);
    if (top_ren != NULL) {
        top_tex[0] = top_load(picture);
        top_tex[1] = top_load(wordmark);
    } else {
        fprintf(stderr, "platrevamp-launch: no picture on the other screen: "
                        "%s\n", SDL_GetError());
    }
    SDL_GL_MakeCurrent(ours, our_gl);
    top_draw();
}

void hand_close(void)
{
    SDL_SetEventFilter(NULL, NULL);
    if (pad != NULL)
        SDL_GameControllerClose(pad);
    if (top_ren != NULL)
        SDL_DestroyRenderer(top_ren);
    if (top != NULL)
        SDL_DestroyWindow(top);
    pad = NULL;
    top_ren = NULL;
    top = NULL;
}

void hand_session(int on)
{
    float x, y;

    if (top != NULL) {
        if (on) {
            SDL_HideWindow(top);
            SDL_GL_MakeCurrent(ours, our_gl);
        } else {
            const char *e = getenv("PLATREVAMP_DISPLAYS");
            int world = 0, touch = 1;

            sscanf(e, "%d,%d", &world, &touch);
            bottom_place(touch);
            SDL_ShowWindow(top);
            top_draw();
        }
    }
    if (on)
        return;
    /* Everything pressed in the game waited here as well, and none of it was
     * meant for these buttons. */
    while (hand_touch_next(&panel, &x, &y) != HAND_NONE)
        ;
    SDL_PumpEvents();
    SDL_FlushEvents(SDL_KEYDOWN, SDL_FINGERMOTION);
    settled = 0;
    click_up = key_up = 0;
}

/* ------------------------------------------------------------------ */
/* The D-pad                                                           */
/* ------------------------------------------------------------------ */

float hand_zoom(float w, float h)
{
    float z = fminf((float)GetScreenWidth() / w, (float)GetScreenHeight() / h);

    return z > 1.0f ? z : 1.0f;
}

void hand_mark(Rectangle r, int list)
{
    if (marks_n < MARKS) {
        marks[marks_n].r = r;
        marks[marks_n].list = list;
        marks_n++;
    }
}

static Vector2 middle(Rectangle r)
{
    return (Vector2){ r.x + r.width * 0.5f, r.y + r.height * 0.5f };
}

/* The control the D-pad is on: the nearest, as a page can move its own. */
static int here(void)
{
    int i, best = -1;
    float d, bd = 0;

    for (i = 0; i < marks_n; i++) {
        Vector2 m = middle(marks[i].r);

        d = fabsf(m.x - at.x) + fabsf(m.y - at.y);
        if (best < 0 || d < bd) {
            best = i;
            bd = d;
        }
    }
    return best;
}

/* The nearest control that way. What is beside it counts more than what is
 * off to a side, by edges and not middles: rows here are of any width. */
static int toward(int from, int dx, int dy)
{
    Rectangle a = marks[from].r;
    int i, best = from;
    float bd = 1e9f;

    for (i = 0; i < marks_n; i++) {
        Rectangle b = marks[i].r;
        float along, aside;

        if (i == from)
            continue;
        if (dx != 0) {
            along = dx > 0 ? b.x - (a.x + a.width) : a.x - (b.x + b.width);
            aside = fmaxf(fmaxf(b.y - (a.y + a.height), a.y - (b.y + b.height)), 0);
        } else {
            along = dy > 0 ? b.y - (a.y + a.height) : a.y - (b.y + b.height);
            aside = fmaxf(fmaxf(b.x - (a.x + a.width), a.x - (b.x + b.width)), 0);
        }
        if (along < -2.0f)
            continue;
        along += aside * 3.0f
                 + (dx != 0 ? fabsf(middle(b).y - middle(a).y)
                            : fabsf(middle(b).x - middle(a).x)) * 0.05f;
        if (along < bd) {
            bd = along;
            best = i;
        }
    }
    return best;
}

static Uint32 pad_read(void)
{
    Uint32 m = 0;
    int i;

    if (pad == NULL)
        return 0;
    for (i = 0; i < SDL_CONTROLLER_BUTTON_MAX; i++)
        if (SDL_GameControllerGetButton(pad, (SDL_GameControllerButton)i))
            m |= 1u << i;
    /* The stick is the D-pad here too. */
    if (SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX) < -16000)
        m |= 1u << SDL_CONTROLLER_BUTTON_DPAD_LEFT;
    if (SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX) > 16000)
        m |= 1u << SDL_CONTROLLER_BUTTON_DPAD_RIGHT;
    if (SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY) < -16000)
        m |= 1u << SDL_CONTROLLER_BUTTON_DPAD_UP;
    if (SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY) > 16000)
        m |= 1u << SDL_CONTROLLER_BUTTON_DPAD_DOWN;
    return m;
}

#define BIT(b) (1u << SDL_CONTROLLER_BUTTON_##b)
#define ARROWS (BIT(DPAD_UP) | BIT(DPAD_DOWN) | BIT(DPAD_LEFT) | BIT(DPAD_RIGHT))

void hand_frame(int page, float zoom)
{
    Uint32 now, hit;
    Uint64 t = SDL_GetTicks64();
    float x = 0, y = 0;
    int what, cur;

    if (click_up) {
        post_mouse(SDL_MOUSEBUTTONUP, at.x * zoom, at.y * zoom);
        click_up = 0;
    }
    if (key_up)
        post_key((SDL_Scancode)key_up, 0);

    what = hand_touch_next(&panel, &x, &y);
    if (what != HAND_NONE) {
        steering = 0;
        post_mouse(what == HAND_DOWN ? SDL_MOUSEBUTTONDOWN
                   : what == HAND_UP ? SDL_MOUSEBUTTONUP : SDL_MOUSEMOTION,
                   x * (float)GetScreenWidth(), y * (float)GetScreenHeight());
    }

    if (marks_n > 0 && (page_was[0] != (float)(page + 1) || page_was[1] != zoom
                        || page_was[2] != (float)GetScreenHeight())) {
        page_was[0] = (float)(page + 1);
        page_was[1] = zoom;
        page_was[2] = (float)GetScreenHeight();
        at = middle(marks[0].r);
        if (steering)
            post_mouse(SDL_MOUSEMOTION, at.x * zoom, at.y * zoom);
    }
    cur = here();

    now = pad_read();
    if (!settled) {
        settled = now == 0;
        held = now;
    }
    hit = settled ? now & ~held : 0;
    if (hit & ARROWS)
        repeat_at = t + 400;
    else if (settled && (now & ARROWS) && t >= repeat_at) {
        hit |= now & ARROWS;
        repeat_at = t + 130;
    }
    held = now;

    if ((now & BIT(START)) && (now & BIT(BACK)) && settled) {
        SDL_Event quit = { .type = SDL_QUIT };

        SDL_PushEvent(&quit);
    }
    if (cur >= 0 && (hit & ARROWS)) {
        int dx = (hit & BIT(DPAD_RIGHT) ? 1 : 0) - (hit & BIT(DPAD_LEFT) ? 1 : 0);
        int dy = (hit & BIT(DPAD_DOWN) ? 1 : 0) - (hit & BIT(DPAD_UP) ? 1 : 0);

        if (!steering) {
            steering = 1;       /* the first press shows where it is */
        } else if (dx == 0 && marks[cur].list & (dy < 0 ? 1 : 2)) {
            post_key(dy < 0 ? SDL_SCANCODE_UP : SDL_SCANCODE_DOWN, 1);
        } else {
            cur = toward(cur, dx, dx != 0 ? 0 : dy);
            at = middle(marks[cur].r);
        }
        post_mouse(SDL_MOUSEMOTION, at.x * zoom, at.y * zoom);
    }
    if (cur >= 0 && (hit & (BIT(A) | BIT(B)))) {
        /* Places again, not letters: the A of these is the one on the right. */
        if (hit & BIT(A)) {
            post_key(SDL_SCANCODE_ESCAPE, 1);
        } else if (!steering) {
            steering = 1;
            post_mouse(SDL_MOUSEMOTION, at.x * zoom, at.y * zoom);
        } else if (marks[cur].list) {
            post_key(SDL_SCANCODE_RETURN, 1);
        } else {
            post_mouse(SDL_MOUSEBUTTONDOWN, at.x * zoom, at.y * zoom);
            click_up = 1;
        }
    }
    if (steering && cur >= 0) {
        Rectangle r = marks[cur].r;

        DrawRectangleLinesEx((Rectangle){ r.x - 3, r.y - 3, r.width + 6,
                                          r.height + 6 },
                             2.0f, (Color){ 129, 221, 241, 255 });
    }
    marks_n = 0;
}
