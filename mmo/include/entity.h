#ifndef PLATREVAMP_ENTITY_H
#define PLATREVAMP_ENTITY_H
/* entity.h — the model for other players walking around the shared world.
 *
 * A single-player field has one avatar: the local player. The engine already
 * knows how to draw a *second* kind of avatar, though — the Underground's remote
 * players. `src/comm_player_manager.c` keeps, per remote peer, a server-reported
 * tile and a client-visible tile, and each frame walks the visible one toward
 * the server one a tile at a time (`CommPlayer_MoveClient`). That reconcile is
 * exactly what an MMO client needs; what it cannot reuse is the machinery under
 * it. The engine's copy is welded to the DS wireless stack (a fixed 8-slot netId
 * space, a lockstep radio send in the same task body, `static` functions reached
 * only through a comm-system that never boots in this port). SETTLED §8/§9 record
 * the decision: reimplement the *algorithm* here, over integer tiles, with no
 * engine or transport dependency, and let the fused-build glue apply the result
 * to real avatars.
 *
 * This module is that reimplementation. It owns, per remote entity, a rendered
 * tile and a server-target tile, and steps the rendered one toward the target
 * each frame with the engine's own geometry and cadence (measured, not guessed):
 *
 *   - dominant-delta axis first (`abs(dx) > abs(dz)` picks the x axis, ties go to
 *     z), one tile per step, facing the step direction
 *     (comm_player_manager.c:1002);
 *   - DIR_* and the per-direction tile deltas from the engine
 *     (constants/map_object.h, map_object_move.c:818/832);
 *   - a per-speed frame cadence of {2,4,8,16,2} frames per tile
 *     (comm_player_manager.c:677), default speed 2 → one tile every 8 frames.
 *
 * It does NOT touch the engine. It emits, once per frame from _tick(), a list of
 * events (spawn / step / turn / despawn) that name a slot, its map-object local
 * id, and a tile; the fused-build glue (Phase 3.4) turns those into
 * PlayerAvatar_New / PlayerAvatar_SetMapObjMovement / MapObject_Delete calls.
 * That is the one seam between this model and the renderer, so the model stays
 * host-testable and the glue stays thin.
 *
 * Slots and identity. Server entity ids are arbitrary and region-scoped, not the
 * engine's dense 0..7 netId space, so entities are packed into compact slots and
 * the map-object local id is derived from the *slot*, not the id:
 * PLATREVAMP_ENTITY_LOCALID_BASE + slot. That base is the engine's own remote-avatar
 * band (`0xff + netId + 1`, comm_player_manager.c:409): it sits above every
 * map-authored object-event local id, which is how a remote avatar stays distinct
 * from the scripted NPCs and from the local player's own avatar. The slot count is
 * capped at min(the caller's texture budget, PLATREVAMP_ENTITY_NETID_CEIL); a spawn
 * past the cap is culled loudly (2.5.9: an over-budget avatar is a NULL-write
 * segfault in the engine, so the cull happens here, before the glue). */

#include <stdint.h>

/* Facing directions — mirror the engine's DIR_* (constants/map_object.h:5). */
enum {
    PLATREVAMP_DIR_NORTH = 0,
    PLATREVAMP_DIR_SOUTH = 1,
    PLATREVAMP_DIR_WEST = 2,
    PLATREVAMP_DIR_EAST = 3,
    PLATREVAMP_DIR_NONE = -1,
};

/* Ceilings measured in the engine tree (SETTLED §8/§9). */
#define PLATREVAMP_ENTITY_NETID_CEIL 8       /* MAX_CONNECTED_PLAYERS, communication_system.h:6 */
#define PLATREVAMP_ENTITY_LOCALID_BASE 0x100 /* 0xff + slot + 1, the remote-avatar local-id band */

/* Per-entity appearance the glue draws from. Placeholder until Phase 3.6 seats
 * these from the server's per-entity appearance state; today only what the engine
 * needs to build the avatar (CommPlayer_Add). */
typedef struct {
    uint8_t gender;  /* passed to PlayerAvatar_New as TrainerInfo_Gender would be */
    uint8_t version; /* 0 or 1, the game-version split CommPlayer_Add derives */
} platrevamp_entity_appearance;

/* What the model asks the glue to do to a real avatar this frame. */
typedef enum {
    PLATREVAMP_ENTITY_EV_SPAWN = 1, /* create the avatar at (x,z) facing dir */
    PLATREVAMP_ENTITY_EV_STEP,      /* commit one tile: (x,z) is the new tile, dir the heading */
    PLATREVAMP_ENTITY_EV_TURN,      /* face dir without moving */
    PLATREVAMP_ENTITY_EV_DESPAWN,   /* delete the avatar */
} platrevamp_entity_ev_kind;

typedef struct {
    int kind;        /* platrevamp_entity_ev_kind */
    int slot;        /* 0 .. cap-1 */
    int localid;     /* PLATREVAMP_ENTITY_LOCALID_BASE + slot */
    int x, z;        /* tile the event refers to */
    int dir;         /* PLATREVAMP_DIR_* */
    platrevamp_entity_appearance appearance; /* meaningful on SPAWN */
} platrevamp_entity_event;

typedef struct {
    uint32_t id;      /* server entity id occupying this slot */
    int used;         /* 0 free, 1 live */
    int pending_spawn;
    int pending_despawn;
    int rx, rz, rdir; /* rendered (client-visible) tile */
    int tx, tz, tdir; /* server-target tile */
    int speed;        /* 0..4, index into the cadence table */
    int move_timer;   /* frames until the next step is allowed */
    platrevamp_entity_appearance appearance;
} platrevamp_entity_slot;

typedef struct {
    int cap; /* live slot ceiling: min(max_visible, PLATREVAMP_ENTITY_NETID_CEIL) */
    platrevamp_entity_slot slots[PLATREVAMP_ENTITY_NETID_CEIL];
} platrevamp_entity_mgr;

/* Reset the manager. max_visible is the caller's texture budget (2.5.9); it is
 * clamped to [1, PLATREVAMP_ENTITY_NETID_CEIL]. */
void platrevamp_entity_mgr_init(platrevamp_entity_mgr *m, int max_visible);

/* Register a newly-seen entity at (x,z) facing dir. Returns its slot, or -1 if
 * the id is already present or the table is full (a full table is culled loudly
 * to stderr). The rendered and target tiles both start at (x,z,dir); a SPAWN
 * event is emitted on the next _tick(). */
int platrevamp_entity_spawn(platrevamp_entity_mgr *m, uint32_t id, int x, int z, int dir,
                         platrevamp_entity_appearance ap);

/* Update an entity's server-target tile and move speed (a GbaMove). Returns 0,
 * or -1 if no slot holds id — the model never auto-spawns from a move. */
int platrevamp_entity_set_target(platrevamp_entity_mgr *m, uint32_t id, int x, int z, int dir,
                              int speed);

/* Turn an entity in place to face dir, without moving it (an EntityFaceTurn).
 * Leaves the target tile untouched and only updates the target facing, so the
 * next _tick() emits a TURN once the rendered tile has caught up to the target.
 * Returns 0, or -1 if no slot holds id. */
int platrevamp_entity_face(platrevamp_entity_mgr *m, uint32_t id, int dir);

/* Turn an entity in place to look at the tile (px,pz) — what an EntityFaceTurn
 * carrying -1 asks for. Same slot rules as platrevamp_entity_face. */
int platrevamp_entity_face_toward(platrevamp_entity_mgr *m, uint32_t id, int px, int pz);

/* Mark an entity for removal. Returns 0, or -1 if no slot holds id. A DESPAWN
 * event is emitted and the slot freed on the next _tick(). */
int platrevamp_entity_despawn(platrevamp_entity_mgr *m, uint32_t id);

/* Drop every entity at once, without emitting any events. Unlike a despawn, this
 * is not a graceful "the player left" — it is "the world these entities lived in
 * is gone." The fused-build glue calls it when the local player crosses to a new
 * map: the field's object table is torn down and rebuilt (field_map_change.c),
 * taking every remote avatar with it, and the server re-sends the new map's
 * interest set from scratch. Clearing the model here lets those re-sent entities
 * spawn cleanly instead of colliding with stale ids from the old map (a spawn of
 * an already-present id is rejected). The cap is preserved. */
void platrevamp_entity_reset(platrevamp_entity_mgr *m);

/* Advance every live entity one frame: emit pending spawns and despawns, then
 * step each rendered tile toward its target. Writes up to max_out events into
 * out (at most one per slot) and returns the count. */
int platrevamp_entity_tick(platrevamp_entity_mgr *m, platrevamp_entity_event *out, int max_out);

/* Number of live slots. */
int platrevamp_entity_count(const platrevamp_entity_mgr *m);

/* Slot holding id, or -1. */
int platrevamp_entity_slot_of(const platrevamp_entity_mgr *m, uint32_t id);

#endif /* PLATREVAMP_ENTITY_H */
