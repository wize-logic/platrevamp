/*
 * screen_fade_funcs.c -- shows a screen's fade: by its brightness, or as one
 * of own_wipe's shapes.
 *
 * Replaces the decompilation's src/screen_fade_funcs.c
 * (engine/own/replaced.txt), whose 42 functions are none of them here.
 * own_wipe.c was written from what they put on a screen, and is checked
 * against it pixel by pixel.
 *
 * A shape is shown with the DS's two clip windows, inside of which is the
 * picture and outside the colour behind every layer, or the other way about.
 * Where rows differ they are rewritten on the way down the screen, which the
 * scene keeps as a row of its own each (own_scene.h).
 */
#include "screen_fade_funcs.h"

#include <nitro.h>
#include <string.h>

#include "constants/colors.h"
#include "constants/graphics.h"

#include "brightness_controller.h"
#include "fade.h"
#include "hardware_window.h"
#include "own_scene.h"
#include "own_wipe.h"
#include "sys_task.h"
#include "system.h"

#define FULL_BRIGHTNESS 16
#define FINE 128 /* brightness is kept in this many parts */

/* What a frame draws at a brightness finer than the register has. */
extern void pc_gpu2d_fade_hint(int engine, int written, int shown);

/* One row's clip windows, as the DS has them. */
struct WindowRow {
    u16 x[HW_WINDOW_MAX];
    u8 inside[HW_WINDOW_MAX];
    u8 outside;
};

static struct Shape {
    /* Handed over between frames: `rows` is what is being shown. */
    struct WindowRow next[HW_LCD_HEIGHT], rows[HW_LCD_HEIGHT];
    BOOL byRow;
    BOOL waiting; /* for the end of the frame, to show `next` */
    /* Its windows are on the screen. They are put there once a fade: a contest
     * takes them off again while it opens, and is meant to stay dark. */
    BOOL placed;
    /* When all the windows' rows are alike, that row and where it goes. When
     * they are not, the top row of the first frame. */
    struct WindowRow box;
    int top, bottom;
} sShapes[DS_SCREEN_MAX];

static BOOL IsBrightness(const struct Fade *fade)
{
    return fade->type == FADE_TYPE_BRIGHTNESS_OUT || fade->type == FADE_TYPE_BRIGHTNESS_IN;
}

/* The types come in pairs, closing and then opening. */
BOOL Fade_Closes(enum FadeType type)
{
    return type % 2 == 0;
}

static enum own_wipe WipeOf(const struct Fade *fade)
{
    return fade->type - FADE_TYPE_DOWNWARD_OUT;
}

/* Some shapes are left on the screen a step longer than they take. */
static BOOL Lingers(enum own_wipe wipe)
{
    switch (wipe) {
    case OWN_WIPE_DOWN_CLOSE:
    case OWN_WIPE_DOWN_OPEN:
    case OWN_WIPE_UP_CLOSE:
    case OWN_WIPE_UP_OPEN:
    case OWN_WIPE_ROWS_IN_CLOSE:
    case OWN_WIPE_ROWS_OUT_OPEN:
    case OWN_WIPE_ROWS_OUT_CLOSE:
    case OWN_WIPE_ROWS_IN_OPEN:
    case OWN_WIPE_STRIPES_CLOSE:
    case OWN_WIPE_STRIPES_OPEN:
    case OWN_WIPE_PROPELLER_CLOSE:
    case OWN_WIPE_PROPELLER_OPEN:
    case OWN_WIPE_SPOKES_CLOSE:
    case OWN_WIPE_SPOKES_OPEN:
    case OWN_WIPE_TUBE_CLOSE:
    case OWN_WIPE_TUBE_OPEN:
        return TRUE;
    default:
        return FALSE;
    }
}

static int LastStep(const struct Fade *fade)
{
    return fade->steps + Lingers(WipeOf(fade));
}

/* ---- on the DS --------------------------------------------------------- */

static void WriteRow(enum DSScreen screen, const struct WindowRow *row)
{
    for (int i = 0; i < HW_WINDOW_MAX; i++) {
        SetHardwareWindowDimensions(row->x[i] >> 8, 0, row->x[i] & 255, HW_LCD_HEIGHT, i, screen);
        SetHardwareWindowMaskInsidePlane(row->inside[i], row->inside[i] >> 5, i, screen);
    }
    SetHardwareWindowMaskOutsidePlane(row->outside, row->outside >> 5, screen);
}

/* After each row, the next one's. The first is written between frames. */
static void NextRow(void *unused)
{
    int row = GX_GetVCount() + 1;

    for (int i = 0; i < DS_SCREEN_MAX; i++) {
        if (sShapes[i].byRow && row < HW_LCD_HEIGHT) {
            WriteRow(i, &sShapes[i].rows[row]);
        }
    }
}

static void SetByRow(enum DSScreen screen, BOOL byRow)
{
    BOOL was = sShapes[DS_SCREEN_MAIN].byRow || sShapes[DS_SCREEN_SUB].byRow;

    sShapes[screen].byRow = byRow;
    if (byRow) {
        SetHBlankCallback(NextRow, NULL);
    } else if (was && !sShapes[DS_SCREEN_MAIN].byRow && !sShapes[DS_SCREEN_SUB].byRow) {
        DisableHBlank();
    }
}

static void SetWindows(enum DSScreen screen, const struct WindowRow *row, int top, int bottom)
{
    for (int i = 0; i < HW_WINDOW_MAX; i++) {
        SetHardwareWindowDimensions(row->x[i] >> 8, top, row->x[i] & 255, bottom, i, screen);
        SetHardwareWindowMaskInsidePlane(row->inside[i], row->inside[i] >> 5, i, screen);
    }
    SetHardwareWindowMaskOutsidePlane(row->outside, row->outside >> 5, screen);
    SetVisibleHardwareWindows(GX_WNDMASK_W0 | GX_WNDMASK_W1, screen);
}

static struct WindowRow RowOf(const struct own_wipe_row *wiped)
{
    u8 shown = OWN_SHOW_ALL | 0x20, hidden = 0x20;
    struct WindowRow row = { .outside = wiped->spans_show ? hidden : shown };

    for (int i = 0; i < HW_WINDOW_MAX; i++) {
        int left = wiped->span[i].left, right = wiped->span[i].right;

        row.inside[i] = wiped->spans_show ? shown : hidden;
        if (left < right) {
            row.x[i] = left << 8 | (right & 255);
        }
        /* The whole width is no window at all on the DS. */
        if (left == 0 && right == HW_LCD_WIDTH) {
            row.outside = row.inside[i];
            row.x[i] = 0;
        }
    }
    return row;
}

/* ---- between frames ------------------------------------------------------ */

static void ShowRows(SysTask *task, void *data)
{
    enum DSScreen screen = (enum DSScreen)data;
    struct Shape *shape = &sShapes[screen];

    /* Unless the fade was stopped meanwhile. */
    if (shape->waiting) {
        memcpy(shape->rows, shape->next, sizeof(shape->rows));
        if (!shape->placed) {
            SetWindows(screen, &shape->box, 0, HW_LCD_HEIGHT);
            shape->placed = TRUE;
        }
        WriteRow(screen, &shape->rows[0]);
        SetByRow(screen, TRUE);
        shape->waiting = FALSE;
    }
    SysTask_Done(task);
}

static void ShowBox(SysTask *task, void *data)
{
    enum DSScreen screen = (enum DSScreen)data;
    struct Shape *shape = &sShapes[screen];

    SetByRow(screen, FALSE);
    SetWindows(screen, &shape->box, shape->top, shape->bottom);
    SysTask_Done(task);
}

static void ShowNormalBrightness(SysTask *task, void *data)
{
    SetScreenMasterBrightness((enum DSScreen)data, BRIGHTNESS_NORMAL);
    SysTask_Done(task);
}

static void AfterFrame(SysTaskFunc func, enum DSScreen screen)
{
    SysTask_ExecuteAfterVBlank(func, (void *)screen, 0);
}

/* ---- a step of each kind ----------------------------------------------------- */

/* The whole screen, one thing or the other. */
static void ShowAll(enum DSScreen screen, BOOL picture)
{
    struct own_wipe_row whole = { picture, { { 0, HW_LCD_WIDTH }, { 0, 0 } } };

    sShapes[screen].box = RowOf(&whole);
    sShapes[screen].top = 0;
    sShapes[screen].bottom = HW_LCD_HEIGHT;
    AfterFrame(ShowBox, screen);
}

static BOOL SameRow(const struct WindowRow *a, const struct WindowRow *b)
{
    return a->x[0] == b->x[0] && a->x[1] == b->x[1] && a->outside == b->outside;
}

static void ShowWipe(const struct Fade *fade)
{
    struct Shape *shape = &sShapes[fade->screen];
    enum own_wipe wipe = WipeOf(fade);

    for (int y = 0; y < HW_LCD_HEIGHT; y++) {
        struct own_wipe_row row = own_wipe_at(wipe, fade->step, fade->steps, y);

        shape->next[y] = RowOf(&row);
    }
    if (!own_wipe_is_box(wipe)) {
        if (fade->step == 0) {
            shape->box = shape->next[0];
        }
        shape->waiting = TRUE;
        AfterFrame(ShowRows, fade->screen);
        return;
    }
    shape->box = shape->next[HW_LCD_HEIGHT / 2];
    shape->top = shape->bottom = HW_LCD_HEIGHT / 2;
    while (shape->top > 0 && SameRow(&shape->next[shape->top - 1], &shape->box)) {
        shape->top--;
    }
    while (shape->bottom < HW_LCD_HEIGHT && SameRow(&shape->next[shape->bottom], &shape->box)) {
        shape->bottom++;
    }
    AfterFrame(ShowBox, fade->screen);
}

static int FullBrightness(const struct Fade *fade)
{
    return fade->color == COLOR_WHITE ? FULL_BRIGHTNESS : -FULL_BRIGHTNESS;
}

static int BrightnessAt(const struct Fade *fade, int step)
{
    int from = Fade_Closes(fade->type) ? 0 : FullBrightness(fade) * FINE, to = Fade_Closes(fade->type) ? FullBrightness(fade) * FINE : 0;

    return step >= fade->steps ? to : from + (to - from) / fade->steps * step;
}

/* ---- a fade --------------------------------------------------------------------- */

void Fade_Begin(struct Fade *fade)
{
    fade->step = 0;
    fade->frame = 0;
    if (IsBrightness(fade)) {
        SetScreenMasterBrightness(fade->screen, BrightnessAt(fade, 0) / FINE);
        return;
    }
    /* Both, whichever is fading. */
    SetScreenBackgroundColor(fade->color);
    sShapes[fade->screen].placed = FALSE;
    ShowWipe(fade);
    if (!Fade_Closes(fade->type)) {
        struct own_wipe_row covered = { FALSE, { { 0, HW_LCD_WIDTH }, { 0, 0 } } };
        struct WindowRow row = RowOf(&covered);

        /* At once: a screen may be shown several times while it is still being
         * set up, before anything waiting for the end of a frame gets a turn. */
        SetWindows(fade->screen, &row, 0, HW_LCD_HEIGHT);
        sShapes[fade->screen].placed = TRUE;
        AfterFrame(ShowNormalBrightness, fade->screen);
    }
}

BOOL Fade_Run(struct Fade *fade)
{
    BOOL steps = fade->frame + 1 >= fade->framesPerStep;

    if (fade->step == LastStep(fade)) {
        return TRUE;
    }
    fade->frame = steps ? 0 : fade->frame + 1;
    fade->step += steps;
    if (IsBrightness(fade)) {
        int now = BrightnessAt(fade, fade->step), next = BrightnessAt(fade, fade->step + 1);

        if (steps) {
            SetScreenMasterBrightness(fade->screen, now / FINE);
        }
        pc_gpu2d_fade_hint(fade->screen, now, now + (next - now) * fade->frame / fade->framesPerStep);
    } else if (steps && fade->step == LastStep(fade)) {
        ShowAll(fade->screen, !Fade_Closes(fade->type));
    } else if (steps) {
        ShowWipe(fade);
    }
    return FALSE;
}

void Fade_Cover(enum DSScreen screen, u16 color)
{
    SetScreenBackdrop(screen, color);
    ShowAll(screen, FALSE);
}

void Fade_Stop(const struct Fade *fade)
{
    sShapes[fade->screen].waiting = FALSE;
    SetByRow(fade->screen, FALSE);
}

void Fade_End(const struct Fade *fade)
{
    if (IsBrightness(fade)) {
        return;
    }
    Fade_Stop(fade);
    ResetVisibleHardwareWindows(fade->screen);
    if (Fade_Closes(fade->type)) {
        SetScreenColorBrightness(fade->screen, fade->color);
    }
}
