/*
 * The shapes a screen closes and opens with: every one at both its ends, and
 * the numbers a few of them had on the game's own screen part-way.
 */
#include "own_wipe.h"

#include <stdio.h>

static int failed;

static void check(bool ok, const char *what, int wipe, int step)
{
    if (!ok) {
        printf("own_wipe_test: FAIL %s: wipe %d, step %d\n", what, wipe, step);
        failed = 1;
    }
}

static int shown(enum own_wipe wipe, int step, int steps)
{
    int count = 0;

    for (int y = 0; y < OWN_WIPE_HEIGHT; y++) {
        struct own_wipe_row row = own_wipe_at(wipe, step, steps, y);

        for (int x = 0; x < OWN_WIPE_WIDTH; x++)
            count += own_wipe_shows(&row, x);
    }
    return count;
}

/* The first and one past the last pixel of the picture in a row. */
static void check_row(enum own_wipe wipe, int step, int y, int left, int right)
{
    struct own_wipe_row row = own_wipe_at(wipe, step, 7, y);
    int first = 0, last = OWN_WIPE_WIDTH;

    while (first < OWN_WIPE_WIDTH && !own_wipe_shows(&row, first))
        first++;
    while (last > first && !own_wipe_shows(&row, last - 1))
        last--;
    if (first == last)
        first = last = 0;
    check(first == left && last == right, "a row is not where it was", wipe, step);
}

int main(void)
{
    const int all = OWN_WIPE_WIDTH * OWN_WIPE_HEIGHT;

    for (int w = 0; w < OWN_WIPES; w++) {
        bool closes = w % 2 == 0;

        for (int steps = 2; steps <= 16; steps++) {
            int before = shown(w, 0, steps);

            /* Edges stop at the last column, so an end may be out by one. */
            check(closes ? before > all * 98 / 100 : before < all * 2 / 100, "starts as it should", w, 0);
            for (int step = 1; step < steps; step++) {
                int now = shown(w, step, steps);

                check(closes ? now <= before : now >= before, "goes one way only", w, step);
                before = now;
            }
        }
    }

    check_row(OWN_WIPE_DOWN_CLOSE, 1, 26, 0, 0);
    check_row(OWN_WIPE_DOWN_CLOSE, 1, 27, 0, 256);
    check_row(OWN_WIPE_UP_OPEN, 1, 164, 0, 0);
    check_row(OWN_WIPE_UP_OPEN, 1, 165, 0, 256);
    check_row(OWN_WIPE_COLUMNS_IN_CLOSE, 3, 0, 54, 200);
    check_row(OWN_WIPE_CIRCLE_CLOSE, 5, 96, 55, 201);
    check_row(OWN_WIPE_CIRCLE_CLOSE, 5, 95, 56, 200);
    check_row(OWN_WIPE_CIRCLE_CLOSE, 5, 3, 0, 0);
    check_row(OWN_WIPE_CONE_CLOSE, 3, 48, 68, 188);
    check_row(OWN_WIPE_BOX_IN_CLOSE, 1, 12, 0, 0);
    check_row(OWN_WIPE_BOX_IN_CLOSE, 1, 13, 18, 236);
    check_row(OWN_WIPE_DOORS_CLOSE, 5, 96, 73, 183);
    check_row(OWN_WIPE_DOORS_CLOSE, 5, 1, 25, 231);
    check_row(OWN_WIPE_DOORS_CLOSE, 5, 190, 25, 231);
    for (int y = 0; y < 192; y++) {
        struct own_wipe_row shut = own_wipe_at(OWN_WIPE_DOORS_CLOSE, 6, 6, y);

        check(shut.span[0].left == shut.span[0].right, "leaves no gap when shut", OWN_WIPE_DOORS_CLOSE, y);
    }
    check_row(OWN_WIPE_STRIPES_CLOSE, 1, 64 + 8, 0, 0);
    check_row(OWN_WIPE_STRIPES_CLOSE, 1, 64 + 9, 0, 256);
    check_row(OWN_WIPE_TUBE_CLOSE, 5, 94, 32, 223);
    check_row(OWN_WIPE_TUBE_CLOSE, 5, 93, 0, 0);
    check_row(OWN_WIPE_PROPELLER_OPEN, 1, 24, 128, 162);
    check_row(OWN_WIPE_SPOKES_CLOSE, 3, 60, 26, 230);

    if (!failed)
        printf("own_wipe: all checks passed\n");
    return failed;
}
