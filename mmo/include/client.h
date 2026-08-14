/* client.h — the netcode's public C API, for a host that already owns main().
 *
 * Everything under mmo/src except main.c compiles into libplatrevamp.a; this header
 * is its whole surface. The engine (which owns its own boot and frame loop) links
 * the archive and drives a session through four calls — start, pump, poll_event,
 * disconnect — none of which ever block or sleep. `pump` does exactly one
 * non-blocking socket poll and a bounded amount of frame decoding, so it fits
 * inside an engine frame: a dead or silent server costs a dropped frame, never a
 * freeze. State the caller wants to show or react to arrives as an event queue it
 * drains each frame; the coarse status is there for a connection indicator.
 *
 * The FSM this drives is the whole Phase-2 sequence — TCP connect, the P-256
 * session handshake, authenticated login, the game-server handoff, and the game
 * transport's JoinPacket — reusing the codecs in net/session/login/handoff/game.
 * It is the single source of truth for that flow; the CLI (main.c) is a thin
 * front end over it, and so is the test double. */
#ifndef MMO_CLIENT_H
#define MMO_CLIENT_H

#include <stddef.h>

#include "mmo.h"

/* Coarse session status, ordered by progress and suitable to show on screen. */
typedef enum {
    PLATREVAMP_DISCONNECTED = 0, /* no live session (start not called, or torn down) */
    PLATREVAMP_CONNECTING,       /* TCP connect to the login server in flight */
    PLATREVAMP_HANDSHAKING,      /* the P-256 session handshake is running */
    PLATREVAMP_AUTHENTICATING,   /* LoginRequest sent, awaiting LoginResponse */
    PLATREVAMP_AUTHED,           /* logged in; the login session is held idle */
    PLATREVAMP_REQUESTING_GAME,  /* asking the login server for a game-server ticket */
    PLATREVAMP_JOINING_GAME,     /* connecting/handshaking/joining the game server */
    PLATREVAMP_IN_GAME,          /* JoinResponse accepted; standing in the game */
    PLATREVAMP_FAILED            /* terminal failure; see the PLATREVAMP_EV_FAILED event */
} platrevamp_status;

/* How far a session should drive. */
typedef enum {
    PLATREVAMP_MODE_LOGIN_HOLD = 0, /* reach AUTHED and hold the idle login session */
    PLATREVAMP_MODE_GAME_JOIN       /* go all the way to IN_GAME */
} platrevamp_mode;

/* A session target. Strings are copied on start(); the caller need not keep them. */
typedef struct {
    const char  *host;            /* login-server host (also the game host) */
    u16          login_port;      /* login TCP port; 0 -> 2106 */
    u16          game_port;       /* game TCP port; 0 -> whatever the login server advertises */
    const char  *user;            /* account name (ASCII) */
    const char  *pass;            /* account password (ASCII, hashed before send) */
    platrevamp_mode mode;
    int          phase_timeout_s; /* per-step wall-clock budget; 0 -> 10s */
} platrevamp_config;

typedef enum {
    PLATREVAMP_EV_STATUS = 0,     /* the coarse status changed; .status is the new value */
    PLATREVAMP_EV_JOINED,         /* reached IN_GAME; .join carries the JoinResponse */
    PLATREVAMP_EV_FAILED,         /* terminal failure; .message says why */
    PLATREVAMP_EV_DISCONNECTED,   /* a live (authed/in-game) session was closed by the peer */
    /* Remote-entity render events, valid in-game; .entity carries the target. A
     * host (the fused build) turns each into an engine avatar call. The client
     * owns the reconcile model, so these are already tile-quantised, cadence-paced
     * one-tile steps — the interpolation that hides latency happens here, not in
     * the host. */
    PLATREVAMP_EV_ENTITY_SPAWN,   /* create the avatar at .entity.{x,z} facing .dir */
    PLATREVAMP_EV_ENTITY_STEP,    /* commit one tile: .entity.{x,z} is the new tile */
    PLATREVAMP_EV_ENTITY_TURN,    /* face .entity.dir without moving */
    PLATREVAMP_EV_ENTITY_DESPAWN, /* delete the avatar in .entity.slot */
    /* The server rejected or corrected the LOCAL player's movement. The overworld
     * is server-authoritative: the client predicts each step and animates it at
     * once, then sends it up, but the server owns the verdict. It stays silent on
     * an accepted step (only observers are told); on a reject — a wall it sees, a
     * position desync, a script lock — it snaps the player back with its
     * authoritative tile, and that snap-back surfaces here. .entity.{x,z} is the
     * tile to return to and .entity.dir the facing; .slot and .localid are unused
     * (-1). A host applies it to its own avatar, not to a remote slot. */
    PLATREVAMP_EV_SELF_CORRECT,
    /* The server warped the local player to a new map. The overworld is
     * server-authoritative, so a door, staircase, ledge or script no longer moves
     * the player by a local warp-table lookup: the server runs the transition and
     * places the player, and the client obeys. This fires once the transition has
     * completed — the client has re-requested its player and the server has re-sent
     * the map, the player's own avatar and the new map's entities. .warp carries
     * the destination the server chose: {region,bank,map} (raw server ids; a DS
     * map header is the next task's) and {x,z,dir} the placed tile and facing. A
     * host loads that map and seats the avatar there; the remote-entity model has
     * already been reset for the new map's interest set. */
    PLATREVAMP_EV_WARP,

    /* The server's scene for the current map. Fires when a new current map is
     * seated — the join's primary LoadMap, a warp arrival's primary LoadMap, and a
     * seamless map-edge crossing — carrying the server-owned lighting, weather,
     * map type and (on a GBA map) the grid dimensions and encounter type in .map.
     * A host applies this instead of the local map file's own scene. Raw server
     * ordinals (Weather/Lighting/MapType/EncounterType.kt); a DS renderer maps them
     * to its own weather/lighting the way it maps a species id. Fires before the
     * JOINED or WARP that shares the same load, so the scene is known first. */
    PLATREVAMP_EV_MAP,

    /* The server changed the weather under the player mid-map (MapWeatherModeSet
     * 0xC1 or OverworldWeatherControl 0x1E), independent of a map load. .weather
     * carries which packet and its fields; a host re-applies the effect. */
    PLATREVAMP_EV_WEATHER,

    /* The server started a battle (BattleFieldStatePacket 0x30). The overworld is
     * server-authoritative: a wild encounter no longer begins from a local RNG
     * roll on a grass step — it begins because the server decided one did and sent
     * this. .encounter.wild tells a wild encounter from a trainer battle. The
     * battle scene itself is a later phase; this is the overworld's notice that a
     * battle has begun. */
    PLATREVAMP_EV_ENCOUNTER,

    /* The server set or cleared one story-progress flag mid-world
     * (StoryFlagUpdatePacket 0x2A). Progression is the server's: the flag store
     * has already been updated when this fires, and .story carries the change so a
     * host can re-evaluate what an NPC/object/branch shows. Flags in the join
     * world-state block seed the store silently (no per-flag event); this is only
     * for a live delta after the player is in the world. */
    PLATREVAMP_EV_STORY_FLAG
} platrevamp_event_kind;

typedef struct {
    platrevamp_event_kind kind;
    platrevamp_status     status;        /* valid for PLATREVAMP_EV_STATUS */
    char               message[128];  /* valid for PLATREVAMP_EV_FAILED / _DISCONNECTED */
    struct {
        s32 playtime;
        s32 reward_points;
        s32 balance;
    } join;                           /* valid for PLATREVAMP_EV_JOINED */
    struct {
        int slot;      /* 0..7, the compact render slot */
        int localid;   /* map-object local id: 0x100 + slot (the remote-avatar band) */
        int x, z;      /* tile the event refers to (field x, field z) */
        int dir;       /* engine facing DIR_* (NORTH=0/SOUTH=1/WEST=2/EAST=3) */
        int gender;    /* appearance seat (placeholder until Phase 3.6) */
        int version;   /* dp-sprite selector (placeholder until Phase 3.6) */
    } entity;                         /* valid for PLATREVAMP_EV_ENTITY_* */
    struct {
        int region;    /* server region id */
        int bank;      /* server bank id */
        int map;       /* server map id (untranslated; a DS header is the next task) */
        int x, z;      /* tile the server placed the player on (field x, z) */
        int dir;       /* engine facing DIR_* (NORTH=0/SOUTH=1/WEST=2/EAST=3) */
        int seamless;  /* 1 = a LoadMap-less map-edge crossing predicted from the
                        * connection table; 0 = a full server warp arrival */
    } warp;                           /* valid for PLATREVAMP_EV_WARP */
    struct {
        int region, bank, map;        /* the map this scene belongs to */
        int is_nds;                   /* 1 = NDS map body, 0 = GBA */
        int weather;                  /* Weather ordinal */
        int lighting;                 /* Lighting ordinal */
        int map_type;                 /* MapType ordinal */
        int encounter_type;           /* EncounterType ordinal (GBA; 0 on NDS) */
        int width, height;            /* grid dimensions (GBA; 0 on NDS) */
    } map;                            /* valid for PLATREVAMP_EV_MAP */
    struct {
        int source;                   /* 0 = MapWeatherModeSet, 1 = WeatherControl */
        int mode;                     /* MapWeatherModeSet.mode (source 0) */
        int enabled;                  /* MapWeatherModeSet.enabled (source 0) */
        int effect;                   /* WeatherControl.effectType (source 1) */
    } weather;                        /* valid for PLATREVAMP_EV_WEATHER */
    struct {
        int wild;                     /* 1 = wild encounter, 0 = trainer battle */
        int background;               /* battle backdrop selector */
    } encounter;                      /* valid for PLATREVAMP_EV_ENCOUNTER */
    struct {
        int region;                   /* server region id the flag belongs to */
        int flag_id;                  /* region-scoped GBA story-flag id */
        int enabled;                  /* 1 = set, 0 = cleared */
    } story;                          /* valid for PLATREVAMP_EV_STORY_FLAG */
} platrevamp_event;

/* The server's authoritative overworld state, consumed from the select/resync
 * world-state block (Phase 4.2) and translated to engine ids through the 4.1 id
 * map where a translation exists. `valid` is 0 until the block has been consumed;
 * a host reads this on the JOINED event to seat the session from server truth
 * instead of a local placeholder.
 *
 * Species and items are ENGINE ids (0 = the server id had no verified engine
 * correspondence — a Gen-3-only key item, say — counted rather than guessed).
 * Position and money are raw server values: the server map id is not yet
 * translated to an engine map header (Phase 4.4/4.5), and party species/bag items
 * are held for the phases that seat them (party -> Phase 6, bag -> Phase 8). The
 * flag/var counts are a summary; the full server-owned progression store (the
 * world-flag table, the set story flags and the story variables) is
 * platrevamp_client_story_store, read on JOINED and never written back. */
typedef struct {
    int valid;
    int region;               /* server region id */
    int bank_id;              /* server bank id (identifies a GBA map with map_id) */
    int map_id;               /* server map id (untranslated; Phase 4.5) */
    int x, y, z;              /* server tile */
    /* The current map's server-owned scene, seated from its LoadMap. Raw server
     * ordinals; 0 on the GBA-only fields when the current map is an NDS map. */
    int map_is_nds;
    int weather, lighting, map_type, encounter_type;
    int map_width, map_height;
    s32 money;
    int gender;
    int party_count;          /* party members present (<= 6) */
    u16 party_species[6];     /* engine species ids; 0 = untranslatable */
    int party_untranslatable; /* party species with no engine id */
    int item_count;           /* bag stacks on the wire */
    int item_untranslatable;  /* stacks whose item id had no engine id */
    int flag_count;           /* story flags set (enabled) — summary of the store */
    int var_count;            /* story variables received — summary of the store */
} platrevamp_world_state;

/* --- the server-owned progression store ---------------------------------- *
 *
 * The overworld's flag and story state belongs to the server. The client reads
 * it from the world-state block — the world-flag table (WorldFlagTableReset
 * 0x0A), the set story flags (StoryFlagUpdate 0x2A) and the story variables (the
 * LocalPlayerState variable list) — and from live StoryFlagUpdate deltas while in
 * the world. It never writes progression back: the whole world-state/flags packet
 * group is s2c-only, so there is no wire path to mutate a server flag or var, and
 * the store exposes reads alone. A host renders story-conditional content
 * (which NPCs, objects and branches appear) by consulting this, not by deciding
 * locally. */
#define PLATREVAMP_WORLD_FLAG_GROUPS 8    /* the server sends 4; headroom for more */
#define PLATREVAMP_WORLD_FLAG_BLOCK  256  /* max bytes per inflated flag block (server: 67) */
#define PLATREVAMP_STORY_FLAG_MAX    512  /* set story flags held; overflow is flagged */
#define PLATREVAMP_STORY_VARS        256  /* GBA var range 0x4000..0x40ff */

typedef struct {
    int region;                        /* the region this state is scoped to */
    /* World-flag table: the inflated flag blocks, one per group (0x0A). */
    u8  flag_block[PLATREVAMP_WORLD_FLAG_GROUPS][PLATREVAMP_WORLD_FLAG_BLOCK];
    int flag_block_len[PLATREVAMP_WORLD_FLAG_GROUPS];
    int flag_group_count;
    /* Story flags currently set (0x2A); a clear removes one. */
    int set_flag[PLATREVAMP_STORY_FLAG_MAX];
    int set_flag_count;
    int flag_overflow;                 /* set flags dropped for want of room */
    /* Story variables (GBA 0x4000+key), indexed by the wire key 0..255. */
    s16 var[PLATREVAMP_STORY_VARS];
    u8  var_present[PLATREVAMP_STORY_VARS];
    int var_count;                     /* variables present */
} platrevamp_story_store;

typedef struct platrevamp_client platrevamp_client;

/* Allocate an idle client, or NULL on out-of-memory. */
platrevamp_client *platrevamp_client_new(void);

/* Tear down any live session and free the client. */
void platrevamp_client_free(platrevamp_client *c);

/* Begin the session described by cfg (copied). Non-blocking: it kicks off the
 * connect and returns 0. Returns -1 only if the connect could not even be
 * started, in which case the status is already FAILED and an PLATREVAMP_EV_FAILED
 * event is queued. */
int platrevamp_client_start(platrevamp_client *c, const platrevamp_config *cfg);

/* Advance the session by one frame's worth of I/O. Never blocks, never sleeps.
 * Call once per frame; it is a no-op on a terminal (DISCONNECTED/FAILED) client. */
void platrevamp_client_pump(platrevamp_client *c);

/* Dequeue one pending event into *ev. Returns 1 if one was written, 0 if the
 * queue is empty. Drain it in a loop each frame after pumping. */
int platrevamp_client_poll_event(platrevamp_client *c, platrevamp_event *ev);

/* The current coarse status, for a connection indicator. */
platrevamp_status platrevamp_client_status(const platrevamp_client *c);

/* Close the session (TCP FIN) and return the client to DISCONNECTED. Safe to
 * call at any time; a fresh start() reuses the same handle. */
void platrevamp_client_disconnect(platrevamp_client *c);

/* A human-readable name for a status, for logs and the on-screen indicator. */
const char *platrevamp_status_name(platrevamp_status s);

/* Adopt an already-connected socket as the login stream and begin the handshake,
 * skipping the TCP connect. For tests that drive the FSM over a socketpair, and
 * for a host that opens its own socket. cfg is copied as in start(); its host and
 * ports are unused. Returns 0, or -1 if the client is not idle. */
int platrevamp_client_attach_fd(platrevamp_client *c, int fd, const platrevamp_config *cfg);

/* Send the local player's confirmed one-tile step to the server. `from_x`/`from_z`
 * are the tile the player just LEFT (the field's x and z map axes; z is the
 * server's y, its north-south axis); `dir` is the engine facing DIR_* stepped
 * (NORTH=0, SOUTH=1, WEST=2, EAST=3); `running` is nonzero for a run. Frames a
 * MovementPacket and queues it. No-op returning -1 unless the session is IN_GAME;
 * returns 0 on success, or -1 (tearing the session down) if the send failed. */
int platrevamp_client_send_move(platrevamp_client *c, int from_x, int from_z,
                             int dir, int running);

/* Send a chat line. A line beginning with '/' is a server command (e.g.
 * "/testbattle" to start a wild battle for a developer character). Frames a
 * ChatMessageSendPacket and queues it. No-op returning -1 unless IN_GAME; returns
 * 0 on success, or -1 (tearing the session down) if the send failed. */
int platrevamp_client_send_chat(platrevamp_client *c, const char *text);

/* Report the local player's own spawn tile — the tile the server placed it on,
 * read from the self LoadEntity in the join burst. `x`/`z` are the field axes
 * (z is the server's y). This is the authoritative from-tile the server validates
 * a MovementPacket against; a caller with no other position source (the full
 * world-state block lands in Phase 4.2) can seed its first accepted step from it.
 * Returns 0 and writes *x/*z when known, or -1 before the join burst has placed
 * the player (either pointer may be NULL). */
int platrevamp_client_self_tile(const platrevamp_client *c, int *x, int *z);

/* The world-state snapshot consumed from the select/resync block, or NULL if the
 * block has not been consumed on this session. Valid from the JOINED event
 * onward; the returned pointer is owned by the client and stays live until the
 * next start(). */
const platrevamp_world_state *platrevamp_client_world_state(const platrevamp_client *c);

/* The server-owned progression store (see platrevamp_story_store). Never NULL; it is
 * zeroed until the world-state block seeds it. The pointer is owned by the client
 * and stays live until the next start(). */
const platrevamp_story_store *platrevamp_client_story_store(const platrevamp_client *c);

/* 1 if the story flag `flag_id` (a region-scoped GBA id) is set, else 0. */
int platrevamp_story_flag_is_set(const platrevamp_story_store *s, int flag_id);

/* Read the story variable `var_id` — the full GBA id (0x4000..0x40ff) or its
 * 0..255 offset. Returns 1 and writes *out if present, else 0 (out untouched). */
int platrevamp_story_var_get(const platrevamp_story_store *s, int var_id, s16 *out);

/* Read bit `bit` (0-based) of world-flag `group`. Returns 0 or 1, or -1 if the
 * group or bit is out of the range the store holds. */
int platrevamp_world_flag_bit(const platrevamp_story_store *s, int group, int bit);

/* Drop every tracked remote entity at once. The fused-build glue calls this when
 * the local player crosses to a different map: the engine tears down and rebuilds
 * the field's object table, so the old map's remote avatars are gone and the
 * server re-streams the new map's interest set. Clearing the model here keeps a
 * re-sent entity from colliding with a stale id left over from the old map. Any
 * still-queued ENTITY_* events are dropped too, since they name avatars in a table
 * that no longer exists. Safe to call in any phase (a no-op off IN_GAME). */
void platrevamp_client_reset_entities(platrevamp_client *c);

#endif /* MMO_CLIENT_H */
