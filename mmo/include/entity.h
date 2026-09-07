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
 * capped at PLATREVAMP_ENTITY_NETID_CEIL below; a spawn past the cap is culled
 * loudly here, and the glue culls again against the live free-slot count of the
 * map's object table, because the engine's answer to a full one is a NULL that
 * PlayerAvatar_AddMapObject writes straight through. */

#include <stdint.h>

#include "game.h"

/* Facing directions — mirror the engine's DIR_* (constants/map_object.h:5). */
enum {
    PLATREVAMP_DIR_NORTH = 0,
    PLATREVAMP_DIR_SOUTH = 1,
    PLATREVAMP_DIR_WEST = 2,
    PLATREVAMP_DIR_EAST = 3,
    PLATREVAMP_DIR_NONE = -1,
};

/* Ceilings measured in the engine tree (SETTLED §8/§9).
 *
 * The slot ceiling used to cite MAX_CONNECTED_PLAYERS (communication_system.h:6)
 * and that was wrong: nothing on this path goes near the DS comm layer -- the
 * glue draws through PlayerAvatar_New and the map object table, and
 * MAX_CONNECTED_PLAYERS is referenced only by comm_player_manager.c, the
 * underground and the communication_* files.
 *
 * Twelve is measured, not inherited. It is the largest crowd that walks a map
 * with none of the overworld's pools running out, with those pools at the sizes
 * this build gives them (mods/platrevamp/src/platrevamp_crowd.c: 80 map objects, 88
 * animation managers, the most the field heaps will pay for). At sixteen the
 * map's own streamed objects start losing their places in the table. The five
 * busiest maps in the game are worse than that at any crowd size -- they are
 * short of object slots with nobody else on them at all -- and fixing that needs
 * the field heaps raised, which is Phase 6.7.3's. */
#define PLATREVAMP_ENTITY_NETID_CEIL 12
#define PLATREVAMP_ENTITY_LOCALID_BASE 0x100 /* 0xff + slot + 1, the remote-avatar local-id band */

/* Bytes kept for a peer's display name, terminator included: the server's cap
 * counts characters, so the buffer is three UTF-8 bytes per one of them. */
#define PLATREVAMP_ENTITY_NAME_MAX MMO_TEXT_BYTES(MMO_CHAR_NAME_MAX)

/* Per-entity appearance the glue draws from. Gender picks one of the two
 * trainer models; has_body/gfx seat an object-event sprite on top when the
 * kept SkinSet named one. The SkinSet itself is carried so a later screen
 * can still read the cosmetics the body did not consume. */
typedef struct {
    uint8_t gender;  /* passed to PlayerAvatar_New as TrainerInfo_Gender would be */
    uint8_t version; /* 0 or 1, the game-version split CommPlayer_Add derives */
    /* The peer's display name, exactly as LoadEntity carried it: the codec
     * transcodes the server's UTF-16 to UTF-8 (codec.c, mmo_get_utf16_nt), so
     * this is NUL-terminated UTF-8. A name that does not fit is cut on a code
     * point boundary rather than dropped, and a name at the server's own cap
     * fits. Empty when the server sent none. */
    char name[PLATREVAMP_ENTITY_NAME_MAX];
    uint8_t has_body; /* 1 when gfx is an explicit catalog body, not the gender default */
    int     gfx;      /* object-event graphics id to seat; meaningful when has_body */
    mmo_skin_set skins; /* kept verbatim from LoadEntity */
    /* The Pokemon walking behind this peer, already resolved to the graphics id
     * a filled package planted (mmo_follower_gfx). Resolved where the packet is
     * read rather than where the object is seated, so the glue never has to
     * know what a dex id is.
     *
     * The FLAG is what says there is one, not a sentinel in the id: zero is a
     * real object-event graphics id, and an appearance built by a caller that
     * predates this field is all zeroes. */
    uint8_t has_follower;
    int     follower_gfx;
} platrevamp_entity_appearance;

/* Move speeds, the engine's CommPlayerLocation.moveSpeed. Each is an index into
 * the frames-per-tile table (comm_player_manager.c:677) and, on the drawing
 * side, picks the movement action a peer crosses the tile with -- the two have
 * to agree or the animation is cut short or left hanging. */
enum {
    PLATREVAMP_ENTITY_SPEED_FASTEST = 0, /* 2 frames a tile */
    PLATREVAMP_ENTITY_SPEED_RUN = 1,     /* 4, MOVEMENT_ACTION_RUN */
    PLATREVAMP_ENTITY_SPEED_WALK = 2,    /* 8, MOVEMENT_ACTION_WALK_NORMAL */
    PLATREVAMP_ENTITY_SPEED_SLOW = 3,    /* 16, MOVEMENT_ACTION_WALK_SLOW */
};

/* What the model asks the glue to do to a real avatar this frame. */
typedef enum {
    PLATREVAMP_ENTITY_EV_SPAWN = 1, /* create the avatar at (x,z) facing dir */
    PLATREVAMP_ENTITY_EV_STEP,      /* commit one tile: (x,z) is the new tile, dir the heading */
    PLATREVAMP_ENTITY_EV_TURN,      /* face dir without moving */
    PLATREVAMP_ENTITY_EV_DESPAWN,   /* delete the avatar */
    PLATREVAMP_ENTITY_EV_PLACE,     /* set the avatar down at (x,z); no walk to it */
} platrevamp_entity_ev_kind;

typedef struct {
    int kind;        /* platrevamp_entity_ev_kind */
    int slot;        /* 0 .. cap-1 */
    int localid;     /* PLATREVAMP_ENTITY_LOCALID_BASE + slot */
    int x, z;        /* tile the event refers to */
    int dir;         /* PLATREVAMP_DIR_* */
    int speed;       /* PLATREVAMP_ENTITY_SPEED_*, the pace this step was timed at */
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
    int pending_place; /* the target was set down at, not walked to */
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

/* Put an entity down on (x,z) facing dir rather than walking it there -- what a
 * whole-pose update asks for, and what the game client does with one: it drops
 * the entity's queued walk and places it. Returns 0, or -1 if no slot holds id.
 * The next _tick() emits a PLACE, or folds it into a spawn that has not gone
 * out yet. */
int platrevamp_entity_place(platrevamp_entity_mgr *m, uint32_t id, int x, int z, int dir);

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

/* The live table as SPAWN-shaped events at each slot's current rendered tile
 * and appearance, without advancing timers or consuming pending_spawn. A slot
 * marked to leave is omitted. The fused glue uses this to seat peers whose
 * spawn event arrived before the field was safe to touch. */
int platrevamp_entity_snapshot(const platrevamp_entity_mgr *m, platrevamp_entity_event *out,
                            int max_out);

/* Number of live slots. */
int platrevamp_entity_count(const platrevamp_entity_mgr *m);

/* Slot holding id, or -1. */
int platrevamp_entity_slot_of(const platrevamp_entity_mgr *m, uint32_t id);

#endif /* PLATREVAMP_ENTITY_H */
