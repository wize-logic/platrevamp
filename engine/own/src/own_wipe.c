#include "own_wipe.h"

#include <math.h>
#include <stdint.h>

#define WIDTH OWN_WIPE_WIDTH
#define HEIGHT OWN_WIPE_HEIGHT
#define MID_X (WIDTH / 2)
#define MID_Y (HEIGHT / 2)
#define EDGE (WIDTH - 1) /* as far right as a moving edge goes */

#define PI 3.14159265358979323846

struct clock {
    int step, steps;
};

/* Whole rows, from `from` at step 0 to `to` at the last: the distance gone is
 * rounded down, whichever way it goes. */
static int row_at(struct clock t, int from, int to)
{
    return from + (to - from) * t.step / t.steps;
}

/* The same for everything else, in steps of so many FINEths of a pixel. What
 * they leave over is caught up at the end. */
#define FINE 128

static int at(struct clock t, int from, int to)
{
    int gone = (to - from) * FINE / t.steps * t.step, whole;

    if (t.step == t.steps) {
        return to;
    }
    whole = from * FINE + gone;
    return (whole - (whole < 0 ? FINE - 1 : 0)) / FINE;
}

/* Angles are in 65536ths of a turn. */
#define DEGREES(d) ((d) * 65536 / 360)
#define UPRIGHT (DEGREES(90) - 1)

static int angle_at(struct clock t, int to)
{
    return to * t.step / t.steps;
}

/* ---- rows ------------------------------------------------------------- */

static struct own_wipe_row row_of(bool spans_show, int left, int right)
{
    return (struct own_wipe_row) { spans_show, { { left, right }, { 0, 0 } } };
}

static struct own_wipe_row rows_of(bool spans_show, int left0, int right0, int left1, int right1)
{
    return (struct own_wipe_row) { spans_show, { { left0, right0 }, { left1, right1 } } };
}

static struct own_wipe_row all(bool shown)
{
    return row_of(shown, 0, WIDTH);
}

/* The other way about. */
static struct own_wipe_row flipped(struct own_wipe_row row)
{
    row.spans_show = !row.spans_show;
    return row;
}

static int clamp(int x, int low, int high)
{
    return x < low ? low : x > high ? high : x;
}

/* ---- shapes that need working out ---------------------------------------- */

static struct own_wipe_row circle(int radius, int middle_y, int y)
{
    int down = y - middle_y, square = radius * radius - down * down;
    int half = square > 0 ? (int)sqrt(square) : 0;

    return row_of(true, clamp(MID_X - half, 0, EDGE), clamp(MID_X + half, 0, EDGE));
}

/* Angles are good to a 4096th of a turn, and sines and slopes to a 4096th,
 * which is what the shapes were drawn with. */
#define ONE 4096

static int sine(int angle)
{
    return (int)(sin(angle / 16 * 2 * PI / 4096) * ONE + 0.5);
}

static int cosine(int angle)
{
    return (int)(cos(angle / 16 * 2 * PI / 4096) * ONE + 0.5);
}

/* Going `down` that many rows along a line leaning `angle` from upright, how
 * far across it gets, in whole pixels. */
static int across(int down, int angle)
{
    int slope;

    if (cosine(angle) == 0) {
        return WIDTH;
    }
    slope = (int)((double)sine(angle) * ONE / cosine(angle) + 0.5);
    return down > 0 ? clamp((int)((int64_t)slope * down / ONE), 0, WIDTH) : 0;
}

static struct own_wipe_row cone(int angle, int y)
{
    int half = across(y, angle);

    return row_of(true, clamp(MID_X - half, 0, EDGE), clamp(MID_X + half, 0, EDGE));
}

/* Doors hung on the sides of the screen. Their top and bottom edges lean a
 * degree for each ten and a half pixels of doorway, for being further off. */
static struct own_wipe_row doors(int still_open, int y)
{
    int doorway = MID_X * sine(still_open) / ONE;
    int lean = DEGREES(90 - 1 - doorway * 2 / 21);
    int from_end = y < MID_Y ? y : HEIGHT - 1 - y, rows = 0;

    /* The original left a gap in the first and last row of shut doors. */
    if (doorway == 0) {
        return row_of(true, 0, 0);
    }
    while (across(rows + 1, lean) <= MID_X) {
        rows++;
    }
    rows -= 1 + from_end;
    if (rows > 0 && across(rows, lean) > doorway) {
        doorway = across(rows, lean);
    }
    return row_of(true, MID_X - doorway, clamp(MID_X + doorway, 0, EDGE));
}

/* The colour starts straight up and straight down, and turns clockwise. */
static struct own_wipe_row propeller(int angle, int y)
{
    int up = MID_Y - y;

    if (angle < UPRIGHT) {
        return up > 0 ? row_of(false, MID_X, clamp(MID_X + across(up, angle), MID_X, EDGE))
                      : row_of(false, clamp(MID_X - across(1 - up, angle), 1, MID_X), MID_X);
    }
    angle = 2 * UPRIGHT - angle;
    return up > 0 ? rows_of(false, 0, clamp(MID_X - across(up - 1, angle), 1, MID_X), MID_X, EDGE)
                  : rows_of(false, 0, MID_X, clamp(MID_X + across(-up, angle), MID_X, EDGE), EDGE);
}

/* What is left between four wedges, up, down, left and right. */
static struct own_wipe_row spokes(int angle, int y)
{
    int away = y < MID_Y ? MID_Y - y : y - MID_Y + 1;
    int near = clamp(across(away, angle), 0, MID_X - 1);
    int far = clamp(across(away, UPRIGHT - angle), 0, MID_X - 1);

    if (near == 0) {
        return row_of(true, MID_X - far, MID_X + far);
    }
    return rows_of(true, MID_X - far, MID_X - near, MID_X + near, MID_X + far);
}

static struct own_wipe_row columns(struct clock t, bool closing)
{
    return closing ? row_of(true, at(t, 0, MID_X), at(t, EDGE, MID_X))
                   : row_of(true, at(t, MID_X, 0), at(t, MID_X, EDGE));
}

/* The picture flattens to a line, and the line shrinks to a point: the line is
 * just under seven tenths of it. */
#define LINE_TOP (MID_Y - 2)
#define LINE_BOTTOM (MID_Y + 2)

static struct own_wipe_row line(struct clock t, bool closing, int y)
{
    int top = closing ? at(t, LINE_TOP, MID_Y) : at(t, MID_Y, LINE_TOP);
    int bottom = closing ? at(t, LINE_BOTTOM, MID_Y) : at(t, MID_Y, LINE_BOTTOM);

    return y >= top && y < bottom ? columns(t, closing) : all(false);
}

static struct own_wipe_row tube(bool closing, struct clock t, int y)
{
    int shrinking = (t.steps * 7 - 1) / 10, flattening = t.steps - shrinking;

    if (closing) {
        struct clock flat = { t.step, flattening };

        if (t.step > flattening) {
            return line((struct clock) { t.step - flattening - 1, shrinking }, true, y);
        }
        return all(y >= row_at(flat, 0, LINE_TOP) && y < row_at(flat, HEIGHT, LINE_BOTTOM));
    } else {
        struct clock flat = { t.step - shrinking, flattening };

        if (t.step <= shrinking) {
            return line((struct clock) { t.step, shrinking }, false, y);
        }
        if (y >= LINE_TOP && y < LINE_BOTTOM) {
            return row_of(true, 0, EDGE);
        }
        return all(y >= row_at(flat, LINE_TOP, 0) && y < row_at(flat, LINE_BOTTOM, HEIGHT));
    }
}

/* ---- all of them --------------------------------------------------------- */

#define BLOCK (HEIGHT / 4)
#define STRIPE (HEIGHT / 3)

bool own_wipe_is_box(enum own_wipe wipe)
{
    switch (wipe) {
    case OWN_WIPE_LEFT_CLOSE:
    case OWN_WIPE_RIGHT_OPEN:
    case OWN_WIPE_COLUMNS_IN_CLOSE:
    case OWN_WIPE_COLUMNS_OUT_OPEN:
    case OWN_WIPE_COLUMNS_OUT_CLOSE:
    case OWN_WIPE_COLUMNS_IN_OPEN:
    case OWN_WIPE_BOX_IN_CLOSE:
    case OWN_WIPE_BOX_OUT_OPEN:
    case OWN_WIPE_BOX_OUT_CLOSE:
    case OWN_WIPE_BOX_IN_OPEN:
    case OWN_WIPE_RIGHT_CLOSE:
    case OWN_WIPE_LEFT_OPEN:
        return true;
    default:
        return false;
    }
}

static struct own_wipe_row box(struct clock t, bool closing, int y)
{
    int top = closing ? at(t, 0, MID_Y) : at(t, MID_Y, 0);
    int bottom = closing ? at(t, HEIGHT, MID_Y) : at(t, MID_Y, HEIGHT);

    return y >= top && y < bottom ? columns(t, closing) : all(false);
}

struct own_wipe_row own_wipe_at(enum own_wipe wipe, int step, int steps, int y)
{
    struct clock t = { step, steps };

    switch (wipe) {
    case OWN_WIPE_DOWN_CLOSE:
        return all(y >= row_at(t, 0, HEIGHT));
    case OWN_WIPE_DOWN_OPEN:
        return all(y < row_at(t, 0, HEIGHT));
    case OWN_WIPE_UP_CLOSE:
        return all(y < row_at(t, HEIGHT, 0));
    case OWN_WIPE_UP_OPEN:
        return all(y >= row_at(t, HEIGHT, 0));
    case OWN_WIPE_LEFT_CLOSE:
        return row_of(true, 0, at(t, EDGE, 0));
    case OWN_WIPE_RIGHT_OPEN:
        return row_of(true, 0, at(t, 0, EDGE));
    case OWN_WIPE_RIGHT_CLOSE:
        return row_of(false, 0, at(t, 0, EDGE));
    case OWN_WIPE_LEFT_OPEN:
        return row_of(false, 0, at(t, EDGE, 0));
    case OWN_WIPE_ROWS_IN_CLOSE:
        return all(y >= row_at(t, 0, MID_Y) && y < row_at(t, HEIGHT, MID_Y));
    case OWN_WIPE_ROWS_IN_OPEN:
        return all(y < row_at(t, 0, MID_Y) || y >= row_at(t, HEIGHT, MID_Y));
    case OWN_WIPE_ROWS_OUT_CLOSE:
        return all(y < row_at(t, MID_Y, 0) || y >= row_at(t, MID_Y, HEIGHT));
    case OWN_WIPE_ROWS_OUT_OPEN:
        return all(y >= row_at(t, MID_Y, 0) && y < row_at(t, MID_Y, HEIGHT));
    case OWN_WIPE_COLUMNS_IN_CLOSE:
        return columns(t, true);
    case OWN_WIPE_COLUMNS_IN_OPEN:
        return flipped(columns(t, true));
    case OWN_WIPE_COLUMNS_OUT_OPEN:
        return columns(t, false);
    case OWN_WIPE_COLUMNS_OUT_CLOSE:
        return flipped(columns(t, false));
    case OWN_WIPE_BOX_IN_CLOSE:
        return box(t, true, y);
    case OWN_WIPE_BOX_IN_OPEN:
        return flipped(box(t, true, y));
    case OWN_WIPE_BOX_OUT_OPEN:
        return box(t, false, y);
    case OWN_WIPE_BOX_OUT_CLOSE:
        return flipped(box(t, false, y));
    case OWN_WIPE_CIRCLE_CLOSE:
        return circle(at(t, WIDTH, 0), MID_Y, y);
    case OWN_WIPE_CIRCLE_OPEN:
        return circle(at(t, 0, WIDTH), MID_Y, y);
    case OWN_WIPE_LOW_CIRCLE_CLOSE:
        return circle(at(t, 2 * WIDTH, 0), HEIGHT + MID_Y, y);
    case OWN_WIPE_LOW_CIRCLE_OPEN:
        return circle(at(t, 0, 2 * WIDTH), HEIGHT + MID_Y, y);
    case OWN_WIPE_HIGH_CIRCLE_CLOSE:
        return circle(at(t, 2 * WIDTH, 0), -80, y);
    case OWN_WIPE_HIGH_CIRCLE_OPEN:
        return circle(at(t, 0, 2 * WIDTH), -80, y);
    case OWN_WIPE_CONE_CLOSE:
        return cone(angle_at((struct clock) { steps - step, steps }, UPRIGHT), y);
    case OWN_WIPE_CONE_OPEN:
        return cone(angle_at(t, UPRIGHT), y);
    case OWN_WIPE_DOORS_CLOSE:
        return doors(UPRIGHT - angle_at(t, UPRIGHT), y);
    case OWN_WIPE_DOORS_OPEN:
        return doors(angle_at(t, UPRIGHT), y);
    case OWN_WIPE_BLOCKS_CLOSE:
        return y / BLOCK % 2 == 0 ? row_of(true, 0, at(t, EDGE, 0)) : row_of(true, at(t, 0, EDGE), EDGE);
    case OWN_WIPE_BLOCKS_OPEN:
        return y / BLOCK % 2 == 0 ? row_of(true, at(t, EDGE, 0), EDGE) : row_of(true, 0, at(t, 0, EDGE));
    case OWN_WIPE_STRIPES_CLOSE:
        return all(y % STRIPE >= row_at(t, 0, STRIPE));
    case OWN_WIPE_STRIPES_OPEN:
        return all(y % STRIPE >= row_at(t, STRIPE, 0));
    case OWN_WIPE_PROPELLER_CLOSE:
        return propeller(angle_at(t, DEGREES(179)), y);
    case OWN_WIPE_PROPELLER_OPEN:
        return flipped(propeller(angle_at(t, DEGREES(179)), y));
    case OWN_WIPE_SPOKES_CLOSE:
        return spokes(angle_at(t, DEGREES(45) - 1), y);
    case OWN_WIPE_SPOKES_OPEN:
        return flipped(spokes(angle_at(t, DEGREES(45) - 1), y));
    case OWN_WIPE_TUBE_CLOSE:
        return tube(true, t, y);
    case OWN_WIPE_TUBE_OPEN:
        return tube(false, t, y);
    case OWN_WIPES:
        break;
    }
    return all(true);
}

bool own_wipe_shows(const struct own_wipe_row *row, int x)
{
    for (int i = 0; i < 2; i++) {
        if (x >= row->span[i].left && x < row->span[i].right) {
            return row->spans_show;
        }
    }
    return !row->spans_show;
}
