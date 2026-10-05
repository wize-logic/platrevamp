/*
 * platrevamp_quake.c -- the joke mode: Quake, played in the Pokemon world.
 *
 * A development build's toy, off unless a tester turns it on (platrevamp_fps.c
 * says how) and offline only, because everything it does -- a dead NPC, a
 * house blown flat -- is something no server should be asked to keep. It
 * rides the other two mods: the player is the free mover (Quake's own walk,
 * platrevamp_fps.c) and the camera is at their eyes.
 *
 * WHAT IS QUAKE'S. The game rules are carried over from id's QuakeC rather
 * than invented: the eight weapons with their damage, spread, projectile
 * speeds and refire times (qw-qc/weapons.qc W_Attack, W_FireAxe,
 * W_FireShotgun, W_FireSuperShotgun, W_FireRocket, W_FireGrenade,
 * W_FireSpikes, W_FireLightning), the pickups and their amounts and caps
 * (items.qc), damage through armour and the knockback that makes a rocket
 * jump (combat.qc T_Damage, T_RadiusDamage), the weapon a player falls back
 * to (W_BestWeapon) and the order Y cycles through (W_CycleWeapon), and
 * vertical autoaim at sv_aim's 0.93 (sv_main.c PF_aim). Distances and speeds
 * go through PLATREVAMP_Q; times are Quake's seconds.
 *
 * WHAT IS THE POKEMON WORLD'S. There are no Quake maps or models here, and none
 * are shipped: the level is whatever map the player is standing in, the
 * monsters are its people, and the things to blow up are its own props. Every
 * shape this mode adds is a few flat-coloured polygons (platrevamp_fps_gfx.c).
 *
 *  - Pickups are dropped on random open tiles near the player each time a map
 *    is entered, and come back after Quake's deathmatch respawn times.
 *  - Every map object but the player can be shot: thirty health, a grunt's,
 *    and at zero it is gibbed -- deleted the way a script's removeobject
 *    deletes one, so it is back the next time the map is loaded.
 *  - Every standing prop (a house, a tree, a sign, a fence) has health by its
 *    size and is knocked down at zero: hidden, and the tiles under it opened
 *    to the free mover. Both are remembered by model and place for as long as
 *    the map is up, so a prop that is unloaded and loaded again stays down.
 *  - The player can die, from their own splash damage; A gets up again.
 *
 * Controls: A fires, Y changes weapon, B jumps, L/R strafe, the pad walks and
 * turns. X is still the menu.
 *
 * origin: port | id Software Quake (GPLv2 or later), ~/quake qw-qc/
 * weapons.qc, items.qc, combat.qc and WinQuake/sv_main.c. See
 * mmo/docs/ORIGINS.md.
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <nitro.h>
#include <nnsys.h>

#include "constants/map_object.h"
#include "constants/quadrant.h"
#include "field/field_system.h"
#include "overlay005/land_data.h"
#include "overlay005/map_prop.h"
#include "map_matrix.h"
#include "map_object.h"
#include "player_avatar.h"
#include "sound_playback.h"
#include "system.h"
#include "terrain_collision_manager.h"

#include "../../../include/endpoint.h"
#include "platrevamp_follow_internal.h"
#include "platrevamp_fps.h"
#include "platrevamp_quake_assets.h"
#include "platrevamp_quake_sound.h"

#define PI_F 3.14159265f
#define TILE 16.0f

/* ---- Quake's tables ---------------------------------------------------- */

enum {
    W_AXE = 0,
    W_SHOTGUN,
    W_SUPER_SHOTGUN,
    W_NAILGUN,
    W_SUPER_NAILGUN,
    W_GRENADE_LAUNCHER,
    W_ROCKET_LAUNCHER,
    W_LIGHTNING,
    W_COUNT
};

enum {
    AMMO_NONE = -1,
    AMMO_SHELLS = 0,
    AMMO_NAILS,
    AMMO_ROCKETS,
    AMMO_CELLS,
    AMMO_COUNT
};

typedef struct {
    const char *name;
    int ammo;
    float refire;      /* W_Attack's attack_finished */
    GXRgb color;
} QWeapon;

static const QWeapon WEAPONS[W_COUNT] = {
    { "Axe", AMMO_NONE, 0.5f, GX_RGB(20, 20, 22) },
    { "Shotgun", AMMO_SHELLS, 0.5f, GX_RGB(14, 9, 5) },
    { "Double-Barrelled Shotgun", AMMO_SHELLS, 0.7f, GX_RGB(18, 12, 6) },
    { "Nailgun", AMMO_NAILS, 0.1f, GX_RGB(16, 16, 18) },
    { "Super Nailgun", AMMO_NAILS, 0.1f, GX_RGB(22, 22, 25) },
    { "Grenade Launcher", AMMO_ROCKETS, 0.6f, GX_RGB(8, 14, 8) },
    { "Rocket Launcher", AMMO_ROCKETS, 0.8f, GX_RGB(18, 6, 4) },
    { "Thunderbolt", AMMO_CELLS, 0.1f, GX_RGB(10, 16, 28) },
};

/* items.qc: what a weapon pickup carries, and the caps (bound_other_ammo). */
static const int WEAPON_PICKUP_AMMO[W_COUNT] = { 0, 0, 5, 30, 30, 5, 5, 15 };
static const int AMMO_MAX[AMMO_COUNT] = { 100, 200, 100, 100 };
/* item_shells/spikes/rockets/cells, the small box. */
static const int AMMO_BOX[AMMO_COUNT] = { 20, 25, 5, 6 };
static const GXRgb AMMO_COLOR[AMMO_COUNT] = {
    GX_RGB(24, 8, 4), GX_RGB(18, 18, 20), GX_RGB(28, 12, 2), GX_RGB(8, 24, 31),
};

enum {
    ITEM_WEAPON = 0,  /* + weapon index */
    ITEM_AMMO = 16,   /* + ammo index */
    ITEM_HEALTH = 32,
    ITEM_MEGAHEALTH,
    ITEM_ARMOR1,
    ITEM_ARMOR2,
    ITEM_ARMOR3,
};

/* ---- state ---------------------------------------------------------------- */

#define MAX_ITEMS       14
#define MAX_MISSILES    48
#define MAX_PARTICLES   120
#define MAX_FLASHES     8
#define MAX_NPCS        64
#define MAX_PROPS       48
#define MAX_OPEN_TILES  512

#define NPC_HEALTH      30     /* monster_army */
#define NPC_HALF_WIDTH  6.0f
#define NPC_HEIGHT      22.0f
#define PLAYER_HEIGHT   (56.0f * PLATREVAMP_Q)
#define EYE_HEIGHT      (46.0f * PLATREVAMP_Q)

typedef struct {
    int type;
    float x, y, z;
    int active;
    float respawnAt;
} QItem;

enum { MISSILE_ROCKET = 1, MISSILE_GRENADE, MISSILE_NAIL, MISSILE_SUPERNAIL };

typedef struct {
    int kind;
    fvec3 p, v;
    float dieAt;
} QMissile;

typedef struct {
    fvec3 p, v;
    float life, maxLife;
    float size;
    GXRgb color;
    int gravity;
    int chunk;      /* a box rather than a quad: a gib; 1..3 is which */
    float spin;
} QParticle;

typedef struct {
    fvec3 p;
    float t;
} QFlash;

typedef struct {
    MapObject *obj;
    int hp;
} QNpc;

typedef struct {
    int modelID;
    int wx, wz;      /* world position, whole units: the key */
    int hp;
    int down;
} QProp;

typedef struct {
    int on;
    float time;

    int health;
    int armorvalue;
    float armortype;
    int armorTier;            /* 0 none, 1 green, 2 yellow, 3 red */
    u8 have[W_COUNT];
    int weapon;
    int ammo[AMMO_COUNT];
    float attackFinished;
    int dead;
    float deadAt;
    int frags;
    float painFinished;
    float faceAnim;           /* the pain face, until this time */
    char msg[48];             /* the notify line (sprint), and until when */
    float msgUntil;
    int wframe, wframeEnd;    /* the weapon in hand's frame, and its last */
    float wframeNext;
    int firing;               /* A held this frame */
    float lastBolt, boltSound;

    float dmgFlash;           /* the red cshift, 0..1 */
    float bonusFlash;         /* the gold one */
    float kick;               /* the weapon's recoil, view units */
    int muzzle;               /* frames of muzzle flash left */
    int beamFrames;
    fvec3 beamA, beamB;
    int nailSide;             /* W_FireSpikes' alternating ox */

    QItem items[MAX_ITEMS];
    QMissile missiles[MAX_MISSILES];
    QParticle particles[MAX_PARTICLES];
    QFlash flashes[MAX_FLASHES];
    QNpc npcs[MAX_NPCS];
    QProp props[MAX_PROPS];
    struct { s16 x, z; } open[MAX_OPEN_TILES];
    int openCount;
} QState;

static QState q;

static void damage_player(float dmg, const fvec3 *from, int knock);

/* ---- the player --------------------------------------------------------- */

/* CheatCommand, Quake's `impulse 9`: every weapon, the ammo for them, and the
 * rocket launcher in hand. A development build's door like the rest of this
 * mode: PLATREVAMP_QUAKE_IMPULSE9=1, read through platrevamp_dev_env. */
static void cheat_command(void)
{
    int w;

    q.ammo[AMMO_ROCKETS] = 100;
    q.ammo[AMMO_NAILS] = 200;
    q.ammo[AMMO_SHELLS] = 100;
    q.ammo[AMMO_CELLS] = 200;
    for (w = 0; w < W_COUNT; w++)
        q.have[w] = 1;
    q.weapon = W_ROCKET_LAUNCHER;
}

static void player_reset(void)
{
    q.health = 100;
    q.armorvalue = 0;
    q.armortype = 0;
    q.armorTier = 0;
    memset(q.have, 0, sizeof q.have);
    memset(q.ammo, 0, sizeof q.ammo);
    q.have[W_AXE] = 1;
    q.have[W_SHOTGUN] = 1;
    q.ammo[AMMO_SHELLS] = 25;
    q.weapon = W_SHOTGUN;
    q.dead = 0;
    q.attackFinished = 0;
    q.dmgFlash = 0;
    {
        const char *v = platrevamp_dev_env("PLATREVAMP_QUAKE_IMPULSE9");

        if (v != NULL && v[0] != '\0' && v[0] != '0')
            cheat_command();
    }
}

/* The free mover's report of the feet leaving and meeting the ground:
 * PlayerJump's sound, and PlayerPostThink's landing -- a fall faster than 650
 * hurts five. `vy` is the speed it came down at, in field units. */
void platrevamp_quake_jumped(void)
{
    if (q.on && !q.dead)
        platrevamp_qsound(QS_JUMP, NULL, 0);
}

void platrevamp_quake_landed(float vy)
{
    float qv = vy / PLATREVAMP_Q;

    if (!q.on || q.dead || qv > -300.0f)
        return;
    if (qv < -650.0f) {
        damage_player(5.0f, NULL, 0);
        platrevamp_qsound(QS_LAND, NULL, SEQ_SE_DP_DANSA_sseq);
    } else {
        platrevamp_qsound(QS_LAND, NULL, 0);
    }
}

int platrevamp_quake_dead(void)
{
    return q.on && q.dead;
}

static int has_ammo(int w)
{
    int a = WEAPONS[w].ammo;

    if (a == AMMO_NONE)
        return 1;
    if (w == W_SUPER_SHOTGUN)
        return q.ammo[a] >= 1;
    return q.ammo[a] >= 1;
}

/* W_BestWeapon: what a player out of ammo is handed. */
static int best_weapon(void)
{
    if (q.have[W_LIGHTNING] && q.ammo[AMMO_CELLS] >= 1)
        return W_LIGHTNING;
    if (q.have[W_SUPER_NAILGUN] && q.ammo[AMMO_NAILS] >= 2)
        return W_SUPER_NAILGUN;
    if (q.have[W_SUPER_SHOTGUN] && q.ammo[AMMO_SHELLS] >= 2)
        return W_SUPER_SHOTGUN;
    if (q.have[W_NAILGUN] && q.ammo[AMMO_NAILS] >= 1)
        return W_NAILGUN;
    if (q.have[W_SHOTGUN] && q.ammo[AMMO_SHELLS] >= 1)
        return W_SHOTGUN;
    return W_AXE;
}

/* sprint: one line at the top of the screen for a few seconds. */
static void notify(const char *text)
{
    snprintf(q.msg, sizeof q.msg, "%s", text);
    q.msgUntil = q.time + 3.0f;
}

/* W_ChangeWeapon, for impulses 1 to 8: refused with Quake's own words when the
 * weapon is not held or there is nothing to fire from it. */
static void change_weapon(int w)
{
    if (w < 0 || w >= W_COUNT)
        return;
    if (!q.have[w]) {
        notify("no weapon.");
        return;
    }
    if (!has_ammo(w) || (w == W_SUPER_SHOTGUN && q.ammo[AMMO_SHELLS] < 2)) {
        notify("not enough ammo.");
        return;
    }
    if (q.weapon != w) {
        q.weapon = w;
        q.wframe = 0;
    }
}

/* CycleWeaponReverseCommand, impulse 12. */
static void cycle_weapon_reverse(void)
{
    int i, w = q.weapon;

    for (i = 0; i < W_COUNT; i++) {
        w = (w + W_COUNT - 1) % W_COUNT;
        if (q.have[w] && has_ammo(w)) {
            q.weapon = w;
            q.wframe = 0;
            return;
        }
    }
}

/* W_CycleWeapon: the next weapon held with ammo for it. */
static void cycle_weapon(void)
{
    int i, w = q.weapon;

    for (i = 0; i < W_COUNT; i++) {
        w = (w + 1) % W_COUNT;
        if (q.have[w] && has_ammo(w)) {
            q.weapon = w;
            Sound_PlayEffect(SEQ_SE_DP_SELECT5_sseq);
            return;
        }
    }
}

/* ---- the world, as Quake traces it ------------------------------------------ */

enum { HIT_NONE = 0, HIT_WORLD, HIT_NPC, HIT_PROP, HIT_PLAYER };

typedef struct {
    int kind;
    float dist;
    fvec3 end;
    MapObject *obj;
    MapProp *prop;
    int propKey;      /* index into q.props once registered, else -1 */
    int modelID;
    int wx, wz;
} QTrace;

typedef struct {
    MapProp *prop;
    float min[3], max[3];
    int wx, wz;
} PropBox;

#define MAX_PROP_BOXES (QUADRANT_COUNT * MAX_LOADED_MAP_PROPS)
static PropBox s_boxes[MAX_PROP_BOXES];
static int s_boxCount;

static float fxf(fx32 v)
{
    return (float)v / (float)FX32_ONE;
}

/* Every standing prop of the loaded blocks, as a world box: the model's own
 * bounding box (the one GFXBoxTest culls it by), moved and scaled the way
 * MapPropManager_Render places it, which applies no rotation. Flat props --
 * rugs, paving, a shadow -- have nothing to knock down and are left out. */
void platrevamp_props_gather(FieldSystem *fs)
{
    int quad, i, width;

    s_boxCount = 0;
    if (fs->landDataMan == NULL || fs->mapMatrix == NULL)
        return;
    width = MapMatrix_GetWidth(fs->mapMatrix);
    for (quad = 0; quad < QUADRANT_COUNT; quad++) {
        MapPropManager *man = NULL;
        VecFx32 origin;
        int index;

        LandDataManager_GetLoadedMapPropManager((u8)quad, fs->landDataMan, &man);
        if (man == NULL)
            continue;
        index = LandDataManager_GetLoadedMapMatrixIndex(fs->landDataMan, (u8)quad);
        if (index < 0)
            continue;
        TerrainCollisionManager_GetMapAbsoluteOrigin(index, width, &origin);
        for (i = 0; i < MAX_LOADED_MAP_PROPS; i++) {
            MapProp *prop = MapPropManager_GetLoadedProp(man, (u8)i);
            const NNSG3dResMdlInfo *info;
            float bs, sx, sy, sz, px, py, pz;
            PropBox *b;

            if (prop == NULL || !prop->loaded || prop->hidden || prop->model == NULL)
                continue;
            if (s_boxCount >= MAX_PROP_BOXES)
                return;
            info = &prop->model->info;
            bs = fxf(info->boxPosScale);
            sx = fxf(prop->scale.x);
            sy = fxf(prop->scale.y);
            sz = fxf(prop->scale.z);
            if (sx == 0 && sy == 0 && sz == 0)
                sx = sy = sz = 1;
            if ((float)info->boxH / 4096.0f * bs * sy < 3.0f)
                continue;
            px = fxf(prop->position.x + origin.x);
            py = fxf(prop->position.y);
            pz = fxf(prop->position.z + origin.z);
            b = &s_boxes[s_boxCount++];
            b->prop = prop;
            b->min[0] = px + (float)info->boxX / 4096.0f * bs * sx;
            b->min[1] = py + (float)info->boxY / 4096.0f * bs * sy;
            b->min[2] = pz + (float)info->boxZ / 4096.0f * bs * sz;
            b->max[0] = b->min[0] + (float)info->boxW / 4096.0f * bs * sx;
            b->max[1] = b->min[1] + (float)info->boxH / 4096.0f * bs * sy;
            b->max[2] = b->min[2] + (float)info->boxD / 4096.0f * bs * sz;
            b->wx = (int)px;
            b->wz = (int)pz;
        }
    }
}

/* The boxes as gathered, for the first-person back walls (platrevamp_fps.c). */
int platrevamp_props_count(void)
{
    return s_boxCount;
}

void platrevamp_props_box(int i, float *mn, float *mx)
{
    int k;

    for (k = 0; k < 3; k++) {
        mn[k] = s_boxes[i].min[k];
        mx[k] = s_boxes[i].max[k];
    }
}

/* The slab test: where along `dir` from `o` the ray enters the box, if it
 * does within `maxd`. */
static int ray_box(const fvec3 *o, const fvec3 *d, const float *mn, const float *mx,
                   float maxd, float *hit)
{
    float o3[3] = { o->x, o->y, o->z }, d3[3] = { d->x, d->y, d->z };
    float tmin = 0.0f, tmax = maxd;
    int i;

    for (i = 0; i < 3; i++) {
        if (fabsf(d3[i]) < 1e-6f) {
            if (o3[i] < mn[i] || o3[i] > mx[i])
                return 0;
        } else {
            float t1 = (mn[i] - o3[i]) / d3[i];
            float t2 = (mx[i] - o3[i]) / d3[i];

            if (t1 > t2) {
                float t = t1;
                t1 = t2;
                t2 = t;
            }
            if (t1 > tmin)
                tmin = t1;
            if (t2 < tmax)
                tmax = t2;
            if (tmin > tmax)
                return 0;
        }
    }
    *hit = tmin;
    return 1;
}

static void npc_box(MapObject *obj, float *mn, float *mx)
{
    const VecFx32 *p = MapObject_GetPos(obj);

    mn[0] = fxf(p->x) - NPC_HALF_WIDTH;
    mn[1] = fxf(p->y);
    mn[2] = fxf(p->z) - NPC_HALF_WIDTH;
    mx[0] = fxf(p->x) + NPC_HALF_WIDTH;
    mx[1] = fxf(p->y) + NPC_HEIGHT;
    mx[2] = fxf(p->z) + NPC_HALF_WIDTH;
}

/* A map object that can be shot: anybody but the player, shown. */
static int shootable(FieldSystem *fs, MapObject *obj)
{
    return obj != PlayerAvatar_GetMapObject(fs->playerAvatar)
        && !MapObject_CheckStatus(obj, MAP_OBJ_STATUS_HIDE);
}

/* The world proper: a solid tile stands as a wall a little over a person's
 * height above its own ground, and the ground is the field's own height. */
static int world_solid(FieldSystem *fs, float x, float y, float z)
{
    int tx = (int)floorf(x / TILE), tz = (int)floorf(z / TILE);

    if (y < platrevamp_fps_ground(fs, x, z, y + 8.0f) - 0.5f)
        return 1;
    if (platrevamp_fps_solid_tile(fs, tx, tz)) {
        float g = platrevamp_fps_ground(fs, tx * TILE + 8.0f, tz * TILE + 8.0f, y + 8.0f);

        if (y < g + 28.0f)
            return 1;
    }
    return 0;
}

/* traceline(): the nearest of world, person and prop along a ray. */
static void trace(FieldSystem *fs, const fvec3 *o, const fvec3 *d, float maxd,
                  int withPlayer, QTrace *tr)
{
    MapObject *obj = NULL;
    int idx = 0, i;
    float best = maxd, t, step;

    memset(tr, 0, sizeof *tr);
    tr->kind = HIT_NONE;
    tr->propKey = -1;

    while (MapObjectMan_FindObjectWithStatus(fs->mapObjMan, &obj, &idx, MAP_OBJ_STATUS_0)) {
        float mn[3], mx[3];

        if (!shootable(fs, obj))
            continue;
        npc_box(obj, mn, mx);
        if (ray_box(o, d, mn, mx, best, &t) && t < best) {
            best = t;
            tr->kind = HIT_NPC;
            tr->obj = obj;
        }
    }
    for (i = 0; i < s_boxCount; i++) {
        if (ray_box(o, d, s_boxes[i].min, s_boxes[i].max, best, &t) && t < best) {
            best = t;
            tr->kind = HIT_PROP;
            tr->prop = s_boxes[i].prop;
            tr->modelID = s_boxes[i].prop->modelID;
            tr->wx = s_boxes[i].wx;
            tr->wz = s_boxes[i].wz;
        }
    }
    if (withPlayer) {
        PlatrevampMover *m = platrevamp_fps_mover();
        float mn[3] = { m->x - 6, m->y, m->z - 6 }, mx[3] = { m->x + 6, m->y + PLAYER_HEIGHT, m->z + 6 };

        if (ray_box(o, d, mn, mx, best, &t) && t < best) {
            best = t;
            tr->kind = HIT_PLAYER;
        }
    }

    /* The world, marched: four units a step is a quarter tile. */
    step = 4.0f;
    for (t = 0.0f; t < best; t += step) {
        if (world_solid(fs, o->x + d->x * t, o->y + d->y * t, o->z + d->z * t)) {
            best = t > step ? t - step * 0.5f : t;
            tr->kind = HIT_WORLD;
            break;
        }
    }

    tr->dist = best;
    tr->end.x = o->x + d->x * best;
    tr->end.y = o->y + d->y * best;
    tr->end.z = o->z + d->z * best;
}

/* ---- effects ------------------------------------------------------------- */

static QParticle *new_particle(void)
{
    int i, oldest = 0;

    for (i = 0; i < MAX_PARTICLES; i++) {
        if (q.particles[i].life <= 0)
            return &q.particles[i];
        if (q.particles[i].life < q.particles[oldest].life)
            oldest = i;
    }
    return &q.particles[oldest];
}

static void spray(const fvec3 *p, int n, float speed, float size, GXRgb c1, GXRgb c2,
                  int gravity, int chunk, float life)
{
    int i;

    for (i = 0; i < n; i++) {
        QParticle *pt = new_particle();

        pt->p = *p;
        pt->v.x = platrevamp_crand() * speed;
        pt->v.y = platrevamp_frand() * speed * (gravity ? 1.2f : 1.0f);
        pt->v.z = platrevamp_crand() * speed;
        pt->maxLife = pt->life = life * (0.6f + platrevamp_frand() * 0.6f);
        pt->size = size * (0.6f + platrevamp_frand() * 0.8f);
        pt->color = (i & 1) ? c1 : c2;
        pt->gravity = gravity;
        pt->chunk = chunk ? 1 + (i % 3) : 0;
        pt->spin = platrevamp_frand() * 6.28f;
    }
}

static void explosion_fx(const fvec3 *p)
{
    int i;

    for (i = 0; i < MAX_FLASHES; i++) {
        if (q.flashes[i].t <= 0) {
            q.flashes[i].p = *p;
            q.flashes[i].t = 0.5f;
            break;
        }
    }
    /* R_ParticleExplosion: a burst of 1024 in the source; a few dozen here. */
    spray(p, 26, 90.0f, 1.4f, GX_RGB(31, 24, 4), GX_RGB(31, 12, 2), 0, 0, 0.6f);
    spray(p, 8, 50.0f, 2.2f, GX_RGB(8, 8, 8), GX_RGB(14, 13, 12), 0, 0, 1.0f);
    platrevamp_qsound(QS_EXPLODE, p, SEQ_SE_DP_W153_sseq);
}

static void blood_fx(const fvec3 *p, int n)
{
    spray(p, n, 30.0f, 0.9f, GX_RGB(24, 0, 0), GX_RGB(16, 0, 0), 1, 0, 0.6f);
}

static void spark_fx(const fvec3 *p)
{
    spray(p, 3, 25.0f, 0.6f, GX_RGB(31, 28, 10), GX_RGB(31, 20, 4), 1, 0, 0.3f);
}

/* ---- damage -------------------------------------------------------------- */

static QNpc *npc_slot(MapObject *obj)
{
    int i, freeSlot = -1;

    for (i = 0; i < MAX_NPCS; i++) {
        if (q.npcs[i].obj == obj)
            return &q.npcs[i];
        if (q.npcs[i].obj == NULL && freeSlot < 0)
            freeSlot = i;
    }
    if (freeSlot < 0)
        return NULL;
    q.npcs[freeSlot].obj = obj;
    q.npcs[freeSlot].hp = NPC_HEALTH;
    return &q.npcs[freeSlot];
}

static void kill_npc(FieldSystem *fs, QNpc *n)
{
    MapObject *obj = n->obj;
    float mn[3], mx[3];
    fvec3 c;

    npc_box(obj, mn, mx);
    c.x = (mn[0] + mx[0]) * 0.5f;
    c.y = (mn[1] + mx[1]) * 0.5f;
    c.z = (mn[2] + mx[2]) * 0.5f;
    /* ThrowGib: the meat, and the blood. */
    spray(&c, 10, 70.0f, 1.6f, GX_RGB(20, 2, 2), GX_RGB(26, 10, 8), 1, 1, 2.0f);
    blood_fx(&c, 14);
    platrevamp_qsound(QS_UDEATH, &c, SEQ_SE_DP_W120_sseq);
    q.frags++;
    n->obj = NULL;

    /* The follower is held by pointer in platrevamp_follow.c; it is put out of
     * sight rather than freed under it. Everyone else goes the way a script's
     * removeobject sends them, and the map brings them back. */
    if (MapObject_GetLocalID(obj) == PLATREVAMP_FOLLOW_ID) {
        MapObject_SetHidden(obj, TRUE);
        return;
    }
    (void)fs;
    MapObject_Delete(obj);
}

static QProp *prop_slot(int modelID, int wx, int wz, float volume)
{
    int i, freeSlot = -1;

    for (i = 0; i < MAX_PROPS; i++) {
        QProp *p = &q.props[i];

        if (p->hp != 0 || p->down) {
            if (p->modelID == modelID && p->wx == wx && p->wz == wz)
                return p;
        } else if (freeSlot < 0) {
            freeSlot = i;
        }
    }
    if (freeSlot < 0)
        return NULL;
    q.props[freeSlot].modelID = modelID;
    q.props[freeSlot].wx = wx;
    q.props[freeSlot].wz = wz;
    q.props[freeSlot].down = 0;
    /* A tree is a few shots, a house a few rockets. */
    q.props[freeSlot].hp = (int)(volume / 120.0f);
    if (q.props[freeSlot].hp < 40)
        q.props[freeSlot].hp = 40;
    if (q.props[freeSlot].hp > 600)
        q.props[freeSlot].hp = 600;
    return &q.props[freeSlot];
}

static PropBox *box_of(MapProp *prop)
{
    int i;

    for (i = 0; i < s_boxCount; i++) {
        if (s_boxes[i].prop == prop)
            return &s_boxes[i];
    }
    return NULL;
}

static void open_tiles(const PropBox *b)
{
    int x, z;
    int x0 = (int)floorf((b->min[0] + 1.0f) / TILE), x1 = (int)floorf((b->max[0] - 1.0f) / TILE);
    int z0 = (int)floorf((b->min[2] + 1.0f) / TILE), z1 = (int)floorf((b->max[2] - 1.0f) / TILE);

    for (x = x0; x <= x1; x++) {
        for (z = z0; z <= z1; z++) {
            if (q.openCount < MAX_OPEN_TILES) {
                q.open[q.openCount].x = (s16)x;
                q.open[q.openCount].z = (s16)z;
                q.openCount++;
            }
        }
    }
}

int platrevamp_quake_prop_passable(int tx, int tz)
{
    int i;

    for (i = 0; i < q.openCount; i++) {
        if (q.open[i].x == tx && q.open[i].z == tz)
            return 1;
    }
    return 0;
}

static void damage_prop(MapProp *prop, int dmg)
{
    PropBox *b = box_of(prop);
    QProp *p;
    float volume;

    if (b == NULL || dmg <= 0)
        return;
    volume = (b->max[0] - b->min[0]) * (b->max[1] - b->min[1]) * (b->max[2] - b->min[2]);
    p = prop_slot(prop->modelID, b->wx, b->wz, volume);
    if (p == NULL || p->down)
        return;
    p->hp -= dmg;
    if (p->hp > 0)
        return;
    p->hp = 0;
    p->down = 1;
    MapProp_SetHidden(prop, TRUE);
    open_tiles(b);
    {
        fvec3 c = { (b->min[0] + b->max[0]) * 0.5f, b->min[1] + 6.0f, (b->min[2] + b->max[2]) * 0.5f };

        explosion_fx(&c);
        spray(&c, 16, 80.0f, 2.4f, GX_RGB(16, 12, 8), GX_RGB(10, 14, 8), 1, 1, 2.2f);
    }
    printf("platrevamp: quake: prop %d at (%d,%d) knocked down\n", prop->modelID, b->wx, b->wz);
}

/* Keep what was knocked down, down: the blocks reload their props as the
 * player crosses the map, and a reloaded prop is a fresh MapProp. */
static void keep_props_down(void)
{
    int i, j;

    for (i = 0; i < s_boxCount; i++) {
        MapProp *prop = s_boxes[i].prop;

        for (j = 0; j < MAX_PROPS; j++) {
            if (q.props[j].down && q.props[j].modelID == prop->modelID
                && q.props[j].wx == s_boxes[i].wx && q.props[j].wz == s_boxes[i].wz) {
                MapProp_SetHidden(prop, TRUE);
                break;
            }
        }
    }
}

static void damage_player(float dmg, const fvec3 *from, int knock)
{
    PlatrevampMover *m = platrevamp_fps_mover();
    float save, take;

    if (q.dead || dmg <= 0)
        return;

    /* T_Damage: armour first. */
    save = ceilf(q.armortype * dmg);
    if (save >= q.armorvalue) {
        save = (float)q.armorvalue;
        q.armortype = 0;
        q.armorTier = 0;
    }
    q.armorvalue -= (int)save;
    take = ceilf(dmg - save);

    /* The momentum: dir * damage * 8, in Quake units a second. */
    if (knock && from != NULL) {
        float dx = m->x - from->x;
        float dy = (m->y + PLAYER_HEIGHT * 0.5f) - from->y;
        float dz = m->z - from->z;
        float l = sqrtf(dx * dx + dy * dy + dz * dz);

        if (l > 0.01f) {
            float k = dmg * 8.0f * PLATREVAMP_Q / l;

            platrevamp_fps_kick(dx * k, dy * k, dz * k);
        }
    }

    q.faceAnim = q.time + 0.2f;
    q.health -= (int)take;
    q.dmgFlash += take / 40.0f;
    if (q.dmgFlash > 0.8f)
        q.dmgFlash = 0.8f;
    if (q.health <= 0) {
        q.health = 0;
        q.dead = 1;
        q.deadAt = q.time;
        platrevamp_qsound(QS_DEATH1 + (int)(platrevamp_frand() * 5.0f) % 5, NULL, SEQ_SE_DP_W120_sseq);
        printf("platrevamp: quake: you died (%d kills)\n", q.frags);
    } else if (q.time >= q.painFinished) {
        /* PlayerPain: one cry every half second at most. */
        q.painFinished = q.time + 0.5f;
        platrevamp_qsound(QS_PAIN1 + (int)(platrevamp_frand() * 6.0f) % 6, NULL, SEQ_SE_DP_WALL_HIT_sseq);
    }
}

static void damage(FieldSystem *fs, const QTrace *tr, float dmg)
{
    switch (tr->kind) {
    case HIT_NPC: {
        QNpc *n = npc_slot(tr->obj);

        blood_fx(&tr->end, 3);
        if (n == NULL)
            return;
        n->hp -= (int)dmg;
        if (n->hp <= 0)
            kill_npc(fs, n);
        break;
    }
    case HIT_PROP:
        spark_fx(&tr->end);
        damage_prop(tr->prop, (int)dmg);
        break;
    case HIT_PLAYER:
        damage_player(dmg, &tr->end, 1);
        break;
    case HIT_WORLD:
        spark_fx(&tr->end);
        break;
    default:
        break;
    }
}

/* T_RadiusDamage: everything within damage+40 takes damage less half the
 * distance, the attacker half of that. `ignore` is the thing a rocket hit
 * directly, which has had its share. */
static void radius_damage(FieldSystem *fs, const fvec3 *p, float dmg, MapObject *ignore)
{
    PlatrevampMover *m = platrevamp_fps_mover();
    float reach = (dmg + 40.0f) * PLATREVAMP_Q;
    MapObject *obj = NULL;
    int idx = 0, i;

    /* People: gathered first, because a death deletes from the list. */
    {
        MapObject *hit[MAX_NPCS];
        float pts[MAX_NPCS];
        int n = 0;

        while (MapObjectMan_FindObjectWithStatus(fs->mapObjMan, &obj, &idx, MAP_OBJ_STATUS_0)) {
            float mn[3], mx[3], dx, dy, dz, d, points;

            if (obj == ignore || !shootable(fs, obj) || n >= MAX_NPCS)
                continue;
            npc_box(obj, mn, mx);
            dx = (mn[0] + mx[0]) * 0.5f - p->x;
            dy = (mn[1] + mx[1]) * 0.5f - p->y;
            dz = (mn[2] + mx[2]) * 0.5f - p->z;
            d = sqrtf(dx * dx + dy * dy + dz * dz);
            if (d > reach)
                continue;
            points = dmg - 0.5f * d / PLATREVAMP_Q;
            if (points > 0) {
                hit[n] = obj;
                pts[n] = points;
                n++;
            }
        }
        for (i = 0; i < n; i++) {
            QNpc *s = npc_slot(hit[i]);

            if (s == NULL)
                continue;
            s->hp -= (int)pts[i];
            if (s->hp <= 0)
                kill_npc(fs, s);
        }
    }

    /* Props: by the nearest point of the box. */
    for (i = 0; i < s_boxCount; i++) {
        PropBox *b = &s_boxes[i];
        float cx = p->x < b->min[0] ? b->min[0] : (p->x > b->max[0] ? b->max[0] : p->x);
        float cy = p->y < b->min[1] ? b->min[1] : (p->y > b->max[1] ? b->max[1] : p->y);
        float cz = p->z < b->min[2] ? b->min[2] : (p->z > b->max[2] ? b->max[2] : p->z);
        float dx = cx - p->x, dy = cy - p->y, dz = cz - p->z;
        float d = sqrtf(dx * dx + dy * dy + dz * dz), points;

        if (d > reach || b->prop->hidden)
            continue;
        points = dmg - 0.5f * d / PLATREVAMP_Q;
        if (points > 0)
            damage_prop(b->prop, (int)points);
    }

    /* The player, at half: the rocket jump. */
    {
        float dx = m->x - p->x, dy = m->y + PLAYER_HEIGHT * 0.5f - p->y, dz = m->z - p->z;
        float d = sqrtf(dx * dx + dy * dy + dz * dz), points;

        if (d <= reach) {
            points = (dmg - 0.5f * d / PLATREVAMP_Q) * 0.5f;
            if (points > 0)
                damage_player(points, p, 1);
        }
    }
}

/* ---- firing ------------------------------------------------------------------- */

/* PF_aim: the person nearest the crosshair within sv_aim's 0.93, and the
 * pitch that puts the shot through their middle. Only the vertical is
 * taken, as Quake takes it. */
static float autoaim(FieldSystem *fs, const fvec3 *eye, float yaw, float viewPitch)
{
    MapObject *obj = NULL;
    int idx = 0;
    float bestDot = 0.93f, pitch = viewPitch;
    fvec3 f;

    platrevamp_fps_forward(yaw, viewPitch, &f);
    while (MapObjectMan_FindObjectWithStatus(fs->mapObjMan, &obj, &idx, MAP_OBJ_STATUS_0)) {
        float mn[3], mx[3], dx, dy, dz, l, dot;

        if (!shootable(fs, obj))
            continue;
        npc_box(obj, mn, mx);
        dx = (mn[0] + mx[0]) * 0.5f - eye->x;
        dy = (mn[1] + mx[1]) * 0.5f - eye->y;
        dz = (mn[2] + mx[2]) * 0.5f - eye->z;
        l = sqrtf(dx * dx + dy * dy + dz * dz);
        if (l < 1.0f || l > 2048.0f * PLATREVAMP_Q)
            continue;
        dot = (dx * f.x + dy * f.y + dz * f.z) / l;
        if (dot > bestDot) {
            bestDot = dot;
            pitch = atan2f(dy, sqrtf(dx * dx + dz * dz));
        }
    }
    return pitch;
}

static void muzzle(const fvec3 *eye, float yaw, float pitch, fvec3 *org, fvec3 *dir)
{
    platrevamp_fps_forward(yaw, pitch, dir);
    /* origin + '0 0 16': six units under the eye, and a little ahead. */
    org->x = eye->x + dir->x * 2.0f;
    org->y = eye->y - 2.4f + dir->y * 2.0f;
    org->z = eye->z + dir->z * 2.0f;
}

/* FireBullets: `n` pellets of four, spread across the view. */
static void fire_bullets(FieldSystem *fs, const fvec3 *org, const fvec3 *dir, float yaw,
                         int n, float sx, float sy)
{
    fvec3 right = { cosf(yaw), 0.0f, sinf(yaw) };
    int i;

    for (i = 0; i < n; i++) {
        fvec3 d;
        QTrace tr;
        float cx = platrevamp_crand() * sx, cy = platrevamp_crand() * sy, l;

        d.x = dir->x + cx * right.x;
        d.y = dir->y + cy;
        d.z = dir->z + cx * right.z;
        l = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
        d.x /= l;
        d.y /= l;
        d.z /= l;
        trace(fs, org, &d, 2048.0f * PLATREVAMP_Q * 0.6f, 0, &tr);
        damage(fs, &tr, 4.0f);
    }
}

static void launch(int kind, const fvec3 *org, const fvec3 *v, float life)
{
    int i;

    for (i = 0; i < MAX_MISSILES; i++) {
        if (q.missiles[i].kind == 0) {
            q.missiles[i].kind = kind;
            q.missiles[i].p = *org;
            q.missiles[i].v = *v;
            q.missiles[i].dieAt = q.time + life;
            return;
        }
    }
}

static void use_ammo(int n)
{
    int a = WEAPONS[q.weapon].ammo;

    if (a == AMMO_NONE)
        return;
    q.ammo[a] -= n;
    if (q.ammo[a] < 0)
        q.ammo[a] = 0;
}

/* player.qc's weapon frames: one every tenth of a second. The axe swings one
 * of two ways; the nailguns and the thunderbolt loop while the trigger is
 * held; everything else plays its six and rests. */
static void weapon_anim_start(void)
{
    switch (q.weapon) {
    case W_AXE:
        q.wframe = platrevamp_frand() < 0.5f ? 1 : 5;
        q.wframeEnd = q.wframe + 3;
        break;
    case W_NAILGUN:
    case W_SUPER_NAILGUN:
        if (q.wframe == 0)
            q.wframe = 1;
        q.wframeEnd = 8;
        return;
    case W_LIGHTNING:
        if (q.wframe == 0)
            q.wframe = 1;
        q.wframeEnd = 4;
        return;
    default:
        q.wframe = 1;
        q.wframeEnd = 6;
        break;
    }
    q.wframeNext = q.time + 0.1f;
}

static void weapon_anim_tick(void)
{
    int loops = q.weapon == W_NAILGUN || q.weapon == W_SUPER_NAILGUN || q.weapon == W_LIGHTNING;

    if (q.wframe == 0 || q.time < q.wframeNext)
        return;
    q.wframeNext = q.time + 0.1f;
    q.wframe++;
    if (q.wframe > q.wframeEnd)
        q.wframe = (loops && q.firing) ? 1 : 0;
    if (loops && !q.firing)
        q.wframe = 0;
}

static void attack(FieldSystem *fs)
{
    PlatrevampMover *m = platrevamp_fps_mover();
    fvec3 eye = { m->x, m->y + EYE_HEIGHT, m->z }, org, dir, v;
    float pitch = autoaim(fs, &eye, m->yaw, m->pitch);
    QTrace tr;

    if (!has_ammo(q.weapon)) {
        q.weapon = best_weapon();
        return;
    }
    q.attackFinished = q.time + WEAPONS[q.weapon].refire;
    muzzle(&eye, m->yaw, pitch, &org, &dir);
    weapon_anim_start();

    switch (q.weapon) {
    case W_AXE:
        /* W_FireAxe: 64 ahead, 20 damage. */
        trace(fs, &org, &dir, 64.0f * PLATREVAMP_Q, 0, &tr);
        platrevamp_qsound(QS_AXE_SWING, NULL, SEQ_SE_DP_W015_sseq);
        if (tr.kind != HIT_NONE) {
            damage(fs, &tr, 20.0f);
            platrevamp_qsound(tr.kind == HIT_NPC ? QS_AXE_FLESH : QS_AXE_WALL, &tr.end, 0);
        }
        q.kick = 3.0f;
        break;

    case W_SHOTGUN:
        use_ammo(1);
        fire_bullets(fs, &org, &dir, m->yaw, 6, 0.04f, 0.04f);
        platrevamp_qsound(QS_SHOTGUN, NULL, SEQ_SE_DP_W088_sseq);
        q.kick = 1.5f;
        q.muzzle = 2;
        break;

    case W_SUPER_SHOTGUN:
        if (q.ammo[AMMO_SHELLS] == 1) {
            use_ammo(1);
            fire_bullets(fs, &org, &dir, m->yaw, 6, 0.04f, 0.04f);
        } else {
            use_ammo(2);
            fire_bullets(fs, &org, &dir, m->yaw, 14, 0.14f, 0.08f);
        }
        platrevamp_qsound(QS_SUPER_SHOTGUN, NULL, SEQ_SE_DP_W088_sseq);
        q.kick = 2.5f;
        q.muzzle = 2;
        break;

    case W_NAILGUN:
    case W_SUPER_NAILGUN: {
        int super = q.weapon == W_SUPER_NAILGUN && q.ammo[AMMO_NAILS] >= 2;
        fvec3 o = org;

        use_ammo(super ? 2 : 1);
        if (!super) {
            /* W_FireSpikes alternates the barrel, four either side. */
            q.nailSide = !q.nailSide;
            o.x += cosf(m->yaw) * (q.nailSide ? 1.6f : -1.6f);
            o.z += sinf(m->yaw) * (q.nailSide ? 1.6f : -1.6f);
        }
        v.x = dir.x * 1000.0f * PLATREVAMP_Q;
        v.y = dir.y * 1000.0f * PLATREVAMP_Q;
        v.z = dir.z * 1000.0f * PLATREVAMP_Q;
        launch(super ? MISSILE_SUPERNAIL : MISSILE_NAIL, &o, &v, 6.0f);
        platrevamp_qsound(super ? QS_SUPER_NAILGUN : QS_NAILGUN, NULL, SEQ_SE_DP_W040_sseq);
        q.kick = 0.6f;
        q.muzzle = 1;
        break;
    }

    case W_GRENADE_LAUNCHER: {
        /* v_forward*600 + v_up*200, a little scatter, and 2.5 seconds. */
        float rs = platrevamp_crand() * 10.0f, us = platrevamp_crand() * 10.0f;

        use_ammo(1);
        v.x = (dir.x * 600.0f + cosf(m->yaw) * rs) * PLATREVAMP_Q;
        v.y = (dir.y * 600.0f + 200.0f + us) * PLATREVAMP_Q;
        v.z = (dir.z * 600.0f + sinf(m->yaw) * rs) * PLATREVAMP_Q;
        launch(MISSILE_GRENADE, &org, &v, 2.5f);
        platrevamp_qsound(QS_GRENADE, NULL, SEQ_SE_DP_W052_sseq);
        q.kick = 2.0f;
        break;
    }

    case W_ROCKET_LAUNCHER:
        use_ammo(1);
        v.x = dir.x * 1000.0f * PLATREVAMP_Q;
        v.y = dir.y * 1000.0f * PLATREVAMP_Q;
        v.z = dir.z * 1000.0f * PLATREVAMP_Q;
        launch(MISSILE_ROCKET, &org, &v, 5.0f);
        platrevamp_qsound(QS_ROCKET, NULL, SEQ_SE_PL_FIRE_sseq);
        q.kick = 3.0f;
        break;

    case W_LIGHTNING:
        /* W_FireLightning: 600 ahead, 30 a tenth of a second. */
        use_ammo(1);
        trace(fs, &org, &dir, 600.0f * PLATREVAMP_Q, 0, &tr);
        if (tr.kind != HIT_NONE)
            damage(fs, &tr, 30.0f);
        q.beamA = org;
        q.beamB = tr.end;
        q.beamFrames = 3;
        /* W_FireLightning: lstart as the trigger goes down, then lhit
         * every 0.6 seconds while it is held. */
        if (q.time - q.lastBolt > 0.25f) {
            platrevamp_qsound(QS_LSTART, NULL, SEQ_SE_DP_W085_sseq);
            q.boltSound = q.time + 0.6f;
        } else if (q.time >= q.boltSound) {
            platrevamp_qsound(QS_LHIT, NULL, SEQ_SE_DP_W085_sseq);
            q.boltSound = q.time + 0.6f;
        }
        q.lastBolt = q.time;
        q.kick = 0.3f;
        break;
    }

    if (!has_ammo(q.weapon))
        q.weapon = best_weapon();
}

/* ---- missiles -------------------------------------------------------------- */

static void missile_think(FieldSystem *fs, QMissile *ms)
{
    float dt = PLATREVAMP_FPS_DT, speed, dist;
    fvec3 dir;
    QTrace tr;

    if (ms->kind == MISSILE_GRENADE) {
        ms->v.y -= 800.0f * PLATREVAMP_Q * dt;
        if (q.time >= ms->dieAt) {
            /* GrenadeExplode */
            explosion_fx(&ms->p);
            radius_damage(fs, &ms->p, 120.0f, NULL);
            ms->kind = 0;
            return;
        }
    } else if (q.time >= ms->dieAt) {
        ms->kind = 0;
        return;
    }

    speed = sqrtf(ms->v.x * ms->v.x + ms->v.y * ms->v.y + ms->v.z * ms->v.z);
    if (speed < 0.01f)
        return;
    dist = speed * dt;
    dir.x = ms->v.x / speed;
    dir.y = ms->v.y / speed;
    dir.z = ms->v.z / speed;
    trace(fs, &ms->p, &dir, dist, 0, &tr);

    if (tr.kind == HIT_NONE) {
        ms->p = tr.end;
        /* A rocket's trail. */
        if (ms->kind == MISSILE_ROCKET) {
            QParticle *pt = new_particle();

            pt->p = ms->p;
            pt->v.x = pt->v.z = 0;
            pt->v.y = 4.0f;
            pt->maxLife = pt->life = 0.5f;
            pt->size = 1.2f;
            pt->color = (platrevamp_frand() < 0.5f) ? GX_RGB(14, 14, 14) : GX_RGB(31, 20, 4);
            pt->gravity = 0;
            pt->chunk = 0;
        }
        return;
    }

    switch (ms->kind) {
    case MISSILE_ROCKET: {
        /* T_MissileTouch: 100-120 to what it hit, then 120 around it, the
         * thing it hit excepted, from a point pulled back off the surface. */
        fvec3 at = { tr.end.x - dir.x * 2.0f, tr.end.y - dir.y * 2.0f, tr.end.z - dir.z * 2.0f };

        if (tr.kind == HIT_NPC || tr.kind == HIT_PROP)
            damage(fs, &tr, 100.0f + platrevamp_frand() * 20.0f);
        explosion_fx(&at);
        radius_damage(fs, &at, 120.0f, tr.kind == HIT_NPC ? NULL : NULL);
        ms->kind = 0;
        break;
    }
    case MISSILE_NAIL:
    case MISSILE_SUPERNAIL:
        /* spike_touch / superspike_touch: 9 and 18. */
        damage(fs, &tr, ms->kind == MISSILE_NAIL ? 9.0f : 18.0f);
        if (tr.kind == HIT_WORLD || tr.kind == HIT_PROP) {
            /* spike_touch: a tink, or one ricochet in three. */
            float r = platrevamp_frand();

            platrevamp_qsound(r < 0.7f ? QS_TINK : (r < 0.8f ? QS_RIC1 : (r < 0.9f ? QS_RIC2 : QS_RIC3)), &tr.end, 0);
        }
        ms->kind = 0;
        break;
    case MISSILE_GRENADE:
        if (tr.kind == HIT_NPC) {
            /* GrenadeTouch: a grenade that meets a monster goes off. */
            explosion_fx(&tr.end);
            radius_damage(fs, &tr.end, 120.0f, NULL);
            ms->kind = 0;
            break;
        }
        /* MOVETYPE_BOUNCE: off whatever it met, losing half. */
        ms->p.x = tr.end.x - dir.x * 1.0f;
        ms->p.y = tr.end.y - dir.y * 1.0f;
        ms->p.z = tr.end.z - dir.z * 1.0f;
        {
            float g = platrevamp_fps_ground(fs, ms->p.x, ms->p.z, ms->p.y + 8.0f);

            if (ms->p.y - g < 3.0f && ms->v.y < 0) {
                ms->v.y = -ms->v.y * 0.5f;
                ms->v.x *= 0.7f;
                ms->v.z *= 0.7f;
                if (ms->v.y < 15.0f)
                    ms->v.y = 0;
                if (ms->p.y < g + 0.5f)
                    ms->p.y = g + 0.5f;
            } else {
                ms->v.x = -ms->v.x * 0.5f;
                ms->v.z = -ms->v.z * 0.5f;
            }
        }
        platrevamp_qsound(QS_BOUNCE, &ms->p, SEQ_SE_DP_DANSA_sseq);
        break;
    }
}

/* ---- pickups -------------------------------------------------------------- */

static float item_respawn(int type)
{
    if (type < ITEM_AMMO)
        return 30.0f;          /* weapon_touch, deathmatch */
    if (type < ITEM_HEALTH)
        return 30.0f;
    if (type == ITEM_MEGAHEALTH)
        return 60.0f;
    return 20.0f;
}

static int pickup_sound(int type)
{
    if (type < ITEM_AMMO)
        return QS_WEAPON_PICKUP;
    if (type < ITEM_HEALTH)
        return QS_AMMO_PICKUP;
    if (type == ITEM_HEALTH)
        return QS_HEALTH;
    if (type == ITEM_MEGAHEALTH)
        return QS_MEGAHEALTH;
    return QS_ARMOR;
}

static int touch_item(QItem *it)
{
    int t = it->type;

    if (t < ITEM_AMMO) {
        int w = t - ITEM_WEAPON, a = WEAPONS[w].ammo, isNew = !q.have[w];

        q.have[w] = 1;
        if (a != AMMO_NONE) {
            q.ammo[a] += WEAPON_PICKUP_AMMO[w];
            if (q.ammo[a] > AMMO_MAX[a])
                q.ammo[a] = AMMO_MAX[a];
        }
        if (isNew)
            q.weapon = w;
        {
            char line[48];

            snprintf(line, sizeof line, "You got the %s", WEAPONS[w].name);
            notify(line);
        }
        return 1;
    }
    if (t < ITEM_HEALTH) {
        int a = t - ITEM_AMMO;

        if (q.ammo[a] >= AMMO_MAX[a])
            return 0;
        q.ammo[a] += AMMO_BOX[a];
        if (q.ammo[a] > AMMO_MAX[a])
            q.ammo[a] = AMMO_MAX[a];
        {
            static const char *const NAMES[AMMO_COUNT] = { "shells", "nails", "rockets", "cells" };
            char line[48];

            snprintf(line, sizeof line, "You got %d %s", AMMO_BOX[a], NAMES[a]);
            notify(line);
        }
        if (q.weapon == W_AXE)
            q.weapon = best_weapon();
        return 1;
    }
    switch (t) {
    case ITEM_HEALTH:
        if (q.health >= 100)
            return 0;
        q.health += 25;
        if (q.health > 100)
            q.health = 100;
        notify("You receive 25 health");
        return 1;
    case ITEM_MEGAHEALTH:
        if (q.health >= 250)
            return 0;
        q.health += 100;
        if (q.health > 250)
            q.health = 250;
        notify("You receive 100 health");
        return 1;
    default: {
        /* armor_touch: only a better total is taken. */
        static const float types[3] = { 0.3f, 0.6f, 0.8f };
        static const int values[3] = { 100, 150, 200 };
        int tier = t - ITEM_ARMOR1;

        if (q.armortype * q.armorvalue >= types[tier] * values[tier])
            return 0;
        q.armortype = types[tier];
        q.armorvalue = values[tier];
        q.armorTier = tier + 1;
        notify("You got armor");
        return 1;
    }
    }
}

/* What the map is seeded with: weapons first, the ammo they want, and the
 * means to stay alive. */
static int random_item_type(int slot)
{
    float r = platrevamp_frand();

    if (slot < 5)
        return ITEM_WEAPON + 2 + (int)(platrevamp_frand() * 6.0f) % 6;   /* SSG..LG */
    if (slot < 9)
        return ITEM_AMMO + (int)(r * AMMO_COUNT) % AMMO_COUNT;
    if (slot < 11)
        return ITEM_HEALTH;
    if (slot < 12)
        return r < 0.25f ? ITEM_MEGAHEALTH : ITEM_HEALTH;
    return ITEM_ARMOR1 + (r < 0.5f ? 0 : (r < 0.85f ? 1 : 2));
}

static void seed_items(FieldSystem *fs)
{
    PlatrevampMover *m = platrevamp_fps_mover();
    int i, tries;

    memset(q.items, 0, sizeof q.items);
    for (i = 0; i < MAX_ITEMS; i++) {
        QItem *it = &q.items[i];

        for (tries = 0; tries < 300; tries++) {
            int tx = m->tileX + (int)(platrevamp_crand() * 14.0f);
            int tz = m->tileZ + (int)(platrevamp_crand() * 14.0f);
            float x = tx * TILE + 8.0f, z = tz * TILE + 8.0f, g;
            int j, clash = 0;

            if ((tx == m->tileX && tz == m->tileZ) || platrevamp_fps_solid_tile(fs, tx, tz))
                continue;
            g = platrevamp_fps_ground(fs, x, z, m->y + 16.0f);
            if (fabsf(g - m->y) > 24.0f)
                continue;
            for (j = 0; j < i; j++) {
                if (q.items[j].active && fabsf(q.items[j].x - x) < 1 && fabsf(q.items[j].z - z) < 1)
                    clash = 1;
            }
            if (clash)
                continue;
            it->type = random_item_type(i);
            it->x = x;
            it->y = g;
            it->z = z;
            it->active = 1;
            break;
        }
    }
}

/* ---- the frame -------------------------------------------------------------- */

void platrevamp_quake_enter(FieldSystem *fs)
{
    memset(&q, 0, sizeof q);
    q.on = 1;
    player_reset();
    platrevamp_qsound_open();
    printf("platrevamp: quake: entered (A fire, Y weapon, B jump, L/R strafe)\n");
    platrevamp_quake_map(fs);
}

void platrevamp_quake_leave(FieldSystem *fs)
{
    (void)fs;
    q.on = 0;
    platrevamp_qsound_close();
    printf("platrevamp: quake: left after %d kills\n", q.frags);
}

/* A map entered: its people are new, its props are new, and the floor gets a
 * fresh scatter of things to pick up. The player keeps what they carry. */
void platrevamp_quake_map(FieldSystem *fs)
{
    if (!q.on)
        return;
    platrevamp_qmusic_map(fs->location != NULL ? fs->location->mapHeaderID : 0);
    memset(q.missiles, 0, sizeof q.missiles);
    memset(q.npcs, 0, sizeof q.npcs);
    memset(q.props, 0, sizeof q.props);
    memset(q.flashes, 0, sizeof q.flashes);
    q.openCount = 0;
    q.beamFrames = 0;
    if (fs->mapObjMan != NULL && platrevamp_fps_mover()->live)
        seed_items(fs);
}

/* Forget table rows whose map object is gone (a script removed it). */
static void prune_npcs(FieldSystem *fs)
{
    int i;

    for (i = 0; i < MAX_NPCS; i++) {
        MapObject *obj = NULL;
        int idx = 0, found = 0;

        if (q.npcs[i].obj == NULL)
            continue;
        while (MapObjectMan_FindObjectWithStatus(fs->mapObjMan, &obj, &idx, MAP_OBJ_STATUS_0)) {
            if (obj == q.npcs[i].obj) {
                found = 1;
                break;
            }
        }
        if (!found)
            q.npcs[i].obj = NULL;
    }
}

void platrevamp_quake_frame(FieldSystem *fs, u16 pressed, u16 held)
{
    PlatrevampMover *m = platrevamp_fps_mover();
    int i;

    if (!q.on || !m->live)
        return;
    q.time += PLATREVAMP_FPS_DT;

    platrevamp_props_gather(fs);
    keep_props_down();
    prune_npcs(fs);

    {
        const PlatrevampFpsInput *in = platrevamp_fps_input();
        int fire = (held & PAD_BUTTON_A) || (in->keys & FK_FIRE) || (in->buttons & MB_LEFT);

        if (q.dead) {
            /* PlayerDeathThink: a second down, then fire or jump gets you up. */
            if (q.time - q.deadAt > 1.0f
                && ((pressed & (PAD_BUTTON_A | PAD_BUTTON_B)) || fire || (in->pressed & FK_JUMP))) {
                player_reset();
                printf("platrevamp: quake: respawned\n");
            }
        } else {
            int i;

            /* The impulses: 1-8 pick a weapon, 10 and 12 (the wheel, ] and
             * [, and Y on the pad) cycle it. */
            for (i = 0; i < 8; i++) {
                if (in->pressed & (FK_WEAPON1 << i))
                    change_weapon(i);
            }
            if ((pressed & PAD_BUTTON_Y) || in->wheel > 0 || (in->pressed & FK_NEXT)) {
                cycle_weapon();
                q.wframe = 0;
            }
            if (in->wheel < 0 || (in->pressed & FK_PREV))
                cycle_weapon_reverse();
            if (fire && q.time >= q.attackFinished)
                attack(fs);
        }
        held = fire ? (u16)(held | PAD_BUTTON_A) : held;
    }

    for (i = 0; i < MAX_MISSILES; i++) {
        if (q.missiles[i].kind != 0)
            missile_think(fs, &q.missiles[i]);
    }

    /* Pickups: touched when the player's box reaches them. */
    for (i = 0; i < MAX_ITEMS; i++) {
        QItem *it = &q.items[i];

        if (it->type == 0 && !it->active && it->respawnAt == 0)
            continue;
        if (!it->active) {
            if (it->respawnAt > 0 && q.time >= it->respawnAt) {
                fvec3 at = { it->x, it->y, it->z };

                it->active = 1;
                it->respawnAt = 0;
                platrevamp_qsound(QS_RESPAWN, &at, 0);  /* SUB_regen */
            }
            continue;
        }
        if (q.dead)
            continue;
        if (fabsf(it->x - m->x) < 9.0f && fabsf(it->z - m->z) < 9.0f
            && fabsf(it->y - m->y) < 16.0f && touch_item(it)) {
            it->active = 0;
            it->respawnAt = q.time + item_respawn(it->type);
            q.bonusFlash = 0.5f;
            platrevamp_qsound(pickup_sound(it->type), NULL,
                           it->type < ITEM_AMMO ? SEQ_SE_DP_GETTING_sseq : SEQ_SE_DP_SELECT5_sseq);
        }
    }

    /* The megahealth rots back to a hundred, a point a second. */
    if (q.health > 100 && ((int)(q.time * 30.0f) % 30) == 0)
        q.health--;

    for (i = 0; i < MAX_PARTICLES; i++) {
        QParticle *pt = &q.particles[i];

        if (pt->life <= 0)
            continue;
        pt->life -= PLATREVAMP_FPS_DT;
        if (pt->gravity)
            pt->v.y -= 800.0f * PLATREVAMP_Q * PLATREVAMP_FPS_DT;
        pt->p.x += pt->v.x * PLATREVAMP_FPS_DT;
        pt->p.y += pt->v.y * PLATREVAMP_FPS_DT;
        pt->p.z += pt->v.z * PLATREVAMP_FPS_DT;
        if (pt->gravity) {
            float g = platrevamp_fps_ground(fs, pt->p.x, pt->p.z, pt->p.y + 4.0f);

            if (pt->p.y < g) {
                pt->p.y = g;
                pt->v.x *= 0.5f;
                pt->v.z *= 0.5f;
                pt->v.y = -pt->v.y * 0.3f;
            }
        }
    }
    for (i = 0; i < MAX_FLASHES; i++) {
        if (q.flashes[i].t > 0)
            q.flashes[i].t -= PLATREVAMP_FPS_DT;
    }

    q.dmgFlash -= PLATREVAMP_FPS_DT * 1.5f;
    if (q.dmgFlash < 0)
        q.dmgFlash = 0;
    q.bonusFlash -= PLATREVAMP_FPS_DT * 2.0f;
    if (q.bonusFlash < 0)
        q.bonusFlash = 0;
    q.kick *= 0.7f;
    q.firing = !q.dead && (held & PAD_BUTTON_A) != 0;
    weapon_anim_tick();
    if (q.muzzle > 0)
        q.muzzle--;
    if (q.beamFrames > 0)
        q.beamFrames--;
}

/* Field exit: its texture VRAM is about to go. */
void platrevamp_quake_field_leaving(void)
{
    platrevamp_qassets_release();
}

/* ---- drawing ------------------------------------------------------------------ */

/* The pickup as Quake draws it: a weapon or armour model turning at
 * EF_ROTATE's hundred degrees a second, a box sitting still. */
static int draw_item_model(const QItem *it)
{
    static const int G_MODEL[W_COUNT] = {
        -1, -1, QM_G_SHOT, QM_G_NAIL, QM_G_NAIL2, QM_G_ROCK, QM_G_ROCK2, QM_G_LIGHT,
    };
    static const int AMMO_BOX_ID[AMMO_COUNT] = { QB_SHELLS, QB_NAILS, QB_ROCKETS, QB_CELLS };
    float rot = q.time * 100.0f * PI_F / 180.0f;

    if (it->type < ITEM_AMMO) {
        int mdl = G_MODEL[it->type - ITEM_WEAPON];

        return mdl >= 0 && platrevamp_qmdl_draw_world(mdl, 0, 0, it->x, it->y + 1.0f, it->z, rot, 0, 1, 1, 31);
    }
    if (it->type < ITEM_HEALTH)
        return platrevamp_qbox_draw(AMMO_BOX_ID[it->type - ITEM_AMMO], it->x, it->y, it->z);
    if (it->type == ITEM_HEALTH)
        return platrevamp_qbox_draw(QB_HEALTH, it->x, it->y, it->z);
    if (it->type == ITEM_MEGAHEALTH)
        return platrevamp_qbox_draw(QB_MEGAHEALTH, it->x, it->y, it->z);
    return platrevamp_qmdl_draw_world(QM_ARMOR, 0, it->type - ITEM_ARMOR1, it->x, it->y, it->z, rot, 0, 1, 1, 31);
}

static void draw_item(const QItem *it, int near)
{
    float spin = q.time * 2.0f + it->x * 0.1f;
    float y = it->y + 5.0f + sinf(q.time * 3.0f + it->z) * 0.8f;

    if (near && draw_item_model(it))
        return;

    if (it->type < ITEM_AMMO) {
        int w = it->type - ITEM_WEAPON;
        GXRgb c = WEAPONS[w].color;

        /* A gun on its side, turning: barrel, and a stock across it. */
        platrevamp_gfx_box(it->x, y, it->z, 2.0f, 1.6f, 9.0f, spin, c, c, 31);
        platrevamp_gfx_box(it->x, y - 1.6f, it->z, 1.4f, 3.0f, 2.0f, spin, GX_RGB(12, 8, 4), GX_RGB(10, 6, 3), 31);
        if (w == W_LIGHTNING)
            platrevamp_gfx_box(it->x, y + 1.2f, it->z, 1.0f, 1.0f, 6.0f, spin, GX_RGB(16, 28, 31), GX_RGB(10, 20, 31), 31);
        if (w == W_ROCKET_LAUNCHER || w == W_GRENADE_LAUNCHER)
            platrevamp_gfx_box(it->x, y, it->z, 3.0f, 3.0f, 4.0f, spin, c, c, 31);
        return;
    }
    if (it->type < ITEM_HEALTH) {
        GXRgb c = AMMO_COLOR[it->type - ITEM_AMMO];

        platrevamp_gfx_box(it->x, it->y + 2.5f, it->z, 5.0f, 5.0f, 5.0f, 0.0f, c, GX_RGB(10, 9, 7), 31);
        return;
    }
    switch (it->type) {
    case ITEM_HEALTH:
        platrevamp_gfx_box(it->x, it->y + 2.5f, it->z, 6.0f, 5.0f, 6.0f, 0.0f, GX_RGB(28, 28, 28), GX_RGB(22, 22, 22), 31);
        platrevamp_gfx_box(it->x, it->y + 5.1f, it->z, 4.4f, 0.4f, 1.3f, 0.0f, GX_RGB(28, 2, 2), GX_RGB(28, 2, 2), 31);
        platrevamp_gfx_box(it->x, it->y + 5.1f, it->z, 1.3f, 0.4f, 4.4f, 0.0f, GX_RGB(28, 2, 2), GX_RGB(28, 2, 2), 31);
        break;
    case ITEM_MEGAHEALTH:
        platrevamp_gfx_octa(it->x, y + 1.0f, it->z, 3.5f + sinf(q.time * 6.0f) * 0.4f, 4.5f, spin,
                         GX_RGB(12, 12, 31), GX_RGB(28, 28, 31), 31);
        break;
    default: {
        static const GXRgb tier[3][2] = {
            { GX_RGB(4, 24, 4), GX_RGB(10, 31, 10) },
            { GX_RGB(28, 24, 2), GX_RGB(31, 31, 10) },
            { GX_RGB(26, 2, 2), GX_RGB(31, 12, 10) },
        };
        int t = it->type - ITEM_ARMOR1;

        platrevamp_gfx_octa(it->x, y + 1.0f, it->z, 4.0f, 4.0f, spin, tier[t][0], tier[t][1], 31);
        break;
    }
    }
}

/* Whether a point can be on screen at all: ahead of the eye, within the far
 * plane. A model behind the player would spend its polygons for nothing. */
static int in_view(const PlatrevampMover *m, float x, float z)
{
    float dx = x - m->x, dz = z - m->z, ahead = dx * sinf(m->yaw) - dz * cosf(m->yaw);

    return ahead > -6.0f && dx * dx + dz * dz < 400.0f * 400.0f;
}

void platrevamp_quake_draw(FieldSystem *fs)
{
    PlatrevampMover *m = platrevamp_fps_mover();
    float cy = m->yaw;
    int i, order[MAX_ITEMS], n = 0;

    (void)fs;
    if (!q.on)
        return;
    platrevamp_qassets_frame();
    platrevamp_gfx_begin_world();

    for (i = 0; i < MAX_MISSILES; i++) {
        QMissile *ms = &q.missiles[i];
        float yaw = atan2f(ms->v.x, -ms->v.z);
        float hs = sqrtf(ms->v.x * ms->v.x + ms->v.z * ms->v.z);
        float pitch = atan2f(ms->v.y, hs);

        if (ms->kind == 0 || !in_view(m, ms->p.x, ms->p.z))
            continue;
        switch (ms->kind) {
        case MISSILE_ROCKET:
            if (!platrevamp_qmdl_draw_world(QM_MISSILE, 0, 0, ms->p.x, ms->p.y, ms->p.z, yaw, pitch, 1, 1, 31))
                platrevamp_gfx_box(ms->p.x, ms->p.y, ms->p.z, 1.2f, 1.2f, 4.0f, -yaw, GX_RGB(20, 20, 18), GX_RGB(14, 14, 12), 31);
            platrevamp_gfx_sprite(ms->p.x - ms->v.x * 0.006f, ms->p.y, ms->p.z - ms->v.z * 0.006f, 1.0f, cy, GX_RGB(31, 26, 8), 24);
            break;
        case MISSILE_GRENADE:
            /* avelocity '300 300 300': it tumbles. */
            if (!platrevamp_qmdl_draw_world(QM_GRENADE, 0, 0, ms->p.x, ms->p.y, ms->p.z, q.time * 5.2f, q.time * 5.2f, 1, 1, 31))
                platrevamp_gfx_box(ms->p.x, ms->p.y, ms->p.z, 1.6f, 1.6f, 1.6f, q.time * 6.0f, GX_RGB(8, 16, 8), GX_RGB(6, 10, 6), 31);
            break;
        case MISSILE_NAIL:
        case MISSILE_SUPERNAIL:
            if (!platrevamp_qmdl_draw_world(ms->kind == MISSILE_NAIL ? QM_SPIKE : QM_S_SPIKE, 0, 0,
                                         ms->p.x, ms->p.y, ms->p.z, yaw, pitch, 1, 1, 31))
                platrevamp_gfx_box(ms->p.x, ms->p.y, ms->p.z, 0.4f, 0.4f, 2.4f, -yaw, GX_RGB(24, 24, 26), GX_RGB(18, 18, 20), 31);
            break;
        default:
            break;
        }
    }

    for (i = 0; i < MAX_FLASHES; i++) {
        QFlash *f = &q.flashes[i];

        if (f->t > 0) {
            float k = 1.0f - f->t / 0.5f;
            int frames = platrevamp_qspr_explosion_frames();

            /* s_explod.spr at ten frames a second, as the explosion's think
             * steps it; the glow behind it is the dynamic light's stand-in. */
            if (frames > 0) {
                int fr = (int)((0.5f - f->t) * 10.0f);

                platrevamp_gfx_sprite(f->p.x, f->p.y, f->p.z, 6.0f + k * 8.0f, cy, GX_RGB(31, 20, 6),
                                   (int)(14.0f * (1.0f - k)) + 1);
                if (fr < frames && platrevamp_qspr_draw_explosion(fr, f->p.x, f->p.y, f->p.z, cy))
                    continue;
            }
            platrevamp_gfx_sprite(f->p.x, f->p.y, f->p.z, 4.0f + k * 14.0f, cy,
                               k < 0.4f ? GX_RGB(31, 30, 18) : GX_RGB(31, 14, 2),
                               (int)(28.0f * (1.0f - k)) + 2);
        }
    }

    for (i = 0; i < MAX_PARTICLES; i++) {
        QParticle *pt = &q.particles[i];

        if (pt->life <= 0)
            continue;
        if (pt->chunk) {
            float t = pt->spin + pt->life * 7.0f;

            if (!platrevamp_qmdl_draw_world(QM_GIB1 + pt->chunk - 1, 0, 0, pt->p.x, pt->p.y, pt->p.z, t, t * 0.7f, 1, 1, 31))
                platrevamp_gfx_box(pt->p.x, pt->p.y, pt->p.z, pt->size, pt->size, pt->size,
                                t, pt->color, pt->color, 31);
        } else {
            platrevamp_gfx_sprite(pt->p.x, pt->p.y, pt->p.z, pt->size, cy, pt->color,
                               (int)(31.0f * pt->life / pt->maxLife) + 1);
        }
    }

    if (q.beamFrames > 0) {
        /* CL_UpdateTEnts: bolt2.mdl laid end to end every 30 units from the
         * gun to the hit, each turned along the beam at a random roll. */
        float dx = q.beamB.x - q.beamA.x, dy = q.beamB.y - q.beamA.y, dz = q.beamB.z - q.beamA.z;
        float d = sqrtf(dx * dx + dy * dy + dz * dz), step = 30.0f * PLATREVAMP_Q, t;
        float yaw = atan2f(dx, -dz), pitch = atan2f(dy, sqrtf(dx * dx + dz * dz));
        int drawn = 0;

        if (platrevamp_qmdl_ready(QM_BOLT2)) {
            for (t = 0; t < d; t += step) {
                float k = d > 0 ? t / d : 0;

                drawn |= platrevamp_qmdl_draw_world(QM_BOLT2, 0, 0, q.beamA.x + dx * k, q.beamA.y + dy * k,
                                                 q.beamA.z + dz * k, yaw, pitch, 1, 1, 31);
            }
        }
        if (!drawn) {
            fvec3 mid = {
                (q.beamA.x + q.beamB.x) * 0.5f + platrevamp_crand() * 1.5f,
                (q.beamA.y + q.beamB.y) * 0.5f + platrevamp_crand() * 1.5f,
                (q.beamA.z + q.beamB.z) * 0.5f + platrevamp_crand() * 1.5f,
            };

            platrevamp_gfx_beam(&q.beamA, &mid, 1.2f, cy, GX_RGB(20, 28, 31), 26);
            platrevamp_gfx_beam(&mid, &q.beamB, 1.2f, cy, GX_RGB(28, 31, 31), 26);
        }
    }

    /* Pickups last and nearest first: a full budget drops the far ones,
     * never a rocket or the bolt. */
    for (i = 0; i < MAX_ITEMS; i++) {
        if (q.items[i].active && in_view(m, q.items[i].x, q.items[i].z))
            order[n++] = i;
    }
    for (i = 1; i < n; i++) {
        int j = i, k = order[i];
        float dk = (q.items[k].x - m->x) * (q.items[k].x - m->x) + (q.items[k].z - m->z) * (q.items[k].z - m->z);

        while (j > 0) {
            const QItem *o = &q.items[order[j - 1]];
            float dj = (o->x - m->x) * (o->x - m->x) + (o->z - m->z) * (o->z - m->z);

            if (dj <= dk)
                break;
            order[j] = order[j - 1];
            j--;
        }
        order[j] = k;
    }
    for (i = 0; i < n; i++) {
        const QItem *it = &q.items[order[i]];
        float dx = it->x - m->x, dz = it->z - m->z;

        draw_item(it, dx * dx + dz * dz < 160.0f * 160.0f);
    }

    platrevamp_gfx_end_world();
}

/* The weapon in hand, in the camera's own space: x right, y up, -z ahead. */
static void draw_viewmodel(void)
{
    PlatrevampMover *m = platrevamp_fps_mover();
    float speed = sqrtf(m->vx * m->vx + m->vz * m->vz);
    float bx = m->onGround ? sinf(m->bob * 0.5f) * speed * 0.004f : 0.0f;
    float by = m->onGround ? fabsf(cosf(m->bob * 0.5f)) * speed * 0.003f : 0.0f;
    float x = 3.0f + bx, y = -3.8f - by, z = -8.0f + q.kick;
    GXRgb c = WEAPONS[q.weapon].color;
    GXRgb wood = GX_RGB(12, 7, 3);

    platrevamp_gfx_begin_view();
    {
        static const int V_MODEL[W_COUNT] = {
            QM_V_AXE, QM_V_SHOT, QM_V_SHOT2, QM_V_NAIL, QM_V_NAIL2, QM_V_ROCK, QM_V_ROCK2, QM_V_LIGHT,
        };
        int frames = platrevamp_qmdl_frames(V_MODEL[q.weapon]);
        int frame = q.wframe < frames ? q.wframe : 0;

        /* V_CalcBob: cl_bob 0.02 of the speed, a 0.6-second cycle up half
         * of it, clamped to -7..4; V_CalcViewModel moves the gun forward by
         * 0.4 of that and up by all of it, and two more up for the full
         * status bar. The recoil is the frames' own. */
        float speedQ = speed / PLATREVAMP_Q;
        float cycle = fmodf(q.time, 0.6f) / 0.6f;
        float bob;

        cycle = cycle < 0.5f ? cycle * 2.0f * PI_F : PI_F + (cycle - 0.5f) * 2.0f * PI_F;
        bob = m->onGround ? speedQ * 0.02f * (0.3f + 0.7f * sinf(cycle)) : 0.0f;
        if (bob > 4.0f)
            bob = 4.0f;
        if (bob < -7.0f)
            bob = -7.0f;
        platrevamp_qassets_frame();
        if (platrevamp_qmdl_draw_view(V_MODEL[q.weapon], frame, tanf(0x1A00 * PI_F / 32768.0f),
                                   (bob + 2.0f) * PLATREVAMP_Q, bob * 0.4f * PLATREVAMP_Q)) {
            platrevamp_gfx_end_view();
            return;
        }
    }
    switch (q.weapon) {
    case W_AXE:
        platrevamp_gfx_vbox(x, y + 0.5f, z - 1.0f, 0.5f, 0.5f, 7.0f, wood, wood, 31);
        platrevamp_gfx_vbox(x - 0.6f, y + 1.4f, z - 4.4f, 0.3f, 2.6f, 1.8f, GX_RGB(22, 22, 24), GX_RGB(16, 16, 18), 31);
        break;
    case W_SHOTGUN:
        platrevamp_gfx_vbox(x, y, z, 1.0f, 1.0f, 5.0f, wood, wood, 31);
        platrevamp_gfx_vbox(x, y + 0.5f, z - 3.5f, 0.6f, 0.6f, 6.0f, c, GX_RGB(8, 8, 9), 31);
        break;
    case W_SUPER_SHOTGUN:
        platrevamp_gfx_vbox(x, y, z, 1.4f, 1.1f, 5.0f, wood, wood, 31);
        platrevamp_gfx_vbox(x - 0.35f, y + 0.6f, z - 3.5f, 0.6f, 0.6f, 6.0f, GX_RGB(10, 10, 11), GX_RGB(7, 7, 8), 31);
        platrevamp_gfx_vbox(x + 0.35f, y + 0.6f, z - 3.5f, 0.6f, 0.6f, 6.0f, GX_RGB(10, 10, 11), GX_RGB(7, 7, 8), 31);
        break;
    case W_NAILGUN:
        platrevamp_gfx_vbox(x, y, z - 1.0f, 1.6f, 1.6f, 6.0f, c, GX_RGB(10, 10, 12), 31);
        platrevamp_gfx_vbox(x, y + 0.2f, z - 4.6f, 0.6f, 0.6f, 2.0f, GX_RGB(8, 8, 8), GX_RGB(6, 6, 6), 31);
        break;
    case W_SUPER_NAILGUN:
        platrevamp_gfx_vbox(x, y, z - 0.5f, 2.2f, 2.2f, 6.0f, c, GX_RGB(12, 12, 14), 31);
        platrevamp_gfx_vbox(x - 0.5f, y + 0.5f, z - 4.4f, 0.5f, 0.5f, 3.0f, GX_RGB(8, 8, 8), GX_RGB(6, 6, 6), 31);
        platrevamp_gfx_vbox(x + 0.5f, y + 0.5f, z - 4.4f, 0.5f, 0.5f, 3.0f, GX_RGB(8, 8, 8), GX_RGB(6, 6, 6), 31);
        platrevamp_gfx_vbox(x - 0.5f, y - 0.5f, z - 4.4f, 0.5f, 0.5f, 3.0f, GX_RGB(8, 8, 8), GX_RGB(6, 6, 6), 31);
        platrevamp_gfx_vbox(x + 0.5f, y - 0.5f, z - 4.4f, 0.5f, 0.5f, 3.0f, GX_RGB(8, 8, 8), GX_RGB(6, 6, 6), 31);
        break;
    case W_GRENADE_LAUNCHER:
        platrevamp_gfx_vbox(x, y, z - 1.0f, 2.2f, 1.8f, 6.0f, c, GX_RGB(5, 9, 5), 31);
        platrevamp_gfx_vbox(x, y + 0.3f, z - 4.6f, 1.4f, 1.4f, 1.6f, GX_RGB(6, 6, 6), GX_RGB(4, 4, 4), 31);
        break;
    case W_ROCKET_LAUNCHER:
        platrevamp_gfx_vbox(x, y + 0.2f, z - 1.5f, 2.4f, 2.4f, 8.0f, c, GX_RGB(12, 4, 3), 31);
        platrevamp_gfx_vbox(x, y - 1.6f, z + 0.5f, 1.0f, 2.0f, 1.2f, GX_RGB(8, 8, 8), GX_RGB(6, 6, 6), 31);
        break;
    case W_LIGHTNING:
        platrevamp_gfx_vbox(x, y, z - 1.0f, 1.8f, 1.8f, 6.5f, GX_RGB(12, 12, 14), GX_RGB(8, 8, 10), 31);
        platrevamp_gfx_vbox(x, y + 0.2f, z - 3.0f, 2.2f, 2.2f, 1.0f, GX_RGB(10, 20, 31), GX_RGB(6, 14, 28), 31);
        platrevamp_gfx_vbox(x, y + 0.2f, z - 4.8f, 2.2f, 2.2f, 1.0f, GX_RGB(10, 20, 31), GX_RGB(6, 14, 28), 31);
        break;
    }
    if (q.muzzle > 0)
        platrevamp_gfx_vbox(x, y + 0.5f, z - 7.6f, 1.6f, 1.6f, 0.2f, GX_RGB(31, 30, 16), GX_RGB(31, 24, 6), 20);
    platrevamp_gfx_end_view();
}

/* The status bar, Quake's sbar in miniature: armour, health and ammo as big
 * numbers, the eight weapon slots above them, kills in the corner; and the
 * cshifts -- red for pain, gold for a pickup -- over the whole view. */
/* Sbar_DrawNum: right-aligned in `digits` cells of 24, red at 25 and under. */
static void sbar_num(int x, int y, int num, int digits, int red)
{
    char str[12];
    int len, i;

    if (num < 0)
        num = 0;
    len = snprintf(str, sizeof str, "%d", num);
    if (len > digits) {
        memmove(str, str + len - digits, (size_t)digits + 1);
        len = digits;
    }
    x += (digits - len) * 24;
    for (i = 0; i < len; i++, x += 24)
        platrevamp_qpic_draw((red ? QP_ANUM_0 : QP_NUM_0) + (str[i] - '0'), x, y);
}

/* Sbar_Draw at 320x200: the inventory bar with the weapons held, the status
 * bar with armour, face, health and the ammo for the weapon in hand. */
static int draw_sbar(void)
{
    static const int AMMO_PIC[AMMO_COUNT] = { QP_SB_SHELLS, QP_SB_NAILS, QP_SB_ROCKET, QP_SB_CELLS };
    int a = WEAPONS[q.weapon].ammo, i, f;

    if (!platrevamp_qpic_ready(QP_SBAR) || !platrevamp_qpic_ready(QP_NUM_0))
        return 0;

    platrevamp_qpic_draw(QP_IBAR, 0, 152);
    for (i = 0; i < 7; i++) {
        if (q.have[W_SHOTGUN + i])
            platrevamp_qpic_draw((q.weapon == W_SHOTGUN + i ? QP_INV2_SHOTGUN : QP_INV_SHOTGUN) + i, i * 24, 160);
    }

    platrevamp_qpic_draw(QP_SBAR, 0, 176);
    if (q.armorTier > 0)
        platrevamp_qpic_draw(QP_SB_ARMOR1 + q.armorTier - 1, 0, 176);
    sbar_num(24, 176, q.armorvalue, 3, q.armorvalue <= 25);

    /* The face: healthier is face1; the pain face for a moment after a hit. */
    f = q.health >= 100 ? 4 : (q.health <= 0 ? 0 : q.health / 20);
    platrevamp_qpic_draw((q.time < q.faceAnim ? QP_FACE_P1 : QP_FACE1) + (4 - f), 112, 176);
    sbar_num(136, 176, q.health, 3, q.health <= 25);

    if (a != AMMO_NONE) {
        platrevamp_qpic_draw(AMMO_PIC[a], 224, 176);
        sbar_num(248, 176, q.ammo[a], 3, q.ammo[a] <= 10);
    }

    /* Sbar_DrawInventory's ammo counts, in the gold digits (glyph 18 on). */
    for (i = 0; i < AMMO_COUNT; i++) {
        char num[8];
        int k;

        snprintf(num, sizeof num, "%3d", q.ammo[i] > 999 ? 999 : q.ammo[i]);
        for (k = 0; k < 3; k++) {
            if (num[k] != ' ')
                platrevamp_qchars_glyph(18 + num[k] - '0', (6 * i + 1 + k) * 8 - 2, 152);
        }
    }
    return 1;
}

static void draw_hud(void)
{
    static const GXRgb ARMOR_TIER[4] = {
        GX_RGB(16, 16, 16), GX_RGB(8, 28, 8), GX_RGB(30, 28, 6), GX_RGB(30, 6, 6),
    };
    int a = WEAPONS[q.weapon].ammo, i;
    GXRgb healthColor = q.health <= 25 ? GX_RGB(31, 6, 6) : GX_RGB(31, 26, 10);

    platrevamp_gfx_begin_screen();

    if (q.dead) {
        platrevamp_gfx_rect(-1, -1, 1, 1, GX_RGB(16, 0, 0), 14);
    } else {
        if (q.dmgFlash > 0)
            platrevamp_gfx_rect(-1, -1, 1, 1, GX_RGB(31, 0, 0), (int)(q.dmgFlash * 18.0f) + 1);
        if (q.bonusFlash > 0)
            platrevamp_gfx_rect(-1, -1, 1, 1, GX_RGB(31, 26, 8), (int)(q.bonusFlash * 12.0f) + 1);

        /* The crosshair. */
        platrevamp_gfx_rect(-0.03f, -0.005f, 0.03f, 0.005f, GX_RGB(31, 31, 31), 28);
        platrevamp_gfx_rect(-0.004f, -0.04f, 0.004f, 0.04f, GX_RGB(31, 31, 31), 28);
    }

    if (draw_sbar())
        goto kills;

    /* The bar. */
    platrevamp_gfx_rect(-1.0f, -1.0f, 1.0f, -0.76f, GX_RGB(6, 5, 4), 22);
    platrevamp_gfx_rect(-0.98f, -0.98f, -0.86f, -0.78f, ARMOR_TIER[q.armorTier], 31);
    platrevamp_gfx_number(-0.84f, -0.97f, 0.18f, q.armorvalue, 3, ARMOR_TIER[q.armorTier]);
    platrevamp_gfx_rect(-0.30f, -0.98f, -0.18f, -0.78f, q.dead ? GX_RGB(12, 2, 2) : GX_RGB(28, 22, 14), 31);
    platrevamp_gfx_number(-0.16f, -0.97f, 0.18f, q.health, 3, healthColor);
    if (a != AMMO_NONE) {
        platrevamp_gfx_rect(0.40f, -0.98f, 0.52f, -0.78f, AMMO_COLOR[a], 31);
        platrevamp_gfx_number(0.54f, -0.97f, 0.18f, q.ammo[a], 3, GX_RGB(31, 26, 10));
    }

    /* The inventory row: owned, held, or not yet found. */
    for (i = 0; i < W_COUNT; i++) {
        float x0 = -0.98f + i * 0.13f;
        GXRgb c = q.weapon == i ? GX_RGB(31, 28, 8) : (q.have[i] ? GX_RGB(18, 18, 18) : GX_RGB(5, 5, 5));

        platrevamp_gfx_rect(x0, -0.74f, x0 + 0.11f, -0.68f, c, q.have[i] ? 30 : 16);
    }

kills:
    /* Con_DrawNotify: the last message, top left. */
    if (q.time < q.msgUntil)
        platrevamp_qchars_draw(q.msg, 8, 0);

    /* Kills, top right. */
    platrevamp_gfx_rect(0.60f, 0.78f, 0.98f, 0.98f, GX_RGB(6, 5, 4), 18);
    platrevamp_gfx_number(0.63f, 0.80f, 0.16f, q.frags, 4, GX_RGB(31, 31, 31));

    platrevamp_gfx_end_screen();
}

void platrevamp_quake_draw_view(FieldSystem *fs)
{
    (void)fs;
    if (!q.on)
        return;
    if (!q.dead)
        draw_viewmodel();
    draw_hud();
}
