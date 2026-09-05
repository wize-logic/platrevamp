/* entity.c — remote-entity reconcile, reimplemented from the engine's
 * CommPlayer_MoveClient over integer tiles. See entity.h for the why and the
 * source citations. No engine or transport dependency lives here. */
#include "entity.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Per-direction tile deltas, mirroring map_object_move.c:818/832. */
static const int kDx[4] = { 0, 0, -1, 1 }; /* NORTH, SOUTH, WEST, EAST */
static const int kDz[4] = { -1, 1, 0, 0 };

/* Frames per tile by move speed, mirroring sub_020581E0 (comm_player_manager.c:677). */
static const int kSpeedFrames[5] = { 2, 4, 8, 16, 2 };

#define DEFAULT_SPEED PLATREVAMP_ENTITY_SPEED_WALK /* CommPlayerLocation.moveSpeed init value (:92) */

/* HOW A PEER'S PACE IS KNOWN, GIVEN THAT NOTHING SENDS IT.
 *
 * On the DS link every client simulates every other player from their held pad
 * and a speed read off the wire each frame (comm_player_manager.c:1036), so a
 * peer who breaks into a run is drawn running and the simulation can never fall
 * behind: it is fed the same input at the same rate. Our step packet carries a
 * tile and a heading and no speed at all, so the only thing that says a peer is
 * moving faster than we are drawing them is that their tiles arrive faster than
 * a walk consumes them.
 *
 * A walking peer leaves at most one step owed. Two means the tiles are arriving
 * at twice the pace a walk crosses them, which is exactly a run -- so the step
 * is timed and drawn as one, and the gap closes instead of growing by four
 * frames a tile for as long as the running lasts. */
#define CATCHUP_RUN_TILES 2

/* Further than any burst of steps explains. One movement packet is at most
 * three tiles and a couple can be in flight, so a gap past this was never
 * walked by the player it belongs to; walking it would parade them through the
 * scenery instead of hiding the latency. */
#define PLACE_TILES 8

static platrevamp_entity_slot *find(platrevamp_entity_mgr *m, uint32_t id)
{
    for (int i = 0; i < m->cap; i++) {
        if (m->slots[i].used && m->slots[i].id == id) {
            return &m->slots[i];
        }
    }
    return NULL;
}

void platrevamp_entity_mgr_init(platrevamp_entity_mgr *m, int max_visible)
{
    memset(m, 0, sizeof(*m));
    if (max_visible < 1) {
        max_visible = 1;
    }
    if (max_visible > PLATREVAMP_ENTITY_NETID_CEIL) {
        max_visible = PLATREVAMP_ENTITY_NETID_CEIL;
    }
    m->cap = max_visible;
}

int platrevamp_entity_spawn(platrevamp_entity_mgr *m, uint32_t id, int x, int z, int dir,
                         platrevamp_entity_appearance ap)
{
    if (find(m, id) != NULL) {
        return -1;
    }
    for (int i = 0; i < m->cap; i++) {
        platrevamp_entity_slot *s = &m->slots[i];
        if (s->used) {
            continue;
        }
        memset(s, 0, sizeof(*s));
        s->used = 1;
        s->pending_spawn = 1;
        s->id = id;
        s->rx = s->tx = x;
        s->rz = s->tz = z;
        s->rdir = s->tdir = dir;
        s->speed = DEFAULT_SPEED;
        s->appearance = ap;
        return i;
    }
    fprintf(stderr, "platrevamp: entity table full (cap %d), culling id %u\n", m->cap, id);
    return -1;
}

int platrevamp_entity_set_target(platrevamp_entity_mgr *m, uint32_t id, int x, int z, int dir,
                              int speed)
{
    platrevamp_entity_slot *s = find(m, id);
    if (s == NULL) {
        return -1;
    }
    s->tx = x;
    s->tz = z;
    s->tdir = dir;
    if (speed < 0 || speed > 4) {
        speed = DEFAULT_SPEED;
    }
    s->speed = speed;
    return 0;
}

int platrevamp_entity_place(platrevamp_entity_mgr *m, uint32_t id, int x, int z, int dir)
{
    platrevamp_entity_slot *s = find(m, id);
    if (s == NULL) {
        return -1;
    }
    s->tx = x;
    s->tz = z;
    s->tdir = dir;
    /* A place that beats the spawn out is simply where the spawn happens. */
    if (s->pending_spawn) {
        s->rx = x;
        s->rz = z;
        s->rdir = dir;
        s->move_timer = 0;
    } else {
        s->pending_place = 1;
    }
    return 0;
}

int platrevamp_entity_face(platrevamp_entity_mgr *m, uint32_t id, int dir)
{
    platrevamp_entity_slot *s = find(m, id);
    if (s == NULL) {
        return -1;
    }
    s->tdir = dir;
    return 0;
}

int platrevamp_entity_face_toward(platrevamp_entity_mgr *m, uint32_t id, int px, int pz)
{
    platrevamp_entity_slot *s = find(m, id);
    if (s == NULL) {
        return -1;
    }
    /* The game client resolves this the same way: a column difference wins over
     * a row difference, and an entity on the player's own column faces up only
     * when the player is above it. */
    if (s->tx < px) {
        s->tdir = PLATREVAMP_DIR_EAST;
    } else if (s->tx > px) {
        s->tdir = PLATREVAMP_DIR_WEST;
    } else {
        s->tdir = (s->tz > pz) ? PLATREVAMP_DIR_NORTH : PLATREVAMP_DIR_SOUTH;
    }
    return 0;
}

int platrevamp_entity_despawn(platrevamp_entity_mgr *m, uint32_t id)
{
    platrevamp_entity_slot *s = find(m, id);
    if (s == NULL) {
        return -1;
    }
    s->pending_despawn = 1;
    return 0;
}

void platrevamp_entity_reset(platrevamp_entity_mgr *m)
{
    memset(m->slots, 0, sizeof(m->slots));
}

/* Put the rendered tile on the target and stop. */
static int place(platrevamp_entity_slot *s, int *dir, int *x, int *z)
{
    s->pending_place = 0;
    s->rx = s->tx;
    s->rz = s->tz;
    if (s->tdir != PLATREVAMP_DIR_NONE) {
        s->rdir = s->tdir;
    }
    s->move_timer = 0;
    *dir = s->rdir;
    *x = s->rx;
    *z = s->rz;
    return PLATREVAMP_ENTITY_EV_PLACE;
}

/* One reconcile step for a live, spawned slot. Returns the event kind (STEP,
 * TURN or PLACE) or 0 for no change, filling *dir/*x/*z/*speed with the
 * result. */
static int reconcile(platrevamp_entity_slot *s, int *dir, int *x, int *z, int *speed)
{
    *speed = s->speed;
    if (s->pending_place) {
        return place(s, dir, x, z);
    }
    if (s->move_timer != 0) {
        s->move_timer--;
        return 0;
    }
    int dx = s->rx - s->tx;
    int dz = s->rz - s->tz;
    if (dx == 0 && dz == 0) {
        if (s->tdir != PLATREVAMP_DIR_NONE && s->rdir != s->tdir) {
            s->rdir = s->tdir;
            *dir = s->rdir;
            *x = s->rx;
            *z = s->rz;
            return PLATREVAMP_ENTITY_EV_TURN;
        }
        return 0;
    }
    if (abs(dx) + abs(dz) > PLACE_TILES) {
        return place(s, dir, x, z);
    }
    int step;
    if (abs(dx) > abs(dz)) {
        step = (dx > 0) ? PLATREVAMP_DIR_WEST : PLATREVAMP_DIR_EAST;
    } else {
        step = (dz > 0) ? PLATREVAMP_DIR_NORTH : PLATREVAMP_DIR_SOUTH;
    }
    /* The catch-up pace, and only ever upwards: a peer the wire has already
     * called faster than a run is left at the pace it was given. */
    if (abs(dx) + abs(dz) >= CATCHUP_RUN_TILES
        && s->speed > PLATREVAMP_ENTITY_SPEED_RUN) {
        *speed = PLATREVAMP_ENTITY_SPEED_RUN;
    }
    s->rx += kDx[step];
    s->rz += kDz[step];
    s->rdir = step;
    s->move_timer = kSpeedFrames[*speed];
    if (s->move_timer != 0) {
        s->move_timer--;
    }
    *dir = step;
    *x = s->rx;
    *z = s->rz;
    return PLATREVAMP_ENTITY_EV_STEP;
}

int platrevamp_entity_tick(platrevamp_entity_mgr *m, platrevamp_entity_event *out, int max_out)
{
    int n = 0;
    for (int i = 0; i < m->cap; i++) {
        platrevamp_entity_slot *s = &m->slots[i];
        if (!s->used) {
            continue;
        }
        if (n >= max_out) {
            break;
        }
        platrevamp_entity_event *e = &out[n];
        e->slot = i;
        e->localid = PLATREVAMP_ENTITY_LOCALID_BASE + i;
        e->appearance = s->appearance;
        e->speed = s->speed;

        if (s->pending_despawn) {
            e->kind = PLATREVAMP_ENTITY_EV_DESPAWN;
            e->x = s->rx;
            e->z = s->rz;
            e->dir = s->rdir;
            memset(s, 0, sizeof(*s));
            n++;
            continue;
        }
        if (s->pending_spawn) {
            s->pending_spawn = 0;
            e->kind = PLATREVAMP_ENTITY_EV_SPAWN;
            e->x = s->rx;
            e->z = s->rz;
            e->dir = s->rdir;
            n++;
            continue;
        }
        int dir, x, z, speed;
        int kind = reconcile(s, &dir, &x, &z, &speed);
        if (kind != 0) {
            e->kind = kind;
            e->x = x;
            e->z = z;
            e->dir = dir;
            e->speed = speed;
            n++;
        }
    }
    return n;
}

int platrevamp_entity_snapshot(const platrevamp_entity_mgr *m, platrevamp_entity_event *out,
                            int max_out)
{
    int n = 0;

    if (m == NULL || out == NULL || max_out <= 0) {
        return 0;
    }
    for (int i = 0; i < m->cap && n < max_out; i++) {
        const platrevamp_entity_slot *s = &m->slots[i];

        if (!s->used || s->pending_despawn) {
            continue;
        }
        out[n].kind = PLATREVAMP_ENTITY_EV_SPAWN;
        out[n].slot = i;
        out[n].localid = PLATREVAMP_ENTITY_LOCALID_BASE + i;
        out[n].x = s->rx;
        out[n].z = s->rz;
        out[n].dir = s->rdir;
        out[n].speed = s->speed;
        out[n].appearance = s->appearance;
        n++;
    }
    return n;
}

int platrevamp_entity_count(const platrevamp_entity_mgr *m)
{
    int c = 0;
    for (int i = 0; i < m->cap; i++) {
        if (m->slots[i].used) {
            c++;
        }
    }
    return c;
}

int platrevamp_entity_slot_of(const platrevamp_entity_mgr *m, uint32_t id)
{
    for (int i = 0; i < m->cap; i++) {
        if (m->slots[i].used && m->slots[i].id == id) {
            return i;
        }
    }
    return -1;
}
