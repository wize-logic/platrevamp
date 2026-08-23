/* view_ui_test.c — the UI layer's arithmetic: canvases, placement, the chat
 * box's geometry, wrapping and the compose line.
 *
 * The layer draws over the whole window (or one screen of it — the player
 * flips with F10), so a rectangle here decides what a click means. Held as
 * properties over a range of window shapes for the same reason
 * view_geom_test.c is: the interesting failure is "some size breaks this".
 *
 * SDL-free by construction, like everything the -m32 suite holds. */

#include <stdio.h>
#include <string.h>

#include "hud_channel.h"
#include "view_ui.h"

static int failures;

#define CHECK(cond, msg)                                                        \
    do {                                                                        \
        if (cond) {                                                             \
            printf("  ok   %s\n", msg);                                         \
        } else {                                                                \
            printf("  FAIL %s\n", msg);                                         \
            failures++;                                                         \
        }                                                                       \
    } while (0)

static int rect_inside(const struct platrevamp_rect *in,
                       const struct platrevamp_rect *out)
{
    return in->x >= out->x && in->y >= out->y &&
           in->x + in->w <= out->x + out->w &&
           in->y + in->h <= out->y + out->h;
}

static void test_canvas(void)
{
    struct platrevamp_rect top = { 0, 0, 1400, 1080 };
    struct platrevamp_rect bottom = { 1400, 700, 520, 380 };
    struct platrevamp_rect none = { 0, 0, 0, 0 };
    struct platrevamp_rect r;

    r = view_ui_canvas(VIEW_UI_CANVAS_BOTH, 1920, 1080, &top, &bottom);
    CHECK(r.x == 0 && r.y == 0 && r.w == 1920 && r.h == 1080,
          "both screens is the whole window");
    r = view_ui_canvas(VIEW_UI_CANVAS_TOP, 1920, 1080, &top, &bottom);
    CHECK(r.x == top.x && r.w == top.w && r.h == top.h,
          "the top canvas is the world's rect");
    r = view_ui_canvas(VIEW_UI_CANVAS_BOTTOM, 1920, 1080, &top, &bottom);
    CHECK(r.x == bottom.x && r.y == bottom.y && r.w == bottom.w,
          "the bottom canvas is the second screen's rect");
    r = view_ui_canvas(VIEW_UI_CANVAS_BOTTOM, 1920, 1080, &top, &none);
    CHECK(r.x == 0 && r.y == 0 && r.w == 1920 && r.h == 1080,
          "a screen nothing was presented on falls back to the window");
}

static void test_place(void)
{
    struct platrevamp_rect c = { 100, 50, 800, 600 };
    struct platrevamp_rect r;

    r = view_ui_place(&c, VIEW_UI_BOTTOM_LEFT, 10, 300, 200);
    CHECK(r.x == 110 && r.y == 50 + 600 - 10 - 200 && r.w == 300 && r.h == 200,
          "bottom-left hangs from the canvas corner, not the window's");
    r = view_ui_place(&c, VIEW_UI_TOP_RIGHT, 10, 300, 200);
    CHECK(r.x == 100 + 800 - 10 - 300 && r.y == 60,
          "top-right the same");
    r = view_ui_place(&c, VIEW_UI_BOTTOM_LEFT, 10, 5000, 5000);
    CHECK(rect_inside(&r, &c),
          "an element wider than the canvas is clamped into it");
}

static void test_chat_place(void)
{
    static const int sizes[][2] = {
        { 856, 480 }, { 1280, 720 }, { 1920, 1080 }, { 2560, 1440 },
        { 3840, 1080 }, { 640, 480 }, { 320, 200 }, { 64, 64 },
    };
    int i, ok_inside = 1, ok_rows = 1, ok_split = 1;

    for (i = 0; i < (int)(sizeof sizes / sizeof sizes[0]); i++) {
        struct platrevamp_rect c = { 0, 0, sizes[i][0], sizes[i][1] };
        struct view_ui_chat_layout L;

        view_ui_chat_place(&c, &L);
        if (!rect_inside(&L.box, &c) || !rect_inside(&L.log, &L.box) ||
            !rect_inside(&L.input, &L.box))
            ok_inside = 0;
        if (L.rows < 1 || L.rows > 14 || L.log.h != L.rows * L.line_h)
            ok_rows = 0;
        if (L.log.y + L.log.h > L.input.y)
            ok_split = 0;
    }
    CHECK(ok_inside, "box in canvas, log and input in box, at every size");
    CHECK(ok_rows, "the log is whole rows, two to fourteen of them");
    CHECK(ok_split, "the log ends before the compose row begins");

    {
        /* The second-screen band: short, offset, and still readable. */
        struct platrevamp_rect band = { 1300, 800, 620, 280 };
        struct view_ui_chat_layout L;

        view_ui_chat_place(&band, &L);
        CHECK(rect_inside(&L.box, &band),
              "a band canvas keeps the box inside the band");
        CHECK(L.rows >= 4,
              "a band tall enough for four rows gets at least four");
    }
}

static void test_chat_hit(void)
{
    struct platrevamp_rect c = { 0, 0, 1920, 1080 };
    struct view_ui_chat_layout L;

    view_ui_chat_place(&c, &L);
    CHECK(view_ui_chat_hit(&L, L.input.x + L.input.w / 2,
                           L.input.y + L.input.h / 2) ==
              VIEW_UI_CHAT_HIT_INPUT,
          "the middle of the compose row is the compose row");
    CHECK(view_ui_chat_hit(&L, L.log.x + 4, L.log.y + 4) ==
              VIEW_UI_CHAT_HIT_LOG,
          "the log is the log");
    CHECK(view_ui_chat_hit(&L, L.box.x + L.box.w + 40, L.box.y) ==
              VIEW_UI_CHAT_HIT_NONE,
          "beside the box is nobody's");
}

/* Six pixels a character: a fake face the wrap can be held against. */
static int measure6(void *ctx, const char *s, int len)
{
    (void)ctx;
    (void)s;
    return len * 6;
}

static void test_wrap(void)
{
    char rows[8][VIEW_UI_ROW_LEN];
    uint32_t tags[8];
    int n;

    n = view_ui_wrap(measure6, NULL, 60, 7u, "one two three four five",
                     rows, tags, 0, 8);
    CHECK(n == 3 && strcmp(rows[0], "one two") == 0 &&
          strcmp(rows[1], "three four") == 0 &&
          strcmp(rows[2], "five") == 0,
          "a line breaks at the last space that fits");
    CHECK(tags[0] == 7u && tags[n - 1] == 7u,
          "every row keeps its line's tag");

    n = view_ui_wrap(measure6, NULL, 60, 0u, "incomprehensibilities ok",
                     rows, tags, 0, 8);
    CHECK(n == 3 && strlen(rows[0]) == 10 &&
          strcmp(rows[2], "s ok") == 0,
          "a word wider than the box is cut at the width, not lost");

    n = view_ui_wrap(measure6, NULL, 60, 0u, "   ", rows, tags, 0, 8);
    CHECK(n == 0, "spaces alone make no rows");
}

static void test_input_line(void)
{
    char line[160];

    CHECK(view_ui_chat_input_line(1, "hello", line, sizeof line) == 1 &&
              strcmp(line, "hello_") == 0,
          "the compose line echoes the typed text with a caret");
    CHECK(view_ui_chat_input_line(1, "", line, sizeof line) == 1 &&
              strcmp(line, "_") == 0,
          "an empty compose is the caret alone");
    CHECK(view_ui_chat_input_line(0, "stale", line, sizeof line) == 0 &&
              strcmp(line, "Enter to chat") == 0,
          "not composing is the standing hint, whatever the buffer holds");
}

static void test_fade(void)
{
    int started = 0;
    int a;

    a = view_ui_fade(0, 208, 12, &started);
    CHECK(a == 208 && started == 1, "the first step lands, not ramps");
    a = view_ui_fade(a, 88, 12, &started);
    CHECK(a == 196, "after that it walks by the step");
    a = view_ui_fade(90, 88, 12, &started);
    CHECK(a == 88, "and never overshoots");
}

static void test_text_px(void)
{
    CHECK(view_ui_text_px(1080) == 16 && view_ui_text_px(200) == 12 &&
              view_ui_text_px(4320) == 20,
          "type is 16px at 1080, floored at 12 and capped at 20");
}

static void test_chat_colour(void)
{
    CHECK(view_ui_chat_colour(PLATREVAMP_HUD_CHAT_NOTICE) == 0xFFD040u &&
              view_ui_chat_colour(PLATREVAMP_HUD_CHAT_WHISPER) == 0xF080F0u &&
              view_ui_chat_colour(PLATREVAMP_HUD_CHAT_NORMAL) == 0xF0F0F0u,
          "the chat palette answers by wire type");
}

int view_ui_tests_run(void)
{
    printf("view ui\n");
    test_canvas();
    test_place();
    test_chat_place();
    test_chat_hit();
    test_wrap();
    test_input_line();
    test_fade();
    test_text_px();
    test_chat_colour();
    return failures;
}
