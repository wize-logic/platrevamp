/*
 * platrevamp_fps.c -- three development mods over the field: free 3D movement,
 * a first-person camera, and the Quake joke mode that rides on both.
 *
 * ALL THREE ARE A DEVELOPMENT BUILD'S AND ALL THREE START OFF. Every entry
 * point below asks platrevamp_dev_features() first, so a release (RELEASE=1,
 * DEV_FEATURES=0) compiles this file and never runs a line of it. In a
 * working build a tester turns them on from the debug menu's "Mods" screen
 * (SELECT, under PLATREVAMP_DEBUG_MENU=1), or before boot with PLATREVAMP_MOVE3D=1,
 * PLATREVAMP_FIRSTPERSON=1 or PLATREVAMP_QUAKE=1, which are read through
 * platrevamp_dev_env and so are absent in a release however the shell is set.
 *
 * WHY FREE MOVEMENT IS OFFLINE ONLY. Online, a step is what the server checks
 * and stores: platrevamp_player_set_movement sends each committed tile step, and
 * the server refuses a move from a tile it does not hold. A player sliding off
 * the grid commits nothing, so the server's record would stay where the slide
 * began and the first ordinary step afterwards would be a jump it refuses.
 * Reporting the slide tile by tile would mean diagonal and sub-tile steps on
 * the wire, which is a protocol change for a joke. So the free mover (and the
 * Quake mode, which needs it) answer only with no session; first person alone
 * keeps the grid and the engine's own committed steps, and works anywhere.
 *
 * HOW THE FIELD IS SHARED. Nothing here replaces the field's input pass. The
 * hook in HandleFieldInput (patches/src/field_system.c.patch) hands this file
 * the frame's FieldInput before the engine reads it:
 *
 *  - on the grid, first person turns the pad around the player -- UP walks the
 *    way the camera looks, LEFT and RIGHT turn a quarter, DOWN turns about --
 *    and rebuilds the FieldInput from those keys, so the engine's own walk,
 *    warps and interactions run on them unchanged;
 *  - off the grid, this file moves the player and the engine is given only
 *    the keys it still owns (X for the menu, and A and Y outside Quake), plus
 *    a held direction when the player is pressed against something. That last
 *    one is how a door still opens: Field_CheckMapTransition warps on a held
 *    direction into a collision tile that is a door, and on an exit mat, and
 *    the free mover keeps the map object's tile and facing exactly where
 *    those checks look.
 *
 * The camera hook runs immediately before the field computes its view matrix
 * (patches/src/overlay005/fieldmap.c.patch); the draw hook runs after the
 * billboards, inside the same 3D frame.
 *
 * origin: port | id Software Quake (GPLv2 or later): SV_UserFriction,
 * SV_Accelerate and SV_AirAccelerate (WinQuake/sv_user.c), the gravity, jump
 * and step size of SV_Physics_Client and SV_WalkMove (WinQuake/sv_phys.c).
 * See mmo/docs/ORIGINS.md.
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <nitro.h>

#include "constants/field/dynamic_map_features.h"
#include "constants/field/map_load.h"
#include "constants/map_object.h"
#include "field/field_system.h"
#include "overlay005/field_control.h"
#include "camera.h"
#include "map_object.h"
#include "map_tile_behavior.h"
#include "persisted_map_features_init.h"
#include "player_avatar.h"
#include "map_header.h"
#include "overlay005/land_data.h"
#include "rtc.h"
#include "script_manager.h"
#include "system.h"
#include "terrain_collision_manager.h"

#include "../../../include/endpoint.h"
#include "platrevamp_fps.h"

/* pc/hw/pc_gpu3d.c: both faces of every polygon. The cartridge's maps cull
 * whatever its overhead camera faces away from, and an eye at the player's
 * height looking north-to-south sees exactly those sides. */
extern void pc_gpu3d_two_sided(int on);
/* And its leant-back see-through cards -- trees, bushes, fences -- stood
 * upright facing the eye; the second pair is world south in view space. */
extern void pc_gpu3d_stand_cards(int on, s32 southX, s32 southZ, s32 pitchSin, s32 pitchCos);

/* Quake's cvars, in field units (PLATREVAMP_Q). */
#define SV_MAXSPEED   (320.0f * PLATREVAMP_Q)
#define SV_ACCELERATE 10.0f
#define SV_FRICTION   4.0f
#define SV_STOPSPEED  (100.0f * PLATREVAMP_Q)
#define SV_GRAVITY    (800.0f * PLATREVAMP_Q)
#define JUMP_SPEED    (270.0f * PLATREVAMP_Q)
#define STEPSIZE      (18.0f * PLATREVAMP_Q)
#define AIR_WISHCAP   (30.0f * PLATREVAMP_Q)
#define CL_YAWSPEED   (140.0f * 3.14159265f / 180.0f)

/* A Quake player's half-width is 16, which is 6.4 here: a one-tile gap is
 * still a corridor. The eye is 46 above the feet. */
#define PLAYER_RADIUS 6.0f
#define EYE_HEIGHT    (46.0f * PLATREVAMP_Q)
#define NPC_RADIUS    6.0f

#define TILE 16.0f
#define PI_F 3.14159265f

static int s_on[PLATREVAMP_MOD_COUNT];
static int s_env_read;

static PlatrevampMover s_mover;
static int s_free;           /* the free mover owns the player this frame */
static int s_lastHeader = -1;

/* The field camera's own stance, kept while first person holds it. */
static struct {
    int saved;
    Camera *cam;
    CameraPerspectiveProjection perspective;
    VecFx32 up;
    fx32 distance;
    CameraAngle angle;
    u8 projection;
    u16 fovY;
    const VecFx32 *targetPos;
    VecFx32 posOffset;   /* lookAt.position - *targetPos */
    VecFx32 tgtOffset;   /* lookAt.target - *targetPos */
    MapObject *hidden;   /* the player object this hid */
    float gridYaw;       /* on the grid, the yaw the camera is turning to */
    float eye[3], yaw;   /* where the eye stood this frame */
    float pitch;
} s_cam;

static const char *const MOD_NAMES[PLATREVAMP_MOD_COUNT] = {
    "3D movement", "First person", "Quake mode",
};

static const char *const MOD_ENV[PLATREVAMP_MOD_COUNT] = {
    "PLATREVAMP_MOVE3D", "PLATREVAMP_FIRSTPERSON", "PLATREVAMP_QUAKE",
};

/* ---- toggles ---------------------------------------------------------- */

static void read_env(void)
{
    int i;

    if (s_env_read)
        return;
    s_env_read = 1;
    if (!platrevamp_mods_gate())
        return;
    for (i = 0; i < PLATREVAMP_MOD_COUNT; i++) {
        const char *v = platrevamp_dev_env(MOD_ENV[i]);

        if (v != NULL && v[0] != '\0' && v[0] != '0') {
            s_on[i] = 1;
            printf("platrevamp: %s on from %s\n", MOD_NAMES[i], MOD_ENV[i]);
        }
    }
}

/* THE LAUNCHER'S GATE. The front door's "Developer mods" setting (off by
 * default) is what lets any of this turn on: it passes PLATREVAMP_DEV_MODS=1,
 * and without it the debug menu has no Mods row and the PLATREVAMP_MOVE3D /
 * FIRSTPERSON / QUAKE variables are ignored. Read through platrevamp_dev_env, so
 * a release build has no gate to open. */
int platrevamp_mods_gate(void)
{
    static int gate = -1;

    if (gate < 0) {
        const char *v = platrevamp_dev_env("PLATREVAMP_DEV_MODS");

        gate = v != NULL && v[0] != '\0' && v[0] != '0';
    }
    return gate;
}

/* No session: the same test platrevamp_boot.c's session_configured makes. */
int platrevamp_mod_offline(void)
{
    const char *s = getenv("PLATREVAMP_SESSION");

    return !(s != NULL && s[0] != '\0' && s[0] != '0');
}

int platrevamp_mod_allowed(int mod)
{
    if (!platrevamp_dev_features() || !platrevamp_mods_gate())
        return 0;
    if (mod == PLATREVAMP_MOD_FIRSTPERSON)
        return 1;
    return platrevamp_mod_offline();
}

int platrevamp_mod_on(int mod)
{
    if (mod < 0 || mod >= PLATREVAMP_MOD_COUNT || !platrevamp_dev_features() || !platrevamp_mods_gate())
        return 0;
    read_env();
    return s_on[mod] && platrevamp_mod_allowed(mod);
}

void platrevamp_mod_set(int mod, int on)
{
    if (mod < 0 || mod >= PLATREVAMP_MOD_COUNT || !platrevamp_dev_features())
        return;
    read_env();
    s_on[mod] = on ? 1 : 0;
    printf("platrevamp: %s %s%s\n", MOD_NAMES[mod], on ? "on" : "off",
           on && !platrevamp_mod_allowed(mod) ? " (offline only; idle here)" : "");
}

const char *platrevamp_mod_name(int mod)
{
    if (mod < 0 || mod >= PLATREVAMP_MOD_COUNT)
        return "?";
    return MOD_NAMES[mod];
}

PlatrevampMover *platrevamp_fps_mover(void)
{
    return &s_mover;
}

/* ---- small maths ------------------------------------------------------ */

static u32 s_rng = 0x2545F491u;

float platrevamp_frand(void)
{
    s_rng ^= s_rng << 13;
    s_rng ^= s_rng >> 17;
    s_rng ^= s_rng << 5;
    return (float)(s_rng & 0xFFFFFF) / (float)0x1000000;
}

float platrevamp_crand(void)
{
    return platrevamp_frand() * 2.0f - 1.0f;
}

void platrevamp_fps_forward(float yaw, float pitch, fvec3 *fwd)
{
    float cp = cosf(pitch);

    fwd->x = sinf(yaw) * cp;
    fwd->y = sinf(pitch);
    fwd->z = -cosf(yaw) * cp;
}

static fx32 to_fx(float v)
{
    return (fx32)(v * (float)FX32_ONE);
}

static float from_fx(fx32 v)
{
    return (float)v / (float)FX32_ONE;
}

static int tile_of(float v)
{
    return (int)floorf(v / TILE);
}

/* The yaw each facing direction looks along. */
static float dir_yaw(int dir)
{
    switch (dir) {
    case DIR_EAST:
        return PI_F * 0.5f;
    case DIR_SOUTH:
        return PI_F;
    case DIR_WEST:
        return -PI_F * 0.5f;
    default:
        return 0.0f;
    }
}

static int yaw_dir(float yaw)
{
    float a = fmodf(yaw, 2.0f * PI_F);

    if (a < 0)
        a += 2.0f * PI_F;
    if (a < PI_F * 0.25f || a >= PI_F * 1.75f)
        return DIR_NORTH;
    if (a < PI_F * 0.75f)
        return DIR_EAST;
    if (a < PI_F * 1.25f)
        return DIR_SOUTH;
    return DIR_WEST;
}

static u16 dir_key(int dir)
{
    switch (dir) {
    case DIR_NORTH:
        return PAD_KEY_UP;
    case DIR_SOUTH:
        return PAD_KEY_DOWN;
    case DIR_WEST:
        return PAD_KEY_LEFT;
    case DIR_EAST:
        return PAD_KEY_RIGHT;
    default:
        return 0;
    }
}

/* Clockwise order, for turning by quarters. */
static int dir_turn(int dir, int quarters)
{
    static const int order[4] = { DIR_NORTH, DIR_EAST, DIR_SOUTH, DIR_WEST };
    int i;

    for (i = 0; i < 4; i++) {
        if (order[i] == dir)
            return order[(i + quarters + 8) & 3];
    }
    return dir;
}

/* ---- the world as a solid ---------------------------------------------- */

/*
 * THE GROUND, OR NOTHING. The height table (BDHC) answers a point no plate
 * covers with zero and says so only through its source; read as a height,
 * that zero is a floor far under any raised ground, and the free mover fell
 * through to it. So an answer with no source is not a height: the tile's
 * middle is asked instead, and failing that the caller's own reference less a
 * step stands in -- the floor stays where it was.
 */
static int ground_at(FieldSystem *fs, float x, float z, float nearY, float *out)
{
    u8 source = CALCULATED_HEIGHT_SOURCE_NONE;
    fx32 h = TerrainCollisionManager_GetHeight(fs, to_fx(nearY), to_fx(x), to_fx(z), &source);

    if (source != CALCULATED_HEIGHT_SOURCE_NONE) {
        *out = from_fx(h);
        return 1;
    }
    h = TerrainCollisionManager_GetHeight(fs, to_fx(nearY), to_fx(floorf(x / TILE) * TILE + TILE * 0.5f),
                                          to_fx(floorf(z / TILE) * TILE + TILE * 0.5f), &source);
    if (source != CALCULATED_HEIGHT_SOURCE_NONE) {
        *out = from_fx(h);
        return 1;
    }
    return 0;
}

float platrevamp_fps_ground(FieldSystem *fs, float x, float z, float nearY)
{
    float g;

    if (ground_at(fs, x, z, nearY, &g))
        return g;
    return nearY - STEPSIZE;
}

/* A tile the free mover cannot stand in: the map's own collision, or water,
 * which the grid would need Surf for. A prop the Quake mode blew up leaves its
 * tiles open. */
int platrevamp_fps_solid_tile(FieldSystem *fs, int tx, int tz)
{
    u8 behavior;

    if (platrevamp_mod_on(PLATREVAMP_MOD_QUAKE) && platrevamp_quake_prop_passable(tx, tz))
        return 0;
    if (TerrainCollisionManager_CheckCollision(fs, tx, tz))
        return 1;
    behavior = TerrainCollisionManager_GetTileBehavior(fs, tx, tz);
    return TileBehavior_IsSurfable(behavior) ? 1 : 0;
}

/* Another map object close enough to stand in the way. */
static int npc_in_way(FieldSystem *fs, float x, float z)
{
    MapObject *obj = NULL;
    int idx = 0;

    while (MapObjectMan_FindObjectWithStatus(fs->mapObjMan, &obj, &idx, MAP_OBJ_STATUS_0)) {
        const VecFx32 *p;
        float dx, dz, r;

        if (obj == s_mover.obj || MapObject_CheckStatus(obj, MAP_OBJ_STATUS_HIDE))
            continue;
        p = MapObject_GetPos(obj);
        dx = from_fx(p->x) - x;
        dz = from_fx(p->z) - z;
        r = PLAYER_RADIUS + NPC_RADIUS;
        if (dx * dx + dz * dz < r * r)
            return 1;
    }
    return 0;
}

/* Whether the player's footprint fits at (x, z) with the feet at `y`: no
 * corner in a solid tile, no corner on ground more than a step above the feet,
 * and nobody standing there. */
static int fits(FieldSystem *fs, float x, float y, float z)
{
    static const float cx[4] = { -1, 1, -1, 1 };
    static const float cz[4] = { -1, -1, 1, 1 };
    int i;

    for (i = 0; i < 4; i++) {
        float px = x + cx[i] * PLAYER_RADIUS;
        float pz = z + cz[i] * PLAYER_RADIUS;

        if (platrevamp_fps_solid_tile(fs, tile_of(px), tile_of(pz)))
            return 0;
        if (platrevamp_fps_ground(fs, px, pz, y + STEPSIZE) > y + STEPSIZE)
            return 0;
    }
    return !npc_in_way(fs, x, z);
}

/* ---- Quake's walk ------------------------------------------------------- */

static void user_friction(PlatrevampMover *m)
{
    float speed = sqrtf(m->vx * m->vx + m->vz * m->vz);
    float control, newspeed;

    if (speed == 0.0f)
        return;
    control = speed < SV_STOPSPEED ? SV_STOPSPEED : speed;
    newspeed = speed - PLATREVAMP_FPS_DT * control * SV_FRICTION;
    if (newspeed < 0)
        newspeed = 0;
    newspeed /= speed;
    m->vx *= newspeed;
    m->vz *= newspeed;
}

static void accelerate(PlatrevampMover *m, float wx, float wz, float wishspeed)
{
    float currentspeed = m->vx * wx + m->vz * wz;
    float addspeed = wishspeed - currentspeed;
    float accelspeed;

    if (addspeed <= 0)
        return;
    accelspeed = SV_ACCELERATE * PLATREVAMP_FPS_DT * wishspeed;
    if (accelspeed > addspeed)
        accelspeed = addspeed;
    m->vx += accelspeed * wx;
    m->vz += accelspeed * wz;
}

static void air_accelerate(PlatrevampMover *m, float wx, float wz, float wishspeed)
{
    float wishspd = wishspeed > AIR_WISHCAP ? AIR_WISHCAP : wishspeed;
    float currentspeed = m->vx * wx + m->vz * wz;
    float addspeed = wishspd - currentspeed;
    float accelspeed;

    if (addspeed <= 0)
        return;
    accelspeed = SV_ACCELERATE * wishspeed * PLATREVAMP_FPS_DT;
    if (accelspeed > addspeed)
        accelspeed = addspeed;
    m->vx += accelspeed * wx;
    m->vz += accelspeed * wz;
}

void platrevamp_fps_kick(float vx, float vy, float vz)
{
    s_mover.vx += vx;
    s_mover.vy += vy;
    s_mover.vz += vz;
    if (vy > 0)
        s_mover.onGround = 0;
}

/* Move one axis at a time, so a wall stops only the part of the move that
 * goes into it -- the slide Quake's ClipVelocity gives a box. Returns the
 * axes that were stopped (1 = x, 2 = z). */
static int slide(FieldSystem *fs, PlatrevampMover *m, float dx, float dz)
{
    int blocked = 0;
    float ground;

    if (dx != 0.0f) {
        if (fits(fs, m->x + dx, m->y, m->z))
            m->x += dx;
        else {
            blocked |= 1;
            m->vx = 0;
        }
    }
    if (dz != 0.0f) {
        if (fits(fs, m->x, m->y, m->z + dz))
            m->z += dz;
        else {
            blocked |= 2;
            m->vz = 0;
        }
    }

    /* Stepping up onto what was just walked onto. */
    ground = platrevamp_fps_ground(fs, m->x, m->z, m->y + STEPSIZE);
    if (m->onGround && ground > m->y)
        m->y = ground;
    return blocked;
}

static void sync_object(FieldSystem *fs, PlatrevampMover *m, int faceDir)
{
    VecFx32 pos;
    int tx = tile_of(m->x), tz = tile_of(m->z);

    (void)fs;
    if (tx != MapObject_GetX(m->obj) || tz != MapObject_GetZ(m->obj)) {
        MapObject_SetXPrev(m->obj, MapObject_GetX(m->obj));
        MapObject_SetZPrev(m->obj, MapObject_GetZ(m->obj));
        MapObject_SetYPrev(m->obj, MapObject_GetY(m->obj));
        MapObject_SetX(m->obj, tx);
        MapObject_SetZ(m->obj, tz);
    }
    MapObject_SetY(m->obj, (int)floorf(m->y / 8.0f));
    m->tileX = tx;
    m->tileZ = tz;

    pos.x = to_fx(m->x);
    pos.y = to_fx(m->y);
    pos.z = to_fx(m->z);
    MapObject_SetPos(m->obj, &pos);
    if (faceDir != DIR_NONE && MapObject_GetFacingDir(m->obj) != faceDir)
        MapObject_Face(m->obj, faceDir);
}

/* The keyboard and mouse past the pad (pc/src/pc_input.c), and what the
 * window is asked to send (pc/src/pc_view.c, the client's PLATREVAMP_VIEW_*). */
extern void pc_input_fps_read(u32 *keys, u32 *buttons, s32 *dx, s32 *dy, s32 *wheel);
extern void pc_view_fps_want(unsigned flags);

#define WANT_MODS  1u
#define WANT_KEYS  2u
#define WANT_MOUSE 4u

static PlatrevampFpsInput s_in;
static int s_tookInput;
static int s_wasIdle;    /* a frame went by without the field's input */

const PlatrevampFpsInput *platrevamp_fps_input(void)
{
    return &s_in;
}

/* `sensitivity`, Quake's default 3, times m_yaw and m_pitch's 0.022 degrees
 * a count. PLATREVAMP_QUAKE_SENSITIVITY changes it in a development build. */
static float mouse_scale(void)
{
    static float k = -1.0f;

    if (k < 0) {
        const char *v = platrevamp_dev_env("PLATREVAMP_QUAKE_SENSITIVITY");
        float sens = v != NULL && v[0] != '\0' ? (float)atof(v) : 3.0f;

        if (sens <= 0.0f || sens > 50.0f)
            sens = 3.0f;
        k = sens * 0.022f * PI_F / 180.0f;
    }
    return k;
}

/* One frame of the free mover: the pad to a wish, Quake's physics on it, the
 * result back onto the map object. Returns the direction the player pushed
 * into something solid along, or DIR_NONE. */
static int free_step(FieldSystem *fs, PlatrevampMover *m, u16 pressed, u16 held, int fp)
{
    float fwd = 0, side = 0, wx = 0, wz = 0, wishspeed, len;
    int blocked, pushDir = DIR_NONE, faceDir = DIR_NONE;
    int dead = platrevamp_mod_on(PLATREVAMP_MOD_QUAKE) && platrevamp_quake_dead();

    (void)pressed;
    if (dead)
        held = 0;

    if (fp) {
        /* First person, CL_BaseMove's way: the pad's UP and DOWN along the
         * look, L and R strafe, LEFT and RIGHT turn at cl_yawspeed; and the
         * keyboard's W/S at cl_forwardspeed and A/D at cl_sidespeed (always
         * run, 400 and 350, Shift walking at half), the right button
         * +forward, and the mouse turning (Alt makes it strafe) and looking
         * up and down, pitch held to Quake's 70 up and 80 down. The wish is
         * capped at sv_maxspeed below, as SV_AirMove caps it. */
        u32 k = dead ? 0 : s_in.keys;
        float run = (k & FK_WALK) ? 0.5f : 1.0f;
        float ms = mouse_scale();

        if (held & PAD_KEY_UP)
            fwd += 400.0f;
        if (held & PAD_KEY_DOWN)
            fwd -= 400.0f;
        if (held & PAD_BUTTON_R)
            side += 350.0f;
        if (held & PAD_BUTTON_L)
            side -= 350.0f;
        if ((k & FK_FORWARD) || (s_in.buttons & MB_RIGHT))
            fwd += 400.0f * run;
        if (k & FK_BACK)
            fwd -= 400.0f * run;
        if (k & FK_RIGHT)
            side += 350.0f * run;
        if (k & FK_LEFT)
            side -= 350.0f * run;
        if (held & PAD_KEY_LEFT)
            m->yaw -= CL_YAWSPEED * PLATREVAMP_FPS_DT;
        if (held & PAD_KEY_RIGHT)
            m->yaw += CL_YAWSPEED * PLATREVAMP_FPS_DT;
        if (!dead) {
            if (k & FK_STRAFE)
                side += (float)s_in.dx * 0.8f * 30.0f;   /* m_side, a frame's worth */
            else
                m->yaw += (float)s_in.dx * ms;
            m->pitch -= (float)s_in.dy * ms;
            if (m->pitch > 70.0f * PI_F / 180.0f)
                m->pitch = 70.0f * PI_F / 180.0f;
            if (m->pitch < -80.0f * PI_F / 180.0f)
                m->pitch = -80.0f * PI_F / 180.0f;
        }
        wx = (sinf(m->yaw) * fwd + cosf(m->yaw) * side) / SV_MAXSPEED * PLATREVAMP_Q;
        wz = (-cosf(m->yaw) * fwd + sinf(m->yaw) * side) / SV_MAXSPEED * PLATREVAMP_Q;
        faceDir = yaw_dir(m->yaw);
    } else {
        /* Above the player, WASD is the pad's compass too. */
        if (s_in.keys & FK_FORWARD)
            wz -= 1;
        if (s_in.keys & FK_BACK)
            wz += 1;
        if (s_in.keys & FK_LEFT)
            wx -= 1;
        if (s_in.keys & FK_RIGHT)
            wx += 1;
        /* Above the player: the pad is the map's compass, diagonals too. */
        if (held & PAD_KEY_UP)
            wz -= 1;
        if (held & PAD_KEY_DOWN)
            wz += 1;
        if (held & PAD_KEY_LEFT)
            wx -= 1;
        if (held & PAD_KEY_RIGHT)
            wx += 1;
        if (wx != 0 || wz != 0) {
            m->yaw = atan2f(wx, -wz);
            faceDir = yaw_dir(m->yaw);
        }
    }

    len = sqrtf(wx * wx + wz * wz);
    wishspeed = 0;
    if (len > 0) {
        /* In first person the wish carries its own size (Shift walks); the
         * compass above the player is always a run. */
        wishspeed = fp ? len * SV_MAXSPEED : SV_MAXSPEED;
        if (wishspeed > SV_MAXSPEED)
            wishspeed = SV_MAXSPEED;
        wx /= len;
        wz /= len;
    }

    /* B or Space jumps, once per press: Quake's FL_JUMPRELEASED. */
    if ((held & PAD_BUTTON_B) || (s_in.keys & FK_JUMP)) {
        if (m->onGround && !m->jumpHeld) {
            m->vy = JUMP_SPEED;
            m->onGround = 0;
            if (platrevamp_mod_on(PLATREVAMP_MOD_QUAKE))
                platrevamp_quake_jumped();
        }
        m->jumpHeld = 1;
    } else {
        m->jumpHeld = 0;
    }

    if (m->onGround) {
        user_friction(m);
        accelerate(m, wx, wz, wishspeed);
    } else {
        air_accelerate(m, wx, wz, wishspeed);
    }

    blocked = slide(fs, m, m->vx * PLATREVAMP_FPS_DT, m->vz * PLATREVAMP_FPS_DT);

    /* Gravity, and what is underfoot. */
    {
        float ground;

        if (!m->onGround) {
            m->vy -= SV_GRAVITY * PLATREVAMP_FPS_DT;
            m->y += m->vy * PLATREVAMP_FPS_DT;
            ground = platrevamp_fps_ground(fs, m->x, m->z, m->y + STEPSIZE);
            if (m->y <= ground) {
                if (platrevamp_mod_on(PLATREVAMP_MOD_QUAKE))
                    platrevamp_quake_landed(m->vy);
                m->y = ground;
                m->vy = 0;
                m->onGround = 1;
            }
        } else {
            ground = platrevamp_fps_ground(fs, m->x, m->z, m->y + STEPSIZE);
            if (ground < m->y - STEPSIZE) {
                m->onGround = 0;  /* walked off an edge */
                m->vy = 0;
            } else {
                m->y = ground;
            }
        }
    }

    /* The direction a door or an exit mat wants held: the wish's larger
     * component, when that is the axis that was stopped -- or any wish while
     * standing on a warp tile, whose warp is the tile underfoot. */
    if (wishspeed > 0) {
        int axisX = fabsf(wx) >= fabsf(wz);
        int dir = axisX ? (wx > 0 ? DIR_EAST : DIR_WEST) : (wz > 0 ? DIR_SOUTH : DIR_NORTH);

        if ((axisX && (blocked & 1)) || (!axisX && (blocked & 2)))
            pushDir = dir;
        else {
            u8 b = TerrainCollisionManager_GetTileBehavior(fs, tile_of(m->x), tile_of(m->z));

            if (TileBehavior_IsWarpEntranceEast(b) || TileBehavior_IsWarpEntranceWest(b)
                || TileBehavior_IsWarpEntranceNorth(b) || TileBehavior_IsWarpEntranceSouth(b)
                || TileBehavior_IsWarpEast(b) || TileBehavior_IsWarpWest(b))
                pushDir = dir;
        }
        if (pushDir != DIR_NONE)
            faceDir = pushDir;
    }

    /* The bob Quake gives a walking view, by distance covered. */
    m->bob += sqrtf(m->vx * m->vx + m->vz * m->vz) * PLATREVAMP_FPS_DT * 0.35f;

    if (platrevamp_dev_env("PLATREVAMP_FPS_TRACE") != NULL) {
        static int n;
        float g;
        int ok = ground_at(fs, m->x, m->z, m->y + STEPSIZE, &g);

        if (++n % 30 == 0)
            printf("fpspos header %d pos (%.1f,%.1f,%.1f) tile %d,%d ground %.1f ok=%d onGround=%d\n",
                   fs->location->mapHeaderID, m->x, m->y, m->z, m->tileX, m->tileZ, ok ? g : -1.0f, ok, m->onGround);

        if (!ok || m->y < g - 1.0f)
            printf("fpstrace sunk=%d at (%.1f,%.1f,%.1f) ground %.1f ok=%d tile %d,%d\n", ok && m->y < g - 1.0f,
                   m->x, m->y, m->z, ok ? g : -1.0f, ok, m->tileX, m->tileZ);
    }
    sync_object(fs, m, faceDir);
    return pushDir;
}

/*
 * WHAT THE MAP LOADER FOLLOWS. The field loads its blocks lazily by watching
 * one position (LandDataManager_Tick), and it was written for the grid walk:
 * one axis at a time, from a half-tile-aligned spot, a step done after
 * sixteen units. A diagonal slide is GF_ASSERT(FALSE) there, a position off
 * the half tile another, and after either the loader stops queueing blocks --
 * the world ends a block away and the height table under the next one is
 * missing. So while the free mover has the player, the loader follows a
 * stand-in that walks the grid after them: from tile centre to tile centre,
 * one axis at a time, a tile every third frame, faster than anyone runs.
 */
static VecFx32 s_proxy;
static int s_proxyWait, s_proxyOn;

static void proxy_attach(FieldSystem *fs, const PlatrevampMover *m)
{
    s_proxy.x = to_fx(m->tileX * TILE + TILE * 0.5f);
    s_proxy.y = to_fx(m->y);
    s_proxy.z = to_fx(m->tileZ * TILE + TILE * 0.5f);
    s_proxyWait = 0;
    if (fs->landDataMan != NULL) {
        LandDataManager_TrackTarget(&s_proxy, fs->landDataMan);
        s_proxyOn = 1;
    }
}

static void proxy_step(const PlatrevampMover *m)
{
    int px = (int)floorf(from_fx(s_proxy.x) / TILE), pz = (int)floorf(from_fx(s_proxy.z) / TILE);

    if (!s_proxyOn)
        return;
    s_proxy.y = to_fx(m->y);
    if (s_proxyWait > 0) {
        s_proxyWait--;
        return;
    }
    if (px != m->tileX) {
        s_proxy.x += (m->tileX > px ? 16 : -16) * FX32_ONE;
        s_proxyWait = 2;
    } else if (pz != m->tileZ) {
        s_proxy.z += (m->tileZ > pz ? 16 : -16) * FX32_ONE;
        s_proxyWait = 2;
    }
}

/* Back to the player, standing on their tile's centre again. */
static void proxy_detach(FieldSystem *fs)
{
    if (s_proxyOn && fs != NULL && fs->landDataMan != NULL && fs->playerAvatar != NULL)
        LandDataManager_TrackTarget(PlayerAvatar_GetPos(fs->playerAvatar), fs->landDataMan);
    s_proxyOn = 0;
}

static void mover_enter(FieldSystem *fs, PlatrevampMover *m)
{
    const VecFx32 *p;

    memset(m, 0, sizeof *m);
    m->obj = PlayerAvatar_GetMapObject(fs->playerAvatar);
    if (m->obj == NULL)
        return;
    p = MapObject_GetPos(m->obj);
    m->x = from_fx(p->x);
    m->y = from_fx(p->y);
    m->z = from_fx(p->z);
    m->yaw = dir_yaw(MapObject_GetFacingDir(m->obj));
    m->onGround = 1;
    m->tileX = tile_of(m->x);
    m->tileZ = tile_of(m->z);
    m->live = 1;
    MapObject_SetHeightCalculationDisabled(m->obj, TRUE);
    proxy_attach(fs, m);
}

/* Back onto the grid: the middle of the tile the player is in, on its ground,
 * and the engine's own height following again. */
static void mover_leave(FieldSystem *fs, PlatrevampMover *m)
{
    VecFx32 pos;

    if (!m->live)
        return;
    m->live = 0;
    if (fs == NULL || m->obj == NULL || PlayerAvatar_GetMapObject(fs->playerAvatar) != m->obj)
        return;
    pos.x = to_fx(m->tileX * TILE + TILE * 0.5f);
    pos.z = to_fx(m->tileZ * TILE + TILE * 0.5f);
    pos.y = to_fx(platrevamp_fps_ground(fs, m->tileX * TILE + 8, m->tileZ * TILE + 8, m->y + STEPSIZE));
    MapObject_SetPos(m->obj, &pos);
    MapObject_SetHeightCalculationDisabled(m->obj, FALSE);
    proxy_detach(fs);
}

/* ---- which modes hold the field this frame --------------------------- */

static int field_ok(FieldSystem *fs)
{
    return fs != NULL && fs->playerAvatar != NULL && fs->location != NULL
        && fs->mapLoadType == MAP_LOAD_TYPE_OVERWORLD
        && !PersistedMapFeatures_IsCurrentDynamicMap(fs, DYNAMIC_MAP_FEATURES_DISTORTION_WORLD);
}

static int want_free(FieldSystem *fs)
{
    return field_ok(fs)
        && (platrevamp_mod_on(PLATREVAMP_MOD_MOVE3D) || platrevamp_mod_on(PLATREVAMP_MOD_QUAKE));
}

static int want_fp(FieldSystem *fs)
{
    return field_ok(fs)
        && (platrevamp_mod_on(PLATREVAMP_MOD_FIRSTPERSON) || platrevamp_mod_on(PLATREVAMP_MOD_QUAKE));
}

/* Bring the free mover and the Quake state in line with the toggles and the
 * map: a new map, a new player object, or a toggle that moved. */
static void sync_modes(FieldSystem *fs)
{
    static int quakeWas;
    static Camera *fieldCam;
    int quake = field_ok(fs) && platrevamp_mod_on(PLATREVAMP_MOD_QUAKE);
    int header = fs->location != NULL ? fs->location->mapHeaderID : -1;

    /* Every FieldMap_Init makes a new camera and new map objects: a door, a
     * battle, a menu that took the screen. Nothing held from the last field
     * may be touched, only forgotten, and the next frame starts over. */
    if (fs->camera != fieldCam) {
        fieldCam = fs->camera;
        s_mover.live = 0;
        s_mover.obj = NULL;
        s_cam.hidden = NULL;
        s_lastHeader = -1;
    }

    if (want_free(fs)) {
        MapObject *obj = PlayerAvatar_GetMapObject(fs->playerAvatar);

        if (!s_mover.live || s_mover.obj != obj)
            mover_enter(fs, &s_mover);
        s_free = s_mover.live;
    } else {
        if (s_mover.live)
            mover_leave(fs, &s_mover);
        s_free = 0;
    }

    if (quake && !quakeWas)
        platrevamp_quake_enter(fs);
    else if (!quake && quakeWas)
        platrevamp_quake_leave(fs);
    quakeWas = quake;

    if (quake && header != s_lastHeader)
        platrevamp_quake_map(fs);
    s_lastHeader = header;
}

/* ---- the input hook ----------------------------------------------------- */

/* First person on the grid: the pad turned around the player. */
static void remap_grid(FieldSystem *fs, u16 *pressed, u16 *held)
{
    int facing = PlayerAvatar_GetFacingDir(fs->playerAvatar);
    u16 keep = (u16)~PAD_KEY;
    u16 p = *pressed & keep, h = *held & keep;

    if (*held & PAD_KEY_UP)
        h |= dir_key(facing);
    if (*pressed & PAD_KEY_UP)
        p |= dir_key(facing);
    if (*pressed & PAD_KEY_LEFT) {
        p |= dir_key(dir_turn(facing, -1));
        h |= dir_key(dir_turn(facing, -1));
    } else if (*pressed & PAD_KEY_RIGHT) {
        p |= dir_key(dir_turn(facing, 1));
        h |= dir_key(dir_turn(facing, 1));
    } else if (*pressed & PAD_KEY_DOWN) {
        p |= dir_key(dir_turn(facing, 2));
        h |= dir_key(dir_turn(facing, 2));
    }
    *pressed = p;
    *held = h;
}

/* Talking without the grid: the person nearest ahead within a long arm's
 * reach is the one, the player is turned square to them so the script's
 * FacePlayer turns them back, and their script starts the way the field's
 * own A starts it (field_control.c FieldInput_Process). Returns 1 when a
 * script was started. */
static int talk_to_nearest(FieldSystem *fs)
{
    MapObject *obj = NULL, *best = NULL;
    int idx = 0;
    float bestD = 1e9f, fx_ = sinf(s_mover.yaw), fz_ = -cosf(s_mover.yaw);

    while (MapObjectMan_FindObjectWithStatus(fs->mapObjMan, &obj, &idx, MAP_OBJ_STATUS_0)) {
        const VecFx32 *p;
        float dx, dz, d, dot;

        if (obj == s_mover.obj || MapObject_CheckStatus(obj, MAP_OBJ_STATUS_HIDE))
            continue;
        p = MapObject_GetPos(obj);
        dx = from_fx(p->x) - s_mover.x;
        dz = from_fx(p->z) - s_mover.z;
        d = sqrtf(dx * dx + dz * dz);
        if (d > 26.0f || d < 0.01f || fabsf(from_fx(p->y) - s_mover.y) > 16.0f)
            continue;
        dot = (dx * fx_ + dz * fz_) / d;
        if (dot < 0.5f)
            continue;
        if (d < bestD) {
            bestD = d;
            best = obj;
        }
    }
    if (best == NULL)
        return 0;
    {
        const VecFx32 *p = MapObject_GetPos(best);
        int dir = yaw_dir(atan2f(from_fx(p->x) - s_mover.x, -(from_fx(p->z) - s_mover.z)));

        MapObject_Face(s_mover.obj, dir);
    }
    if (MapObject_GetTrainerType(best) != 0x9)
        ScriptManager_Set(fs, (u16)MapObject_GetScript(best), best);
    else
        ScriptManager_Set(fs, 0, best);
    return 1;
}

/* Called from HandleFieldInput's overworld arm on a frame the field takes
 * input. Non-zero: the free mover moved the player, and the engine's own walk
 * (PlayerAvatar_MoveMain) is skipped; the rest of the field's input pass runs
 * on the FieldInput as rewritten here. */
int platrevamp_fps_field_input(FieldSystem *fs, FieldInput *input)
{
    u16 pressed, held, keep;
    int pushDir, stepped = 0;

    if (!platrevamp_dev_features() || fs == NULL || input == NULL)
        return 0;
    sync_modes(fs);

    pressed = input->pressedKeys;
    held = input->heldKeys;

    {
        u32 prevKeys = s_in.keys;

        pc_input_fps_read(&s_in.keys, &s_in.buttons, &s_in.dx, &s_in.dy, &s_in.wheel);
        s_in.pressed = s_in.keys & ~prevKeys;
    }
    s_tookInput = 1;

    if (!s_free) {
        if (want_fp(fs)) {
            remap_grid(fs, &pressed, &held);
            FieldInput_Update(input, fs, pressed, held);
        }
        return 0;
    }

    /* A script that walked the player (a trainer's approach, a cutscene)
     * left them somewhere else than this file last put them: start from
     * there, not from where they were. */
    {
        const VecFx32 *p = MapObject_GetPos(s_mover.obj);

        if (fabsf(from_fx(p->x) - s_mover.x) > 0.5f || fabsf(from_fx(p->z) - s_mover.z) > 0.5f
            || fabsf(from_fx(p->y) - s_mover.y) > 4.0f) {
            float yaw = s_mover.yaw, pitch = s_mover.pitch;

            mover_enter(fs, &s_mover);
            s_mover.yaw = yaw;
            s_mover.pitch = pitch;
        }
        MapObject_SetHeightCalculationDisabled(s_mover.obj, TRUE);
    }

    /* +use: whoever is within reach ahead, not only the tile ahead. */
    {
        int use = (s_in.pressed & FK_USE) != 0;

        if (!platrevamp_mod_on(PLATREVAMP_MOD_QUAKE) && (pressed & PAD_BUTTON_A))
            use = 1;
        if (use && talk_to_nearest(fs)) {
            FieldInput_Update(input, fs, 0, 0);
            return 1;
        }
    }

    {
        int tx = s_mover.tileX, tz = s_mover.tileZ;

        pushDir = free_step(fs, &s_mover, pressed, held, want_fp(fs));
        stepped = (tx != s_mover.tileX || tz != s_mover.tileZ);
        /* A script may have pointed the loader at the camera or the player
         * while it ran (scrcmd.c's camera pans): take it back. */
        if (s_wasIdle)
            proxy_attach(fs, &s_mover);
        s_wasIdle = 0;
        proxy_step(&s_mover);
    }
    if (platrevamp_mod_on(PLATREVAMP_MOD_QUAKE))
        platrevamp_quake_frame(fs, pressed, held);

    keep = PAD_BUTTON_X | PAD_BUTTON_START;
    if (!platrevamp_mod_on(PLATREVAMP_MOD_QUAKE))
        keep |= PAD_BUTTON_A | PAD_BUTTON_Y;
    pressed &= keep;
    held &= keep;
    /* E is +use: the engine's own A, to talk to whoever is in front. */
    if (s_in.pressed & FK_USE) {
        pressed |= PAD_BUTTON_A;
        held |= PAD_BUTTON_A;
    }
    if (pushDir != DIR_NONE) {
        held |= dir_key(pushDir);
        pressed |= dir_key(pushDir);
    }
    FieldInput_Update(input, fs, pressed, held);
    /* A new tile is a step ended, as the grid's walk reports one: the
     * field then runs its own step checks -- coordinate triggers, step
     * warps, ledges and ice, poison, encounters, the daycare's count. */
    if (stepped) {
        input->movement = TRUE;
        input->endMovement = TRUE;
    }
    return 1;
}

/* ---- the camera hook ---------------------------------------------------- */

static void camera_save(Camera *cam)
{
    s_cam.saved = 1;
    s_cam.cam = cam;
    s_cam.perspective = cam->perspective;
    s_cam.up = cam->lookAt.up;
    s_cam.distance = cam->distance;
    s_cam.angle = cam->angle;
    s_cam.projection = cam->projection;
    s_cam.fovY = cam->fovY;
    s_cam.targetPos = cam->targetPos;
    if (cam->targetPos != NULL) {
        VEC_Subtract(&cam->lookAt.position, cam->targetPos, &s_cam.posOffset);
        VEC_Subtract(&cam->lookAt.target, cam->targetPos, &s_cam.tgtOffset);
    } else {
        s_cam.posOffset = cam->lookAt.position;
        s_cam.tgtOffset = cam->lookAt.target;
    }
}

static void camera_restore(FieldSystem *fs)
{
    Camera *cam = s_cam.cam;

    if (s_cam.hidden != NULL && fs != NULL && fs->playerAvatar != NULL
        && PlayerAvatar_GetMapObject(fs->playerAvatar) == s_cam.hidden)
        MapObject_SetHidden(s_cam.hidden, FALSE);
    s_cam.hidden = NULL;

    if (s_cam.saved && fs != NULL && cam == fs->camera && cam != NULL) {
        cam->perspective = s_cam.perspective;
        cam->lookAt.up = s_cam.up;
        cam->distance = s_cam.distance;
        cam->angle = s_cam.angle;
        cam->fovY = s_cam.fovY;
        cam->targetPos = s_cam.targetPos;
        if (s_cam.targetPos != NULL) {
            VEC_Add(s_cam.targetPos, &s_cam.posOffset, &cam->lookAt.position);
            VEC_Add(s_cam.targetPos, &s_cam.tgtOffset, &cam->lookAt.target);
            cam->prevTargetPos = *s_cam.targetPos;
        } else {
            cam->lookAt.position = s_cam.posOffset;
            cam->lookAt.target = s_cam.tgtOffset;
        }
        Camera_ComputeProjectionMatrix(s_cam.projection, cam);
    }
    s_cam.saved = 0;
    s_cam.cam = NULL;
    pc_gpu3d_two_sided(0);
    pc_gpu3d_stand_cards(0, 0, 0, 0, 4096);
}

/* What the window is asked for this frame: Escape as the menu key while any
 * mod is on, the keyboard while the free mover took this frame's input, and
 * the mouse with it in first person. A menu, a script or a battle takes the
 * input away from the field, and the keys and the pointer go back with it. */
static void want_input(FieldSystem *fs)
{
    unsigned flags = 0;
    int i;

    for (i = 0; i < PLATREVAMP_MOD_COUNT; i++) {
        if (platrevamp_mod_on(i))
            flags |= WANT_MODS;
    }
    if (s_tookInput && s_free) {
        flags |= WANT_KEYS;
        if (want_fp(fs))
            flags |= WANT_MOUSE;
    }
    /* While a script or a menu holds the field, the engine walks the player
     * and keeps them on its ground; the free mover takes over again, from
     * wherever that left them, on the next frame it has the input. */
    if (!s_tookInput && s_free && s_mover.live && s_mover.obj != NULL
        && PlayerAvatar_GetMapObject(fs->playerAvatar) == s_mover.obj) {
        MapObject_SetHeightCalculationDisabled(s_mover.obj, FALSE);
        s_wasIdle = 1;
    }
    s_tookInput = 0;
    pc_view_fps_want(flags);
}

/* Called by the field's 3D pass just before the view matrix is made. */
void platrevamp_fps_camera(FieldSystem *fs)
{
    Camera *cam;
    float ex, ey, ez, yaw, pitch = 0.0f;
    fvec3 f;
    MapObject *player;

    if (!platrevamp_dev_features())
        return;
    if (fs != NULL)
        want_input(fs);
    if (fs == NULL || !want_fp(fs) || fs->camera == NULL) {
        if (s_cam.saved)
            camera_restore(fs);
        return;
    }

    cam = fs->camera;
    if (!s_cam.saved || s_cam.cam != cam) {
        s_cam.saved = 0;
        s_cam.hidden = NULL;
        camera_save(cam);
        s_cam.gridYaw = dir_yaw(PlayerAvatar_GetFacingDir(fs->playerAvatar));
    }

    player = PlayerAvatar_GetMapObject(fs->playerAvatar);
    if (player == NULL)
        return;

    if (s_free && s_mover.live && s_mover.obj == player) {
        float speed = sqrtf(s_mover.vx * s_mover.vx + s_mover.vz * s_mover.vz);

        pitch = s_mover.pitch;
        ex = s_mover.x;
        ez = s_mover.z;
        /* cl_bob 0.02, by speed, the way V_CalcBob scales it. */
        ey = s_mover.y + EYE_HEIGHT + (s_mover.onGround ? sinf(s_mover.bob) * speed * 0.012f : 0.0f);
        yaw = s_mover.yaw;
        if (platrevamp_mod_on(PLATREVAMP_MOD_QUAKE) && platrevamp_quake_dead())
            ey = s_mover.y + 3.0f;  /* fallen over */
    } else {
        /* On the grid the position is the engine's, which glides between
         * tiles on its own; the yaw turns toward the facing over a few
         * frames rather than snapping. */
        const VecFx32 *p = MapObject_GetPos(player);
        float target = dir_yaw(PlayerAvatar_GetFacingDir(fs->playerAvatar));
        float d = target - s_cam.gridYaw;

        while (d > PI_F)
            d -= 2.0f * PI_F;
        while (d < -PI_F)
            d += 2.0f * PI_F;
        if (fabsf(d) < 0.3f)
            s_cam.gridYaw = target;
        else
            s_cam.gridYaw += d > 0 ? 0.3f : -0.3f;
        ex = from_fx(p->x);
        ey = from_fx(p->y) + EYE_HEIGHT;
        ez = from_fx(p->z);
        yaw = s_cam.gridYaw;
    }

    if (!MapObject_IsHidden(player)) {
        MapObject_SetHidden(player, TRUE);
        s_cam.hidden = player;
    }

    /* PLATREVAMP_FP_TWOSIDED=0 and PLATREVAMP_FP_CARDS=0 leave the map as the
     * cartridge draws it, to tell what these two change. */
    {
        const char *ts = platrevamp_dev_env("PLATREVAMP_FP_TWOSIDED");
        const char *cs = platrevamp_dev_env("PLATREVAMP_FP_CARDS");

        pc_gpu3d_two_sided(!(ts != NULL && ts[0] == '0'));
        /* Outdoors only: a room's see-through cards are plants and
         * ornaments drawn for its own fixed camera, and stood up they
         * stretch; the leant-back trees and fences are the outdoors'. */
        pc_gpu3d_stand_cards(!(cs != NULL && cs[0] == '0') && MapHeader_IsOutdoors(fs->location->mapHeaderID),
                             (s32)(sinf(yaw) * 4096.0f),
                             (s32)(cosf(yaw) * 4096.0f), (s32)(sinf(pitch) * 4096.0f),
                             (s32)(cosf(pitch) * 4096.0f));
    }
    s_cam.eye[0] = ex;
    s_cam.eye[1] = ey;
    s_cam.eye[2] = ez;
    s_cam.yaw = yaw;
    s_cam.pitch = pitch;
    platrevamp_fps_forward(yaw, pitch, &f);
    cam->targetPos = NULL;
    cam->lookAt.position.x = to_fx(ex);
    cam->lookAt.position.y = to_fx(ey);
    cam->lookAt.position.z = to_fx(ez);
    cam->lookAt.target.x = to_fx(ex + f.x * 16.0f);
    cam->lookAt.target.y = to_fx(ey + f.y * 16.0f);
    cam->lookAt.target.z = to_fx(ez + f.z * 16.0f);
    cam->lookAt.up.x = 0;
    cam->lookAt.up.y = FX32_ONE;
    cam->lookAt.up.z = 0;

    /* A 90-degree Quake view across a widened window is ~37 degrees above
     * and below the middle; the far plane takes in the four loaded blocks. */
    cam->fovY = 0x1A00;
    cam->perspective.sinFovY = FX_SinIdx(cam->fovY);
    cam->perspective.cosFovY = FX_CosIdx(cam->fovY);
    cam->perspective.nearClip = FX32_ONE * 2;
    cam->perspective.farClip = FX32_ONE * 1024;
    Camera_ComputeProjectionMatrix(CAMERA_PROJECTION_PERSPECTIVE, cam);
}

/* ---- the sky ------------------------------------------------------------ */

/* The cartridge has no sky: its camera never looks up far enough to need
 * one. This one is invented, and kept to the game's own clock: a gradient
 * by the hour, the sun crossing east to south to west, the moon and stars
 * by night, a few clouds drifting east, and a hazy ring of far mountains --
 * Coronet, say -- on the horizon. All of it sits at the far end of the
 * depth range or close to it, so the map covers it wherever the map is. */

typedef struct {
    float hour;
    u8 zen[3], hor[3];
} SkyKey;

static const SkyKey SKY_KEYS[] = {
    { 0.0f, { 1, 2, 6 }, { 4, 5, 11 } },
    { 4.5f, { 1, 2, 6 }, { 4, 5, 11 } },
    { 6.0f, { 8, 10, 20 }, { 31, 18, 10 } },
    { 8.0f, { 9, 14, 27 }, { 22, 26, 31 } },
    { 16.5f, { 9, 14, 27 }, { 22, 26, 31 } },
    { 18.5f, { 10, 7, 18 }, { 31, 13, 6 } },
    { 20.5f, { 1, 2, 6 }, { 4, 5, 11 } },
    { 24.0f, { 1, 2, 6 }, { 4, 5, 11 } },
};

static GXRgb sky_mix(const u8 *a, const u8 *b, float t)
{
    return (GXRgb)GX_RGB((int)(a[0] + (b[0] - a[0]) * t), (int)(a[1] + (b[1] - a[1]) * t),
                         (int)(a[2] + (b[2] - a[2]) * t));
}

static float sky_hour(void)
{
    return (float)GetSecondsSinceMidnight() / 3600.0f;
}

static void sky_colours(float h, GXRgb *zen, GXRgb *hor)
{
    int i;

    for (i = 0; i + 1 < (int)(sizeof SKY_KEYS / sizeof SKY_KEYS[0]); i++) {
        if (h >= SKY_KEYS[i].hour && h <= SKY_KEYS[i + 1].hour) {
            float t = (h - SKY_KEYS[i].hour) / (SKY_KEYS[i + 1].hour - SKY_KEYS[i].hour);

            *zen = sky_mix(SKY_KEYS[i].zen, SKY_KEYS[i + 1].zen, t);
            *hor = sky_mix(SKY_KEYS[i].hor, SKY_KEYS[i + 1].hor, t);
            return;
        }
    }
    *zen = GX_RGB(9, 14, 27);
    *hor = GX_RGB(22, 26, 31);
}

/* A point on the sky dome `dist` from the eye, by compass bearing (0 north,
 * turning east) and elevation. */
static void sky_point(float bearing, float elev, float dist, float *x, float *y, float *z)
{
    *x = s_cam.eye[0] + sinf(bearing) * cosf(elev) * dist;
    *y = s_cam.eye[1] + sinf(elev) * dist;
    *z = s_cam.eye[2] - cosf(bearing) * cosf(elev) * dist;
}

static float hash01(u32 n)
{
    n = (n ^ 61u) ^ (n >> 16);
    n *= 9u;
    n ^= n >> 4;
    n *= 0x27d4eb2du;
    n ^= n >> 15;
    return (float)(n & 0xFFFF) / 65535.0f;
}

static void draw_sky(FieldSystem *fs)
{
    float h = sky_hour(), x, y, z, day;
    GXRgb zen, hor;
    int i;

    (void)fs;
    sky_colours(h, &zen, &hor);
    /* 0 at night, 1 by day, ramping through dawn and dusk. */
    day = h < 5.0f || h > 20.5f ? 0.0f : (h < 7.0f ? (h - 5.0f) / 2.0f : (h > 18.5f ? (20.5f - h) / 2.0f : 1.0f));

    /* The horizon sits where the look puts it. */
    platrevamp_gfx_begin_screen();
    platrevamp_gfx_sky(zen, hor, -tanf(s_cam.pitch) / tanf(0x1A00 * PI_F / 32768.0f));
    platrevamp_gfx_end_screen();

    platrevamp_gfx_begin_world();

    /* Far mountains: a ring of hazy peaks a little above the horizon. */
    for (i = 0; i < 28; i++) {
        float b0 = (float)i / 28.0f * 2.0f * PI_F, b1 = (float)(i + 1) / 28.0f * 2.0f * PI_F;
        float peak = 0.05f + hash01((u32)i * 7u + 3u) * 0.07f;
        float x0, y0, z0, x1, y1, z1, xp, yp, zp;
        GXRgb c = (GXRgb)GX_RGB(((hor & 31) * 2 + 6) / 4, (((hor >> 5) & 31) * 2 + 8) / 4,
                                (((hor >> 10) & 31) * 2 + 14) / 4);

        sky_point(b0, -0.02f, 950.0f, &x0, &y0, &z0);
        sky_point(b1, -0.02f, 950.0f, &x1, &y1, &z1);
        sky_point((b0 + b1) * 0.5f, peak, 950.0f, &xp, &yp, &zp);
        platrevamp_gfx_tri(x0, y0, z0, x1, y1, z1, xp, yp, zp, c, 31);
    }

    /* The sun's arc: east at six, south and highest at noon, west at
     * eighteen; the moon takes the other half of the day. */
    {
        float t = (h - 6.0f) / 12.0f;
        int isSun = t >= -0.05f && t <= 1.05f;
        float a = isSun ? t : (h < 6.0f ? (h + 6.0f) / 12.0f : (h - 18.0f) / 12.0f);
        float bearing = PI_F * 0.5f + a * PI_F;       /* east, through south, to west */
        float elev = sinf(a * PI_F) * 1.05f;

        if (elev > -0.05f) {
            sky_point(bearing, elev, 900.0f, &x, &y, &z);
            if (isSun) {
                platrevamp_gfx_sprite(x, y, z, 70.0f, s_cam.yaw, GX_RGB(31, 26, 14), 10);
                platrevamp_gfx_sprite(x, y, z, 32.0f, s_cam.yaw, GX_RGB(31, 31, 24), 31);
            } else {
                platrevamp_gfx_sprite(x, y, z, 40.0f, s_cam.yaw, GX_RGB(20, 22, 28), 8);
                platrevamp_gfx_sprite(x, y, z, 20.0f, s_cam.yaw, GX_RGB(28, 28, 26), 31);
            }
        }
    }

    /* Stars, fading in as the day goes. */
    if (day < 1.0f) {
        int alpha = (int)((1.0f - day) * 30.0f) + 1;

        for (i = 0; i < 48; i++) {
            float bearing = hash01((u32)i * 31u + 1u) * 2.0f * PI_F;
            float elev = 0.12f + hash01((u32)i * 17u + 5u) * 1.3f;

            sky_point(bearing, elev, 980.0f, &x, &y, &z);
            platrevamp_gfx_sprite(x, y, z, 1.6f + hash01((u32)i) * 1.6f, s_cam.yaw, GX_RGB(30, 30, 31), alpha);
        }
    }

    /* Clouds: puffs of three, drifting east a little over a degree a
     * minute of the day, lit by it. */
    {
        float drift = h * 0.6f;
        int lit = (int)(10.0f + day * 21.0f);

        for (i = 0; i < 10; i++) {
            float bearing = hash01((u32)i * 13u + 7u) * 2.0f * PI_F + drift;
            float elev = 0.16f + hash01((u32)i * 29u + 11u) * 0.35f;
            int k;

            for (k = 0; k < 3; k++) {
                sky_point(bearing + (k - 1) * 0.045f, elev + (k == 1 ? 0.025f : 0.0f), 860.0f, &x, &y, &z);
                platrevamp_gfx_sprite(x, y, z, k == 1 ? 46.0f : 34.0f, s_cam.yaw,
                                   GX_RGB(lit, lit, lit < 29 ? lit + 2 : 31), 18);
            }
        }
    }

    platrevamp_gfx_end_world();
}

/* The way a map object's frames should face, as this eye sees it: its real
 * facing turned by the bearing from the eye to it, so the overhead camera's
 * "faces the viewer" means this eye's. Read by the overworld sprite code
 * (patches/src/overlay005/ov5_021EB1A0.c); the engine's facing is not
 * changed. */
int platrevamp_fps_drawn_dir(MapObject *mapObj)
{
    int d = MapObject_GetFacingDir(mapObj);
    const VecFx32 *p;
    float dx, dz;

    if (!s_cam.saved || mapObj == s_cam.hidden)
        return d;
    p = MapObject_GetPos(mapObj);
    dx = from_fx(p->x) - s_cam.eye[0];
    dz = from_fx(p->z) - s_cam.eye[2];
    if (dx * dx + dz * dz < 1.0f)
        return d;
    return yaw_dir(dir_yaw(d) - atan2f(dx, -dz));
}

/* THE SIDES NOBODY BUILT. A building is modelled for the overhead camera:
 * its front, its roof, and nothing a camera south of it and above it cannot
 * see. From eye height and from behind, the missing back and sides are holes
 * straight through to the inside of the front wall. Each building prop gets a
 * plain box set just inside its own bounds: from the front the real walls and
 * roof cover it entirely, and from anywhere else it is the wall that was
 * never there. The colour is a plaster that sits with the field's houses. */
static void draw_back_walls(FieldSystem *fs)
{
    int i, n;

    platrevamp_props_gather(fs);
    n = platrevamp_props_count();
    platrevamp_gfx_begin_world();
    for (i = 0; i < n; i++) {
        float mn[3], mx[3], w, h, d;

        platrevamp_props_box(i, mn, mx);
        w = mx[0] - mn[0];
        h = mx[1] - mn[1];
        d = mx[2] - mn[2];
        if (w < 24.0f || d < 16.0f || h < 20.0f)
            continue;  /* a sign, a lamp, a bush: they are whole already */
        /* Walls to a little under the eaves, in from every side and well in
         * from the front: a building's bounds reach out over its doorstep,
         * and its real front wall stands somewhere behind them. Drawn only
         * for an eye behind or beside the building. */
        {
            float x0 = mn[0] + 3.0f, x1 = mx[0] - 3.0f, z0 = mn[2] + 4.0f, z1 = mx[2] - 18.0f;
            float y1 = mn[1] + h * 0.66f;

            if (z1 - z0 < 8.0f)
                continue;
            /* From in front, the front is all there is to see and it is
             * whole: no fill, which could only cover it. */
            if (s_cam.eye[2] > mx[2] - 2.0f)
                continue;
            /* Never around the eye: standing in a doorway is standing in
             * the bounds. */
            if (s_cam.eye[0] > x0 - 4.0f && s_cam.eye[0] < x1 + 4.0f && s_cam.eye[2] > z0 - 4.0f
                && s_cam.eye[2] < z1 + 4.0f && s_cam.eye[1] < y1 + 4.0f)
                continue;
            platrevamp_gfx_box((x0 + x1) * 0.5f, (mn[1] + y1) * 0.5f, (z0 + z1) * 0.5f, x1 - x0, y1 - mn[1],
                            z1 - z0, 0.0f, GX_RGB(22, 19, 16), GX_RGB(20, 17, 14), 31);
        }
    }
    platrevamp_gfx_end_world();
}

/* Called by the field's 3D pass after the billboards. */
void platrevamp_fps_draw(FieldSystem *fs)
{
    if (!platrevamp_dev_features() || fs == NULL || !field_ok(fs))
        return;
    /* Indoors the cartridge's black stands: a room has no sky. */
    if (s_cam.saved && s_cam.cam == fs->camera && MapHeader_IsOutdoors(fs->location->mapHeaderID))
        draw_sky(fs);
    if (s_cam.saved && s_cam.cam == fs->camera)
        draw_back_walls(fs);
    if (!platrevamp_mod_on(PLATREVAMP_MOD_QUAKE) || !s_free)
        return;
    platrevamp_quake_draw(fs);
    platrevamp_quake_draw_view(fs);
}

/* FieldMap_Exit, before anything is freed or saved: the field's camera and
 * map objects are about to go (a door, a battle, a screen that takes over).
 * The player is put back as the engine left them -- on a tile, visible, its
 * height its own -- because the save the exit writes holds that object; then
 * every pointer here is forgotten and the next field's first frame starts
 * over. */
void platrevamp_fps_field_leaving(FieldSystem *fs)
{
    if (platrevamp_dev_features())
        pc_view_fps_want(0);
    s_proxyOn = 0;
    platrevamp_quake_field_leaving();
    if (s_mover.live)
        mover_leave(fs, &s_mover);
    if (s_cam.hidden != NULL && fs != NULL && fs->playerAvatar != NULL
        && PlayerAvatar_GetMapObject(fs->playerAvatar) == s_cam.hidden)
        MapObject_SetHidden(s_cam.hidden, FALSE);
    s_mover.live = 0;
    s_mover.obj = NULL;
    s_free = 0;
    s_cam.saved = 0;
    s_cam.cam = NULL;
    s_cam.hidden = NULL;
    s_lastHeader = -1;
    pc_gpu3d_two_sided(0);
    pc_gpu3d_stand_cards(0, 0, 0, 0, 4096);
}

/* The depth pull the field gives its sprites (fieldmap.c's 3D pass): retail's
 * four units, or, while first person holds the camera, the same pull scaled
 * from retail's 150-unit near plane to this one's two. */
fx32 platrevamp_fps_billboard_bias(void)
{
    if (platrevamp_dev_features() && s_cam.saved)
        return FX32_ONE * 4 * 2 / 150;
    return 4 * FX32_ONE;
}
