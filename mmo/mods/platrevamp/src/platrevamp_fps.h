/*
 * platrevamp_fps.h -- what the three development mods over the field share.
 *
 * Three toggles, all of them a development build's and all of them off until
 * a tester turns one on (platrevamp_fps.c says how):
 *
 *   3D movement   the player leaves the tile grid: Quake's own walk physics
 *                 (friction, acceleration, gravity, jump), scaled to this
 *                 world's sixteen-unit tile. Offline only.
 *   First person  the field camera stands at the player's eyes. Anywhere: on
 *                 the grid it turns with the player, off it, with the stick.
 *   Quake         the joke mode: both of the above, plus Quake's weapons,
 *                 items and damage over the Pokemon world. Offline only.
 *
 * Positions here are floats in the field's own units (one tile is 16, FX32_ONE
 * is 1), y up, x east, z south. Quake's numbers are inches and are carried
 * over through PLATREVAMP_Q, which is the ratio of a Quake player's height to the
 * height this camera's eye is put at.
 *
 * origin: port | id Software Quake (GPLv2 or later), ~/quake --
 * WinQuake/sv_user.c, WinQuake/sv_phys.c and qw-qc/{weapons,items,combat}.qc.
 * See mmo/docs/ORIGINS.md.
 */
#ifndef PLATREVAMP_FPS_H
#define PLATREVAMP_FPS_H

#include <nitro.h>

#include "field/field_system.h"
#include "map_object.h"

/* A Quake unit, in field units: Quake's player stands 56 tall with the eye at
 * 46; here the eye is 18.4 above the ground, so 0.4. The same ratio puts
 * sv_maxspeed's 320 at 128 units -- eight tiles a second, which is this
 * game's own running pace. */
#define PLATREVAMP_Q 0.4f

/* The field ticks at thirty. */
#define PLATREVAMP_FPS_DT (1.0f / 30.0f)

enum {
    PLATREVAMP_MOD_MOVE3D = 0,
    PLATREVAMP_MOD_FIRSTPERSON,
    PLATREVAMP_MOD_QUAKE,
    PLATREVAMP_MOD_COUNT
};

typedef struct {
    float x, y, z;
} fvec3;

/* The player as the free mover sees them. */
typedef struct {
    int live;            /* the state below is for `obj` on this map */
    MapObject *obj;
    float x, y, z;       /* feet */
    float vx, vy, vz;    /* units a second */
    float yaw;           /* radians; 0 looks north, positive turns right */
    float pitch;         /* radians; positive looks up (Quake's autoaim) */
    int onGround;
    int jumpHeld;        /* Quake's FL_JUMPRELEASED, inverted */
    int tileX, tileZ;
    float bob;           /* view bob phase */
} PlatrevampMover;

/* in_fps_keys' bits, the window's PLATREVAMP_VIEW_FK_* (view_channel.h). */
#define FK_FORWARD  (1u << 0)
#define FK_BACK     (1u << 1)
#define FK_LEFT     (1u << 2)
#define FK_RIGHT    (1u << 3)
#define FK_JUMP     (1u << 4)
#define FK_FIRE     (1u << 5)
#define FK_WALK     (1u << 6)
#define FK_USE      (1u << 7)
#define FK_WEAPON1  (1u << 8)
#define FK_NEXT     (1u << 16)
#define FK_PREV     (1u << 17)
#define FK_STRAFE   (1u << 18)
#define MB_LEFT     1u
#define MB_RIGHT    2u

/* The keyboard and mouse this frame (the window's, or a script's): the key
 * and button levels, the keys newly down, the pointer's motion in counts
 * and the wheel's notches. */
typedef struct {
    u32 keys, buttons, pressed;
    s32 dx, dy, wheel;
} PlatrevampFpsInput;

/* platrevamp_fps.c */
const PlatrevampFpsInput *platrevamp_fps_input(void);
int platrevamp_mods_gate(void);
int platrevamp_mod_on(int mod);
void platrevamp_mod_set(int mod, int on);
const char *platrevamp_mod_name(int mod);
int platrevamp_mod_offline(void);
int platrevamp_mod_allowed(int mod);
PlatrevampMover *platrevamp_fps_mover(void);
float platrevamp_fps_ground(FieldSystem *fs, float x, float z, float nearY);
int platrevamp_fps_solid_tile(FieldSystem *fs, int tx, int tz);
void platrevamp_fps_kick(float vx, float vy, float vz);
void platrevamp_fps_forward(float yaw, float pitch, fvec3 *fwd);
float platrevamp_frand(void);
float platrevamp_crand(void);

/* platrevamp_fps_gfx.c: untextured immediate-mode polygons into the field's own
 * 3D pass. A begin, then the shapes, then the end that restores the state the
 * field's next draw expects. */
void platrevamp_gfx_begin_world(void);
void platrevamp_gfx_end_world(void);
void platrevamp_gfx_box(float x, float y, float z, float sx, float sy, float sz,
                     float yaw, GXRgb top, GXRgb side, int alpha);
void platrevamp_gfx_octa(float x, float y, float z, float r, float h, float yaw,
                      GXRgb a, GXRgb b, int alpha);
void platrevamp_gfx_tri(float x0, float y0, float z0, float x1, float y1, float z1,
                     float x2, float y2, float z2, GXRgb c, int alpha);
void platrevamp_gfx_sprite(float x, float y, float z, float r, float camYaw,
                        GXRgb c, int alpha);
void platrevamp_gfx_beam(const fvec3 *a, const fvec3 *b, float w, float camYaw,
                      GXRgb c, int alpha);
/* View space: the camera's own axes, units ahead of the eye, for a weapon. */
void platrevamp_gfx_begin_view(void);
void platrevamp_gfx_end_view(void);
void platrevamp_gfx_vbox(float x, float y, float z, float sx, float sy, float sz,
                      GXRgb top, GXRgb side, int alpha);
/* Screen space: x -1..1 left to right, y -1..1 bottom to top. */
void platrevamp_gfx_begin_screen(void);
void platrevamp_gfx_end_screen(void);
void platrevamp_gfx_sky(GXRgb top, GXRgb horizon, float horizonY);
void platrevamp_gfx_rect(float x0, float y0, float x1, float y1, GXRgb c, int alpha);
void platrevamp_gfx_number(float x, float y, float h, int value, int digits, GXRgb c);

/* platrevamp_quake.c */
void platrevamp_quake_enter(FieldSystem *fs);
void platrevamp_quake_leave(FieldSystem *fs);
void platrevamp_quake_map(FieldSystem *fs);
void platrevamp_quake_frame(FieldSystem *fs, u16 pressed, u16 held);
void platrevamp_quake_draw(FieldSystem *fs);
void platrevamp_quake_draw_view(FieldSystem *fs);
int platrevamp_quake_dead(void);
void platrevamp_quake_jumped(void);
void platrevamp_quake_landed(float vy);
int platrevamp_quake_prop_passable(int tx, int tz);
void platrevamp_quake_field_leaving(void);
void platrevamp_props_gather(FieldSystem *fs);
int platrevamp_props_count(void);
void platrevamp_props_box(int i, float *mn, float *mx);

#endif
