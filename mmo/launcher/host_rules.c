/* host_rules.c -- the defaults a desktop machine earns, as arithmetic.
 *
 * Every rule stands on a measurement from the 2026-09-15 frame-time session
 * (internal note of that name), all of it taken on ONE machine: a Ryzen 9
 * 3900X with a GTX 1050 Ti, a 1360x768 window, Windows. That machine is not
 * the audience -- the audience is laptops -- so what is read out of it here is
 * never "this number is right everywhere", only the ORDER of the costs, which
 * is a property of the renderer rather than of the card:
 *
 *   - The sun's shadow costs more than per-pixel lighting and the map's lamps
 *     together (12,864 us against 8,887, measured against 6,289 for vanilla),
 *     and about half of that is a nine-tap window read for every lit pixel.
 *     It is the first thing to take off a machine short of fill rate.
 *   - The gl producer is the cost, and it is not the drawing: the software
 *     rasterizer missed 0.0% and 1.3% of its deadlines on the same town and
 *     hour where lamps and shadows missed 11.8% and 16.7%.
 *   - One millisecond is worth about twenty percentage points of late frames
 *     on that machine. Nothing here has any margin to spend.
 *
 * WHAT IS NOT DECIDED HERE. The window's own scale, the layout, the filter and
 * the pacer are the same on every machine, and the dynamic step-down
 * (PC_HD3D_DYNAMIC) stays on whatever this file says -- a default that turns
 * out to be too much for a scene is exactly what the scaler is for, and a
 * default that turns out to be too little is a row a player can move.
 */
#include <stdio.h>
#include <string.h>

#include "host_rules.h"
#include "launch_plan.h"
#include "mmo_device_rules.h"

static int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

/* Case-insensitive substring: a renderer name is the driver's own spelling and
 * the case of "Graphics" is not something to depend on. */
static int has(const char *hay, const char *needle)
{
    size_t n = strlen(needle);
    const char *p;

    for (p = hay; *p != '\0'; p++) {
        size_t i;

        for (i = 0; i < n; i++) {
            char a = p[i], b = needle[i];

            if (a >= 'A' && a <= 'Z')
                a = (char)(a - 'A' + 'a');
            if (b >= 'A' && b <= 'Z')
                b = (char)(b - 'A' + 'a');
            if (a == '\0' || a != b)
                break;
        }
        if (i == n)
            return 1;
    }
    return 0;
}

/*
 * THE INTEGRATED NAMES ARE ASKED FIRST, BECAUSE THE TWO LISTS OVERLAP.
 * "AMD Radeon(TM) RX Vega 11 Graphics" is an integrated part whose name says
 * RX, and "Intel(R) Arc(TM) A770 Graphics" is a card of its own from the
 * vendor whose every other part is integrated. Each list is a family's own
 * marketing word rather than a model number, because a model table would be
 * out of date the week it was written; a name that matches nothing here is
 * UNKNOWN, and an unknown machine keeps the defaults it always had.
 */
int mmo_host_gpu_class(const char *renderer)
{
    static const char *const integrated[] = {
        "UHD Graphics", "HD Graphics", "Iris", "Vega 3", "Vega 6", "Vega 8",
        "Vega 11", "Radeon(TM) Graphics", "Radeon Graphics", "Mali", "Adreno",
        NULL
    };
    static const char *const discrete[] = {
        "GeForce", "GTX", "RTX", "Quadro", "TITAN", "Radeon RX", "Radeon Pro",
        "FirePro", "Arc(TM)", "Arc A", NULL
    };
    int i;

    if (renderer == NULL || renderer[0] == '\0')
        return MMO_HOST_GPU_UNKNOWN;
    if (mmo_device_gl_is_soft(renderer))
        return MMO_HOST_GPU_SOFT;
    for (i = 0; integrated[i] != NULL; i++) {
        if (has(renderer, integrated[i]))
            return MMO_HOST_GPU_INTEGRATED;
    }
    for (i = 0; discrete[i] != NULL; i++) {
        if (has(renderer, discrete[i]))
            return MMO_HOST_GPU_DISCRETE;
    }
    /* Intel's discrete parts are the Arc line, and it is above; every other
     * part of theirs shares the machine's memory whatever the name on it. */
    if (has(renderer, "Intel"))
        return MMO_HOST_GPU_INTEGRATED;
    return MMO_HOST_GPU_UNKNOWN;
}

static const char *class_word(int cls)
{
    switch (cls) {
    case MMO_HOST_GPU_SOFT:       return "no gpu";
    case MMO_HOST_GPU_INTEGRATED: return "integrated";
    case MMO_HOST_GPU_DISCRETE:   return "a card";
    default:                      return "unrecognised";
    }
}

void mmo_host_decide(const struct mmo_host_facts *f,
                     struct mmo_host_defaults *d)
{
    int shortside;
    char gpu_part[96], core_part[24], glass_part[40];

    memset(d, 0, sizeof *d);
    d->gpu_class = mmo_host_gpu_class(f->gpu);

    /* ------------------------------------------------------- the renderer
     *
     * NO GPU AT ALL is the one answer that changes the producer rather than
     * its settings: with nothing but a software rasterizer for GL (llvmpipe,
     * SwiftShader, Windows' GDI fallback), the engine's own CPU rasterizer is
     * both faster and the picture the game was drawn for -- lit Jubilife
     * measured 6.3 ms of 3D span on llvmpipe at SD before a shadow was asked
     * for, and the software path on a real machine misses nothing.
     *
     * INTEGRATED keeps the lighting and loses the shadow. Per-pixel light and
     * the lamps are arithmetic per lit pixel; the shadow is a second pass over
     * every polygon plus nine texture reads per lit pixel, and fill rate is
     * the thing an integrated part has least of. The lamps stay because the
     * cull that pays for them is arithmetic too: a lamp past its radius
     * contributes nothing and is dropped from the batch (2.14 ms recovered on
     * the owner's machine, and 02:00 went from 45.8% late to 20.8%).
     *
     * A CARD keeps what the front door has always handed out. It is what the
     * one measured machine runs, and it is the machine the scaler was tuned
     * on.
     */
    switch (d->gpu_class) {
    case MMO_HOST_GPU_SOFT:
        d->light = MMO_LIGHT_VANILLA;
        d->lamps = 0;
        d->water = 0;
        d->hd3d  = MMO_LAUNCH_HD3D_MIN;
        break;
    case MMO_HOST_GPU_INTEGRATED:
        d->light = MMO_LIGHT_SOFT;
        d->lamps = 1;
        d->water = 1;
        d->hd3d  = MMO_LAUNCH_HD3D_MIN;
        break;
    default:
        /* Including UNKNOWN: a machine that says nothing gets exactly what
         * every machine got before this file existed. */
        d->light = MMO_LIGHT_FULL;
        d->lamps = 1;
        d->water = 1;
        d->hd3d  = MMO_LAUNCH_HD3D_MIN + 1;
        break;
    }
    snprintf(gpu_part, sizeof gpu_part, "gpu %.64s (%s)",
             f->gpu[0] != '\0' ? f->gpu : "not asked", class_word(d->gpu_class));

    /* ------------------------------------------------------------ the cores
     *
     * The picture is banded across a pool the engine sizes at cores minus two
     * (pc_workers.c), so three cores is one worker and two is none, and the
     * frame's own readback then waits on that one thread. Under four cores the
     * machine is drawing the world on what is effectively a single core, which
     * is the software rasterizer's own case: SD, and no shadow to fit into it.
     * Four and up, the cores say nothing and the renderer decides alone. */
    if (f->cpus > 0 && f->cpus < 4) {
        d->hd3d = MMO_LAUNCH_HD3D_MIN;
        if (d->light == MMO_LIGHT_FULL)
            d->light = MMO_LIGHT_SOFT;
    }
    snprintf(core_part, sizeof core_part, "%d core(s)", f->cpus);

    /* ------------------------------------------------------------ the glass
     *
     * NEVER SHARPER THAN THE GLASS, the handheld's rule (mmo_device_rules.c)
     * for the same reason: the 3D layer at hd3d n is 192n rows and the fill
     * layout fits the world to the window, so rows the display cannot show are
     * raster nobody sees. A desktop window is smaller than the display it is
     * on, which makes this a generous ceiling rather than a target -- it binds
     * on the small panels (a 1280x720 laptop shows three) and nowhere else. */
    shortside = f->screen_w < f->screen_h ? f->screen_w : f->screen_h;
    d->glass = shortside > 0
                   ? clampi(shortside / 192, MMO_LAUNCH_HD3D_MIN,
                            MMO_LAUNCH_HD3D_MAX)
                   : MMO_LAUNCH_HD3D_MAX;
    if (d->hd3d > d->glass)
        d->hd3d = d->glass;
    snprintf(glass_part, sizeof glass_part, "%dx%d (glass %d)", f->screen_w,
             f->screen_h, d->glass);

    snprintf(d->why, sizeof d->why,
             "%s, %s, %s -> %s, light %s, lamps %s, water %s", gpu_part,
             core_part, glass_part,
             mmo_launch_hd3d_name(d->hd3d) != NULL
                 ? mmo_launch_hd3d_name(d->hd3d) : "?",
             mmo_launch_light_name(d->light) != NULL
                 ? mmo_launch_light_name(d->light) : "?",
             d->lamps ? "on" : "off", d->water ? "on" : "off");
}
