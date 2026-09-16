/* host_rules.h -- what a desktop machine is, and what the front door hands it
 * the first time it opens.
 *
 * ONE MACHINE'S ANSWERS WERE SHIPPED TO EVERY MACHINE. Until this file, a new
 * install got per-pixel lighting, the sun's shadow, the map's lamps, the water
 * and HD without anything ever looking at the computer they were about to run
 * on (mmo_launch_defaults, launch_plan.c). The one machine those were chosen
 * on -- twelve cores and a discrete card -- still missed a quarter of its
 * frames with them, and the players are mostly laptops (owner, 2026-09-15).
 * An integrated GPU is short of exactly what that machine had spare.
 *
 * So the constants become a FUNCTION of what the machine says about itself,
 * the way the handheld's already are (android/src/mmo_device_rules.c, whose
 * header is the longer account of why). This is the pure half: facts in,
 * defaults out, no window and no platform header, so tests/device_test.c holds
 * the table of known machines to the answers each should earn.
 *
 * A DEFAULT, NOT AN ORDER. These are applied once, on a launch that finds no
 * launcher.cfg at all, and written to the file like any other row. A player
 * who opens the Graphics panel overrides every one of them, and an install
 * that already has a settings file keeps what is in it -- the rows there are
 * that player's, whoever chose them.
 */
#ifndef PLATREVAMP_HOST_RULES_H
#define PLATREVAMP_HOST_RULES_H

/* What the front door can find out about the computer before it draws a
 * frame of the game. Everything is optional: a zero (or an empty string) is
 * "did not say", and every rule has an answer for that which is the constant
 * it replaced. */
struct mmo_host_facts {
    int  cpus;                 /* online cores; 0 unknown */
    int  screen_w, screen_h;   /* the display the front door opened on; 0 unknown */
    char gpu[128];             /* GL_RENDERER; "" when no context was up */
};

/* What a GL_RENDERER string says the drawing is done by. The class is the
 * whole of what the rules read out of the name: this is a family question,
 * not a model one, and no table of model numbers could be kept current. */
enum {
    MMO_HOST_GPU_UNKNOWN = 0,  /* no context, or a name nothing here knows */
    MMO_HOST_GPU_SOFT,         /* llvmpipe, SwiftShader, GDI Generic: no GPU */
    MMO_HOST_GPU_INTEGRATED,   /* shares the machine's memory and its power */
    MMO_HOST_GPU_DISCRETE      /* a card of its own */
};

struct mmo_host_defaults {
    int  hd3d;                 /* MMO_LAUNCH_HD3D_MIN..MAX, PC_HD3D */
    int  light;                /* MMO_LIGHT_*, PC_GPU3D_LIGHT */
    int  lamps;                /* PC_GPU3D_LAMPS */
    int  water;                /* PC_GPU3D_WATER */
    int  gpu_class;            /* MMO_HOST_GPU_*, for the log */
    int  glass;                /* the hd3d the display could show, 2..4 */
    char why[256];             /* one line: every fact, and what it bought */
};

/* Which family a GL_RENDERER names. NULL or "" is UNKNOWN. */
int mmo_host_gpu_class(const char *renderer);

/* The rules. `f` may be wholly zero, which is a machine that said nothing and
 * gets what every machine got before this file existed. */
void mmo_host_decide(const struct mmo_host_facts *f,
                     struct mmo_host_defaults *d);

#endif /* PLATREVAMP_HOST_RULES_H */
