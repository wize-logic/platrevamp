#include "own_canvas.h"

#include <stdio.h>
#include <string.h>

static int failures;

/* The canvas as rows of digits, with a space between rows. */
static void holds(const char *what, const struct own_canvas *c, const char *want)
{
    char got[512];
    int n = 0;

    for (int y = 0; y < c->height; y++) {
        for (int x = 0; x < c->width; x++) {
            n += snprintf(&got[n], sizeof got - n, "%x", own_canvas_get(c, x, y));
        }
        got[n++] = ' ';
    }
    got[n - 1] = 0;
    if (strcmp(got, want) != 0) {
        printf("  FAIL %s\n       wanted %s\n       got    %s\n", what, want, got);
        failures++;
    }
}

#define CHECK(x) \
    do { \
        if (!(x)) { \
            printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); \
            failures++; \
        } \
    } while (0)

static void test_places(void)
{
    uint8_t shallow[4 * 32] = { 0 }, deep[4 * 64] = { 0 };
    struct own_canvas a = { shallow, 16, 16, 2, false }, b = { deep, 16, 16, 2, true };

    /* The second tile across, second row, third pixel. */
    own_canvas_put(&a, 10, 1, 7);
    CHECK(shallow[32 + 4 + 1] == 0x07);
    own_canvas_put(&a, 11, 1, 0x1F);
    CHECK(shallow[32 + 4 + 1] == 0xF7);
    CHECK(own_canvas_get(&a, 10, 1) == 7 && own_canvas_get(&a, 11, 1) == 15);
    own_canvas_put(&b, 10, 9, 200);
    CHECK(deep[3 * 64 + 8 + 2] == 200 && own_canvas_get(&b, 10, 9) == 200);
}

static void test_drawing(bool deep)
{
    uint8_t pixels[64] = { 0 }, others[64] = { 0 };
    struct own_canvas c = { pixels, 5, 4, 1, deep }, from = { others, 3, 2, 1, deep };

    own_canvas_fill(&c, 1, 1, 2, 2, 3);
    holds("a rectangle", &c, "00000 03300 03300 00000");
    own_canvas_fill(&c, 4, 3, 100, 100, 4);
    own_canvas_fill(&c, -5, -5, 6, 6, 5);
    holds("cut off at the edges", &c, "50000 03300 03300 00004");

    for (int i = 0; i < 6; i++) {
        own_canvas_put(&from, i % 3, i / 3, i);
    }
    own_canvas_copy(&c, 2, 0, &from, 0, 0, 3, 2, OWN_NO_CLEAR);
    holds("a copy", &c, "50012 03345 03300 00004");
    own_canvas_copy(&c, 0, 2, &from, 0, 0, 3, 2, 0);
    holds("a copy without colour 0", &c, "50012 03345 01200 34504");
    own_canvas_copy(&c, 3, 3, &from, 2, 1, 9, 9, 0);
    holds("a copy past both edges", &c, "50012 03345 01200 34554");

    own_canvas_scroll(&c, 1, 9);
    holds("moved down", &c, "99999 50012 03345 01200");
    own_canvas_scroll(&c, -2, 8);
    holds("moved up", &c, "03345 01200 88888 88888");
    own_canvas_scroll(&c, 100, 7);
    holds("moved right out", &c, "77777 77777 77777 77777");
}

int main(void)
{
    test_places();
    test_drawing(false);
    test_drawing(true);
    printf("own_canvas: %s\n", failures ? "FAILED" : "all checks passed");
    return failures != 0;
}
