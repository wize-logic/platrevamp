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

/* WHO IS DRAWN WHEN MORE ARE HERE THAN CAN BE. Retail draws everyone
 * (max_visible_players -1); this field's pools hold the measured cap and no
 * more, so a hub with a hundred people draws the nearest of them. The set is
 * reconsidered twice a second, and a drawn player only gives their place to
 * one who is nearer by more than RANK_HYSTERESIS tiles -- two people walking
 * level with each other at the edge of the set would otherwise trade places
 * every rank, each trade a despawn and a spawn on screen. At most
 * RANK_SWAPS trade places at a time, because every spawn may be a sheet the
 * field has to load. */
#define RANK_FRAMES 30
#define RANK_HYSTERESIS 3
#define RANK_SWAPS 2

static platrevamp_entity_slot *find(platrevamp_entity_mgr *m, uint32_t id)
{
    for (int i = 0; i < PLATREVAMP_ENTITY_TRACK_MAX; i++) {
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

void platrevamp_entity_set_viewer(platrevamp_entity_mgr *m, int x, int z)
{
    m->have_viewer = 1;
    m->vx = x;
    m->vz = z;
}

int platrevamp_entity_spawn(platrevamp_entity_mgr *m, uint32_t id, int x, int z, int dir,
                         platrevamp_entity_appearance ap)
{
    if (find(m, id) != NULL) {
        return -1;
    }
    for (int i = 0; i < PLATREVAMP_ENTITY_TRACK_MAX; i++) {
        platrevamp_entity_slot *s = &m->slots[i];
        if (s->used) {
            continue;
        }
        memset(s, 0, sizeof(*s));
        s->used = 1;
        s->dslot = -1;
        s->id = id;
        s->rx = s->tx = x;
        s->rz = s->tz = z;
        s->rdir = s->tdir = dir;
        s->speed = DEFAULT_SPEED;
        s->appearance = ap;
        return i;
    }
    fprintf(stderr, "platrevamp: %d players tracked already, not tracking id %u\n",
            PLATREVAMP_ENTITY_TRACK_MAX, id);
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
    if (s->dslot < 0) {
        /* Never drawn, so nothing on screen to take away. */
        memset(s, 0, sizeof(*s));
        return 0;
    }
    s->pending_despawn = 1;
    return 0;
}

void platrevamp_entity_reset(platrevamp_entity_mgr *m)
{
    memset(m->slots, 0, sizeof(m->slots));
    memset(m->dslot_used, 0, sizeof(m->dslot_used));
    m->rank_timer = 0;
}

static int distance(const platrevamp_entity_mgr *m, const platrevamp_entity_slot *s)
{
    if (!m->have_viewer) {
        return 0;
    }
    return abs(s->tx - m->vx) + abs(s->tz - m->vz);
}

static int free_dslot(const platrevamp_entity_mgr *m)
{
    for (int d = 0; d < m->cap; d++) {
        if (!m->dslot_used[d]) {
            return d;
        }
    }
    return -1;
}

/* The nearest tracked entity not drawn and not already promised a place
 * (skip, nskip), or NULL. Ties go to the earlier arrival, which with no
 * viewer is the whole rule. */
static platrevamp_entity_slot *nearest_hidden(platrevamp_entity_mgr *m,
                                           platrevamp_entity_slot *const *skip,
                                           int nskip)
{
    platrevamp_entity_slot *best = NULL;
    int bd = 0;

    for (int i = 0; i < PLATREVAMP_ENTITY_TRACK_MAX; i++) {
        platrevamp_entity_slot *s = &m->slots[i];
        int k;

        if (!s->used || s->dslot >= 0 || s->pending_despawn) {
            continue;
        }
        for (k = 0; k < nskip && skip[k] != s; k++)
            ;
        if (k < nskip) {
            continue;
        }
        int d = distance(m, s);
        if (best == NULL || d < bd) {
            best = s;
            bd = d;
        }
    }
    return best;
}

/* The farthest drawn entity still keeping its place, or NULL. */
static platrevamp_entity_slot *farthest_shown(platrevamp_entity_mgr *m)
{
    platrevamp_entity_slot *worst = NULL;
    int wd = 0;

    for (int i = 0; i < PLATREVAMP_ENTITY_TRACK_MAX; i++) {
        platrevamp_entity_slot *s = &m->slots[i];
        if (!s->used || s->dslot < 0 || s->pending_despawn || s->pending_hide) {
            continue;
        }
        int d = distance(m, s);
        if (worst == NULL || d > wd) {
            worst = s;
            wd = d;
        }
    }
    return worst;
}

/* Give a hidden entity a draw slot: it appears at its target, facing the way
 * it last faced, and walks from there. */
static void show(platrevamp_entity_mgr *m, platrevamp_entity_slot *s, int d)
{
    m->dslot_used[d] = 1;
    s->dslot = d;
    s->pending_spawn = 1;
    s->pending_place = 0;
    s->rx = s->tx;
    s->rz = s->tz;
    if (s->tdir != PLATREVAMP_DIR_NONE) {
        s->rdir = s->tdir;
    }
    s->move_timer = 0;
}

static void select_drawn(platrevamp_entity_mgr *m)
{
    platrevamp_entity_slot *h;
    int d;

    /* Every free slot goes to the nearest who has none, at once. */
    while ((d = free_dslot(m)) >= 0 && (h = nearest_hidden(m, NULL, 0)) != NULL) {
        show(m, h, d);
    }
    if (!m->have_viewer) {
        return;
    }
    if (m->rank_timer > 0) {
        m->rank_timer--;
        return;
    }
    m->rank_timer = RANK_FRAMES;
    platrevamp_entity_slot *promised[RANK_SWAPS];
    for (int n = 0; n < RANK_SWAPS; n++) {
        platrevamp_entity_slot *far;

        h = nearest_hidden(m, promised, n);
        far = farthest_shown(m);
        if (h == NULL || far == NULL
            || distance(m, h) + RANK_HYSTERESIS >= distance(m, far)) {
            break;
        }
        /* The farther one leaves the screen on the next tick and the slot it
         * frees goes to the nearest without one, the tick after that. */
        far->pending_hide = 1;
        promised[n] = h;
    }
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

    /* Leaving first, so the slots they free are there for the selection. */
    for (int i = 0; i < PLATREVAMP_ENTITY_TRACK_MAX && n < max_out; i++) {
        platrevamp_entity_slot *s = &m->slots[i];
        if (!s->used || s->dslot < 0 || !(s->pending_despawn || s->pending_hide)) {
            continue;
        }
        platrevamp_entity_event *e = &out[n++];
        e->kind = PLATREVAMP_ENTITY_EV_DESPAWN;
        e->slot = s->dslot;
        e->localid = PLATREVAMP_ENTITY_LOCALID_BASE + s->dslot;
        e->appearance = s->appearance;
        e->speed = s->speed;
        e->x = s->rx;
        e->z = s->rz;
        e->dir = s->rdir;
        m->dslot_used[s->dslot] = 0;
        if (s->pending_despawn) {
            memset(s, 0, sizeof(*s));
        } else {
            s->dslot = -1;
            s->pending_hide = 0;
            s->pending_spawn = 0;
        }
    }
    select_drawn(m);

    for (int i = 0; i < PLATREVAMP_ENTITY_TRACK_MAX; i++) {
        platrevamp_entity_slot *s = &m->slots[i];
        if (!s->used) {
            continue;
        }
        if (s->dslot < 0) {
            /* Not drawn: kept where the server says, ready to appear there. */
            s->rx = s->tx;
            s->rz = s->tz;
            s->pending_place = 0;
            continue;
        }
        if (s->pending_despawn || s->pending_hide) {
            continue; /* goes next tick, when there is room in out */
        }
        if (n >= max_out) {
            break;
        }
        platrevamp_entity_event *e = &out[n];
        e->slot = s->dslot;
        e->localid = PLATREVAMP_ENTITY_LOCALID_BASE + s->dslot;
        e->appearance = s->appearance;
        e->speed = s->speed;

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
    for (int i = 0; i < PLATREVAMP_ENTITY_TRACK_MAX && n < max_out; i++) {
        const platrevamp_entity_slot *s = &m->slots[i];

        if (!s->used || s->dslot < 0 || s->pending_despawn || s->pending_hide) {
            continue;
        }
        out[n].kind = PLATREVAMP_ENTITY_EV_SPAWN;
        out[n].slot = s->dslot;
        out[n].localid = PLATREVAMP_ENTITY_LOCALID_BASE + s->dslot;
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
    for (int i = 0; i < PLATREVAMP_ENTITY_TRACK_MAX; i++) {
        if (m->slots[i].used) {
            c++;
        }
    }
    return c;
}

int platrevamp_entity_drawn(const platrevamp_entity_mgr *m)
{
    int c = 0;
    for (int i = 0; i < PLATREVAMP_ENTITY_TRACK_MAX; i++) {
        if (m->slots[i].used && m->slots[i].dslot >= 0) {
            c++;
        }
    }
    return c;
}

int platrevamp_entity_slot_of(const platrevamp_entity_mgr *m, uint32_t id)
{
    for (int i = 0; i < PLATREVAMP_ENTITY_TRACK_MAX; i++) {
        if (m->slots[i].used && m->slots[i].id == id) {
            return m->slots[i].dslot;
        }
    }
    return -1;
}
