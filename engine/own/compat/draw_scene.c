/*
 * draw_scene.c -- puts the game's scene on the screen.
 *
 * Every screen with nothing on it that the scene cannot say (ds_screen_unsaid)
 * is drawn here. The DS renderer draws the others, and all of them with
 * PC_OWN_2D=0.
 */
#include <nitro.h>
#include <stdlib.h>
#include <string.h>

#include "ds_screen.h"
#include "game_scene.h"
#include "own_render.h"
#include "pc_gpu2d.h"
#include "pc_workers.h"

#define WIDTH OWN_CLASSIC_WIDTH
#define HEIGHT OWN_CLASSIC_HEIGHT
#define ROWS_AT_ONCE 8

struct job {
    struct own_screen screen;
    u32 *out;
    struct own_behind *behind; /* or NULL */
    u32 *under[2];
    u8 *state;
    int nextRow;
};

/* The window's sharp 3D is laid over ours by the DS's blending, so it is told
 * what is under the 3D view in the DS's words. */
static u32 PackPixel(own_color c, u32 from)
{
    return from << 24 | (c >> 2 & 63) << 16 | (c >> 10 & 63) << 8 | (c >> 18 & 63);
}

static void TellBehind(const struct job *job, int first, int last)
{
    for (int i = first * WIDTH; i < last * WIDTH; i++) {
        const struct own_behind *b = &job->behind[i];

        job->under[0][i] = PackPixel(b->color[0], b->from[0]);
        job->under[1][i] = PackPixel(b->color[1], b->from[1]);
        job->state[i] = b->on_top | b->blends << 1;
    }
}

static void DrawRows(void *context, int slice, int slices)
{
    struct job *job = context;

    for (;;) {
        int first = __atomic_fetch_add(&job->nextRow, ROWS_AT_ONCE, __ATOMIC_RELAXED), last = first + ROWS_AT_ONCE;

        if (first >= HEIGHT) {
            return;
        }
        own_render_rows_behind(&job->screen, first, last, job->out, 0, job->behind);
        if (job->behind != NULL) {
            TellBehind(job, first, last);
        }
        for (int i = first * WIDTH; i < last * WIDTH; i++) {
            job->out[i] &= 0xFFFFFF;
        }
    }
}

static BOOL Draw(int id, int brightness, u32 *out)
{
    static struct job job;
    static struct own_behind *behind;
    const struct own_screen *scene;

    if (ds_screen_unsaid(id) != NULL || (scene = game_scene_ready(id)) == NULL) {
        return FALSE;
    }
    job = (struct job) { .screen = *scene, .out = out };
    job.screen.brightness = brightness;
    if (id == OWN_SCREEN_MAIN && pc_gpu2d_hd3d_open(&job.under[0], &job.under[1], &job.state)) {
        const struct own_layer *view = &scene->layers[0];

        if (view->kind == OWN_LAYER_PICTURE && (scene->shows & OWN_SHOW_LAYER0)) {
            if (behind == NULL && (behind = malloc(WIDTH * HEIGHT * sizeof(*behind))) == NULL) {
                return FALSE;
            }
            job.behind = behind;
        } else {
            memset(job.state, 0, WIDTH * HEIGHT);
        }
    }
    pc_workers_run_n(DrawRows, &job, pc_workers_slices());
    return TRUE;
}

void draw_scene_install(void)
{
    const char *wanted = getenv("PC_OWN_2D");

    if (wanted == NULL || atoi(wanted) != 0) {
        pc_gpu2d_set_drawer(Draw);
    }
}
