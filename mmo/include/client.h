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
/* For PLATREVAMP_ENTITY_NAME_MAX: the render events below carry a peer's name at
 * the width the model holds it, rather than repeating the number here. */
#include "entity.h"
#include "game.h"
#include "battle_anim.h"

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
    PLATREVAMP_MODE_GAME_JOIN,      /* go all the way to IN_GAME */
    PLATREVAMP_MODE_CREATE_CHAR     /* join the game server, submit a character, stop */
} platrevamp_mode;

/* A session target. Strings are copied on start(); the caller need not keep
 * them. There is no server address here. This client dials the one it was built
 * with -- endpoint.h -- and a caller cannot point it anywhere else, which is
 * why the field a caller would fill in does not exist rather than being
 * ignored. */
typedef struct {
    const char  *user;            /* account name (ASCII) */
    const char  *pass;            /* account password (ASCII, hashed before send) */
    platrevamp_mode mode;
    int          phase_timeout_s; /* per-step wall-clock budget; 0 -> 10s */
    /* A join whose character lives in a region this build cannot draw ends the
     * session with a readable explanation rather than a blank map (region.h
     * holds the roster and the sentence). Set this to look at such a session
     * anyway: the world state still decodes, there is simply nothing to render.
     * A player never sets it; it is for driving a region under development. */
    int          allow_undrawable_region;
    /* CREATE_CHAR: the character to submit. `create_name` is copied on start().
     * `create_region` < 0 means the one selectable row. `create_skin_region` < 0
     * means the starting region. Each set bit of `create_skin_mask` (0..11)
     * takes a packed word from `create_skin_word` — type in bits 0-9, colour
     * in 10-15 — the same packing the SkinSet reader already walks. */
    const char  *create_name;
    int          create_gender;       /* 0 male, 1 female */
    int          create_region;
    int          create_skin_region;
    u16          create_skin_mask;
    u16          create_skin_word[12];
    /* Whether this client runs the game's own field scripts. The fused client
     * does (its engine carries the VM); the headless CLI does not, because it
     * has no engine at all. It is declared to the server once, in front of the
     * first map-entry script, so exactly one of the two runs a cutscene and
     * never both. Default 0. */
    int          local_scripts;
    /* Which character a join selects. `select_how` is 0 (first row of the
     * ordered list), 1 (`select_name`), 2 (`select_index`, 0-based) or 3
     * (`select_region`, a wire region id). 4 means more than one was set
     * and the join refuses rather than guessing. */
    const char  *select_name;
    int          select_index;
    int          select_region;
    int          select_how;
} platrevamp_config;

#define PLATREVAMP_SELECT_FIRST  0
#define PLATREVAMP_SELECT_NAME   1
#define PLATREVAMP_SELECT_INDEX  2
#define PLATREVAMP_SELECT_REGION 3
#define PLATREVAMP_SELECT_MANY   4
#define PLATREVAMP_SELECT_BAD    5
#define PLATREVAMP_SELECT_HOLD   6  /* list arrived; the host picks or creates */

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
    PLATREVAMP_EV_ENTITY_PLACE,   /* set the avatar down on .entity.{x,z}, no walk */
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

    /* One packet of the battle-event stream arrived (a delta, a move, a switch,
     * a reward, a prompt, a slot event, or the bulk state that closes the
     * fight). The live field has already been updated — read it with
     * platrevamp_client_battle_field() — and .battle names the opcode so a host
     * can animate in order. */
    PLATREVAMP_EV_BATTLE_EVENT,

    /* The server put the player back in the overworld (EntityPresence 0x0F with
     * the overworld status, for the local player's own entity). The battle is
     * over — who won, and what it cost, is carried by the packets that came
     * before it, not by this. The client has already told the server it is back
     * on the map when this fires; a host tears its battle scene down. */
    PLATREVAMP_EV_BATTLE_END,

    /* The server set or cleared one story-progress flag mid-world
     * (StoryFlagUpdatePacket 0x2A). Progression is the server's: the flag store
     * has already been updated when this fires, and .story carries the change so a
     * host can re-evaluate what an NPC/object/branch shows. Flags in the join
     * world-state block seed the store silently (no per-flag event); this is only
     * for a live delta after the player is in the world. */
    PLATREVAMP_EV_STORY_FLAG,

    /* The server changed the party (PokemonContainerPacket 0x13, container
     * PARTY): a heal, a catch, a level, a swap. The party the client holds has
     * already been updated when this fires — read it with platrevamp_client_party()
     * — so a host redraws whatever shows it. The container in the join
     * world-state block seats the party silently; this is only for a live change
     * after the player is in the world. */
    PLATREVAMP_EV_PARTY,

    /* The server changed the PC (PokemonContainerPacket 0x13, container PC): a
     * deposit, a withdrawal, a monster moved between boxes. The storage the
     * client holds has already been updated when this fires — read it with
     * platrevamp_client_storage(). The container in the join world-state block seats
     * the PC silently; this is only for a live change. */
    PLATREVAMP_EV_STORAGE,

    /* The server changed the bag (ItemStacks 0x40, or a single-stack update
     * on 0x42). The bag the client holds has already been updated when this
     * fires — read it with platrevamp_client_bag(). The snapshot in the join
     * world-state block seats the bag silently; this is only for a live change. */
    PLATREVAMP_EV_BAG,

    /* The server set the cash balance (LocalCharacterDelta 0x0C, mask bit
     * 0x1). The world-state snapshot already holds it from LocalPlayerState;
     * this is only for a live change after the player is in the world.
     * .money is the new absolute balance. */
    PLATREVAMP_EV_MONEY,

    /* The server opened or closed a mart (s2c 0x23). The catalog the client
     * holds has already been updated when this fires — read it with
     * platrevamp_client_shop(). A close leaves valid set and open cleared. */
    PLATREVAMP_EV_SHOP,

    /* A party monster gained a move (MoveLearnPromptPacket 0x17). When
     * .move_learn.slot is a slot the move is already in it and nothing is owed —
     * the server has decided. When it is PLATREVAMP_MOVE_LEARN_NO_SLOT the moveset
     * was full and the server is waiting: the host draws the four moves the
     * monster holds beside the new one and answers with
     * platrevamp_client_reply_move_learn(). Until it does,
     * platrevamp_client_move_learn_pending() returns the offer. */
    PLATREVAMP_EV_MOVE_LEARN,

    /* The server answered a breeding pairing (BreedingForecastPacket 0x73). The
     * forecast the client holds has already been updated when this fires — read
     * it with platrevamp_client_breeding_forecast(). .breeding says whether the
     * pairing produces anything at all. */
    PLATREVAMP_EV_BREEDING_FORECAST,

    /* The server sent the incubator slots (EggIncubatorSlotsPacket 0x7E): how
     * many there are and how much wear each has left. Read them with
     * platrevamp_client_incubators(). */
    PLATREVAMP_EV_EGG_INCUBATORS,

    /* An egg in the party hatched. The server owns this: the client holds a party
     * member with its egg flag set, and this fires when a container arrives with
     * the flag cleared on that same monster id. The party has already been
     * updated, so .hatch.party_index names what to draw. */
    PLATREVAMP_EV_EGG_HATCH,

    /* The server has decided a monster evolves (EvolutionPromptPacket 0x18) and
     * named the species it becomes. Nothing is applied to the party here: the
     * event carries what to draw, and the monster the client holds keeps the
     * species it had until the server sends the container back. The host plays
     * the evolution and answers with platrevamp_client_reply_evolution(); until it
     * does, platrevamp_client_evolution_pending() returns the prompt. */
    PLATREVAMP_EV_EVOLUTION,

    /* The character list is in hand. On a CREATE_CHAR session this still
     * fires only after a create that made the count go up. On a join that
     * held for a pick (PLATREVAMP_SELECT_HOLD) it fires when the list first
     * arrives — empty is a new account's first screen — and again after a
     * create the host submitted from that screen. .character carries the
     * count and, after a create, the name that was sent. The full list is
     * platrevamp_client_characters(). */
    PLATREVAMP_EV_CHARACTERS,

    /* The server delivered a chat line (ChatMessagePacket 0x09). .chat is
     * the line; the last PLATREVAMP_CHAT_LOG of them are also
     * platrevamp_client_chat(). A join notice and a player line use the same
     * event — .chat.type says which channel. */
    PLATREVAMP_EV_CHAT,

    /* The server sent a dialog box (s2c 0x21) or the script lock (s2c
     * 0x0E). The box the client holds has already been updated — read
     * it with platrevamp_client_dialog(). .dialog says whether this packet
     * opened a resolvable line, closed the box, or changed the lock. */
    PLATREVAMP_EV_DIALOG,

    /* The server sent a scripted movement sequence (s2c 0x0D). The
     * store the client holds has already been updated — read it with
     * platrevamp_client_script_move(). */
    PLATREVAMP_EV_SCRIPT_MOVE,

    /* The server sent objective progress (s2c 0xD3 bulk replace, or
     * s2c 0xD4 one upsert). The store the client holds has already
     * been updated — read it with platrevamp_client_objectives(). The
     * join's empty 0xD3 seeds it silently; this is only a live
     * change after the player is in the world. */
    PLATREVAMP_EV_OBJECTIVE,

    /* The server sent the friends list (s2c 0x63 replace or upsert,
     * 0x64 one insert, 0x65 one delete, 0x66 one online bit). The
     * store the client holds has already been updated — read it
     * with platrevamp_client_friends(). The join's 0x63 seeds it
     * silently; this is only a live change after the player is in
     * the world. */
    PLATREVAMP_EV_FRIENDS,

    /* The server sent guild membership (s2c 0x80), a profile (0x81),
     * a member list or row (0x88 / 0x83), a rank or drop (0x84 /
     * 0x85), a presence bit (0x86), or the activity log (0x89). The
     * store the client holds has already been updated — read it
     * with platrevamp_client_guild(). The join's 0x80 seeds it
     * silently; this is only a live change after the player is in
     * the world. */
    PLATREVAMP_EV_GUILD,

    /* The server sent a mailbox page (s2c 0x97), the three counts
     * (0x98), a compose result (0x96) or one opened letter (0x99).
     * The store the client holds has already been updated — read
     * it with platrevamp_client_mail(). The join's 0x98 / 0x97 seed
     * it silently; this is only a live change after the player is
     * in the world. */
    PLATREVAMP_EV_MAIL,

    /* The server sent a link snapshot (s2c 0xD0), one member
     * (0xD1), a drop (0xD2) or a new captain (0xDA). The store
     * the client holds has already been updated — read it with
     * platrevamp_client_link(). A join starts out of a link; this
     * is a live change after the player is in the world. */
    PLATREVAMP_EV_LINK,

    /* The server raised a menu, list, prompt or scale outside
     * dialog (s2c 0x58 / 0x59 / 0x5A / 0x5B / 0x5C / 0xD6 /
     * 0xD8 / 0xD9 / 0xF1). The store the client holds has
     * already been updated — read it with platrevamp_client_ui().
     * The join's empty 0x59 pair and 0xF1 seed it silently;
     * this is only a live change after the player is in the
     * world. */
    PLATREVAMP_EV_UI,

    /* The server sent a digest, a chunked transfer, a stream
     * chunk or an image chunk (s2c 0xA6 / 0xA7 / 0xAB / 0xAC /
     * 0x77 / 0xF6). The store the client holds has already
     * been updated — read it with platrevamp_client_sync(). Join
     * does not send these; this is a live change after the
     * player is in the world. */
    PLATREVAMP_EV_SYNC,

    /* The server sent a rental offer (s2c 0x71), a page of
     * tournaments (0x75), one tournament's entry count (0x78),
     * a bracket (0x7B) or a score board (0xA4). The store the
     * client holds has already been updated — read it with
     * platrevamp_client_compete(). Join sends none of these; every
     * one is a live change after the player is in the world. */
    PLATREVAMP_EV_COMPETE,
    PLATREVAMP_EV_GM,

    /* The server seated the local script VM's flags and vars
     * (s2c 0xCB), which it does once per join before the map
     * loads. The store the client holds has already been
     * updated — read it with platrevamp_client_script_state() —
     * and a host writes it into the engine's own VarsFlags
     * block so the scene the player walks into is the one
     * their progress earned. */
    PLATREVAMP_EV_SCRIPT_STATE,

    /* Another player has offered a battle (s2c 0x50). Nothing has
     * started: the server is holding the offer until this client
     * answers with platrevamp_client_reply_duel(). The offer is held
     * too — read it with platrevamp_client_duel_pending() — and it
     * lapses on the server's own clock if no answer comes. */
    PLATREVAMP_EV_DUEL_INVITE,

    /* The answer to a challenge this client made (s2c 0x51):
     * .duel.outcome is MMO_DUEL_DECLINED, _ACCEPTED or _LAPSED. An
     * accept is followed by PLATREVAMP_EV_LINK_BATTLE; the other two
     * are the end of it. */
    PLATREVAMP_EV_DUEL_OUTCOME,

    /* The server seated a native link battle (s2c 0xC6). Both
     * players' engines fight it between them: .link_battle.net_id
     * says which side this client is, and net id 0 is the one whose
     * engine computes. The opponent's party has already been stored
     * — read it with platrevamp_client_link_battle() — and the blobs
     * that carry the fight arrive on 0xC7, drained with
     * platrevamp_client_link_recv(). */
    PLATREVAMP_EV_LINK_BATTLE,

    /* The link battle ended, from this side's point of view: either
     * the peer left (a 0xC7 of kind LEAVE) or this client reported
     * its own result. The seat is already cleared when this fires. */
    PLATREVAMP_EV_LINK_BATTLE_END,

    /* The direct trade moved: the table opened, the peer's offered
     * record arrived (s2c 0x52), the peer confirmed, the swap was
     * written, or the whole thing was cancelled (s2c 0x6A). The
     * store the client holds has already been updated — read it
     * with platrevamp_client_trade(). An invitation is not this
     * event: it arrives as PLATREVAMP_EV_DUEL_INVITE with
     * .duel.request_type 1, answered with
     * platrevamp_client_trade_action(). */
    PLATREVAMP_EV_TRADE,

    /* The global trade link answered: the session opened (s2c
     * 0xDC), a search page arrived (s2c 0x9B) or the trade log
     * came back (s2c 0x5E). The store the client holds has
     * already been updated — read it with platrevamp_client_gtl(). */
    PLATREVAMP_EV_GTL,

    /* The link Super Contest moved: this client was queued, was told how
     * many are waiting, or has been seated in one. Read the whole of it
     * with platrevamp_client_contest(). */
    PLATREVAMP_EV_CONTEST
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
        int speed;     /* PLATREVAMP_ENTITY_SPEED_*: the pace the model timed this
                        * step at, and the pace the host has to draw it at */
        int gender;    /* which trainer model to build the avatar from, as the
                        * spawn packet gave it: 0 male, 1 female */
        int version;   /* dp-sprite selector; no packet carries one yet */
        int has_body;  /* 1 when gfx is an explicit catalog body */
        int gfx;       /* object-event graphics id; meaningful when has_body */
        /* The Pokemon walking behind this peer: `has_follower` says whether
         * there is one and `follower_gfx` is the object-event graphics id a
         * filled package planted for it. Already resolved from the dex id, the
         * form, the gender and the shiny bit the spawn packet carried, so the
         * glue seats an object and never has to know what a species is. */
        int has_follower;
        int follower_gfx;
        /* The peer's display name as the spawn packet carried it, Latin-1 and
         * NUL-terminated (see platrevamp_entity_appearance). It rides the slot's
         * appearance, so every ENTITY_* event for a live slot carries it, not
         * only the spawn; empty when the packet carried no name. */
        char name[PLATREVAMP_ENTITY_NAME_MAX];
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
        int foe_species;              /* first revealed opponent; 0 if unread */
        int foe_level;
    } encounter;                      /* valid for PLATREVAMP_EV_ENCOUNTER */
    struct {
        int opcode;                   /* the s2c opcode that arrived */
        u32 entity_id;                /* primary entity; 0 if the packet names none */
        int move;                     /* 0x33 source move; else 0 */
        int kind;                     /* 0x33 kind, 0x32 packed value, 0x31 phase,
                                       * 0x16 mask, 0x34 event type */
        int hp;                       /* resulting hp when the packet names one */
        int n_targets;                /* 0x33 target count */
    } battle;                         /* valid for PLATREVAMP_EV_BATTLE_EVENT */
    struct {
        int region;                   /* server region id the flag belongs to */
        int flag_id;                  /* region-scoped GBA story-flag id */
        int enabled;                  /* 1 = set, 0 = cleared */
    } story;                          /* valid for PLATREVAMP_EV_STORY_FLAG */
    struct {
        int count;                    /* members the party now holds */
        int total;                    /* members the server sent */
    } party;                          /* valid for PLATREVAMP_EV_PARTY */
    struct {
        int count;                    /* monsters the PC now holds */
        int total;                    /* records the last container packet declared */
    } storage;                        /* valid for PLATREVAMP_EV_STORAGE */
    struct {
        int count;                    /* stacks the bag now holds */
        int total;                    /* stacks the last snapshot declared */
    } bag;                            /* valid for PLATREVAMP_EV_BAG */
    struct {
        s32 money;                    /* the new absolute cash balance */
    } money;                          /* valid for PLATREVAMP_EV_MONEY */
    struct {
        int open;                     /* 1 if a catalog is on the counter */
        int count;                    /* lines the client holds */
        int total;                    /* lines the packet declared */
    } shop;                           /* valid for PLATREVAMP_EV_SHOP */
    struct {
        s64 monster_id;               /* the monster that gained the move */
        int slot;                     /* the move slot it went into, or
                                       * PLATREVAMP_MOVE_LEARN_NO_SLOT: an offer */
        int move_id;                  /* server move id, untranslated */
        int engine_move_id;           /* the same move through the 4.1 id map,
                                       * or -1 when it has no engine id */
        int party_index;              /* the party member holding the monster, or
                                       * -1 when it is not in the party the client
                                       * holds */
    } move_learn;                     /* valid for PLATREVAMP_EV_MOVE_LEARN */
    struct {
        int has_preview;              /* 0 = the server will not breed the pair */
        int species;                  /* server National Dex id of the egg */
        int gender_selectable;        /* the gender buttons apply to this pairing */
    } breeding;                       /* valid for PLATREVAMP_EV_BREEDING_FORECAST */
    struct {
        int count;                    /* slots the client now holds */
        int total;                    /* slots the server sent */
    } incubators;                     /* valid for PLATREVAMP_EV_EGG_INCUBATORS */
    struct {
        s64 monster_id;               /* the egg that hatched */
        int party_index;              /* where it sits in the party now */
        int species;                  /* server National Dex id it hatched into */
        u16 engine_species;           /* the same through the id map; 0 = none */
    } hatch;                          /* valid for PLATREVAMP_EV_EGG_HATCH */
    struct {
        s64 monster_id;               /* the monster that is evolving */
        int species;                  /* server National Dex id it becomes */
        u16 engine_species;           /* the same through the id map; 0 = none */
        int cancelable;               /* the server permits the player to stop it */
        int party_index;              /* the party member holding the monster, or
                                       * -1 when it is not one */
        int storage_index;            /* the PC entry holding it, or -1. The game
                                       * client looks a prompt's monster up across
                                       * every container, so a boxed one evolves
                                       * the same way a party one does */
        int from_species;             /* the server id it is evolving from, or 0
                                       * when the client holds no record of it */
    } evolution;                      /* valid for PLATREVAMP_EV_EVOLUTION */
    struct {
        int count;                    /* characters the account now holds */
        s64 id;                       /* the list's first id, 0 if still empty */
        char name[MMO_TEXT_BYTES(MMO_CHAR_NAME_MAX)]; /* the name that was submitted */
        int gender;                   /* 0 male, 1 female — as submitted */
        int region;                   /* starting region as submitted */
    } character;                      /* valid for PLATREVAMP_EV_CHARACTERS */
    struct {
        int type;                     /* MMO_CHAT_* wire byte */
        int language;                 /* Language ordinal, or -1 */
        s64 sender_id;
        char sender[MMO_TEXT_BYTES(MMO_CHAR_NAME_MAX)];
        char text[MMO_TEXT_BYTES(MMO_CHAT_TEXT_MAX)];
    } chat;                           /* valid for PLATREVAMP_EV_CHAT */
    struct {
        int open;                     /* 1 if a box with a text id is up */
        int close;                    /* 1 if this packet was the close */
        int in_dialog;                /* 1 while the script lock is held */
        int action_type;              /* wire actionType byte */
        s32 text_id;                  /* wire text id, 0 on close */
        int resolved;                 /* 1 if bank/entry mapped */
        u16 bank;
        u16 entry;
        int choice_count;             /* 0 unless this is a 0x23 or 0x31 menu */
    } dialog;                         /* valid for PLATREVAMP_EV_DIALOG */
    struct {
        s64 entity_id;
        int flag;
        int count;
        int is_self;                  /* 1 if this is the local avatar */
        int slot;                     /* entity-table slot, or -1 */
        int mapped;                   /* actions this client will play */
    } script_move;                    /* valid for PLATREVAMP_EV_SCRIPT_MOVE */
    struct {
        int replace;                  /* 1 if this was the 0xD3 bulk */
        int count;                    /* entries now held */
        s8  id;                       /* the upserted id; 0 on a bulk */
        s32 value;
        s16 tally;                    /* the wire count field */
    } objective;                      /* valid for PLATREVAMP_EV_OBJECTIVE */
    struct {
        int replace;                  /* 1 if this was a mode-0 0x63 */
        int count;                    /* entries now held */
        int online;                   /* how many of them are online */
        s64 player;                   /* the row this packet named; 0 on a replace */
        int added;                    /* 1 if 0x64 inserted a new name */
        int removed;                  /* 1 if 0x65 dropped a name */
        char name[MMO_TEXT_BYTES(MMO_CHAR_NAME_MAX)];
    } friends;                        /* valid for PLATREVAMP_EV_FRIENDS */
    struct {
        int in_guild;                 /* 1 if 0x80 said we are in one */
        int member_count;
        int online;                   /* how many members are online */
        s64 guild_id;
        int added;                    /* 1 if 0x83 inserted a name */
        int removed;                  /* 1 if 0x85 dropped a name */
        char name[MMO_TEXT_BYTES(MMO_GUILD_NAME_MAX)];
        char tag[MMO_TEXT_BYTES(MMO_GUILD_TAG_MAX)];
        char member[MMO_TEXT_BYTES(MMO_CHAR_NAME_MAX)];
    } guild;                          /* valid for PLATREVAMP_EV_GUILD */
    struct {
        int sent;                     /* 1 if the held page is the sent box */
        int count;                    /* entries the held page now has */
        int inbox;                    /* 0x98 inbox count */
        int outbox;                   /* 0x98 sent count */
        int result;                   /* 0x96 sj1 byte; -1 if this was not one */
        s64 mail_id;                  /* the opened letter, or 0 */
        int is_detail;
        char subject[MMO_TEXT_BYTES(MMO_MAIL_SUBJECT_MAX)];
        char other[MMO_TEXT_BYTES(MMO_CHAR_NAME_MAX)];
    } mail;                           /* valid for PLATREVAMP_EV_MAIL */
    struct {
        int present;                  /* 1 if 0xD0 said we are in one */
        int count;
        s64 leader;                   /* 0 when not in a link */
        int added;                    /* 1 if 0xD1 inserted a name */
        int removed;                  /* 1 if 0xD2 dropped a name */
        char name[MMO_TEXT_BYTES(MMO_CHAR_NAME_MAX)];
    } link;                           /* valid for PLATREVAMP_EV_LINK */
    struct {
        int opcode;                   /* the s2c that updated the store */
        int scale;
        int pages;                    /* HUD slots that have arrived */
        int names;
        int options;
        int rows;
        int confirm;                  /* 1 if a confirm is showing */
        int prompt;                   /* 1 if a 0xD6 is still open */
    } ui;                             /* valid for PLATREVAMP_EV_UI */
    struct {
        int opcode;
        int digest;                   /* 1 if a 0xA6 / 0xA7 is held */
        int transfer_done;
        int stream_done;
        int image_done;
        int plain_len;                /* opened 0xAB+0xAC bytes */
    } sync;                           /* valid for PLATREVAMP_EV_SYNC */
    struct {
        int opcode;                   /* the s2c that updated the store */
        int rentals;                  /* monsters or previews on the offer */
        int tourneys;                 /* rows on the last page */
        int matchups;                 /* slots in the last bracket */
        int board_rows;
        s16 entered;                  /* the last 0x78's first short */
    } compete;                        /* valid for PLATREVAMP_EV_COMPETE */
    struct {
        int opcode;                   /* the s2c that updated the store */
        int found;                    /* the last 0xA1 held a player */
        int variant;                  /* the last 0xA2's discriminator byte */
        int rows;                     /* menu rows on that 0xA2 */
        int cleared;                  /* the last 0xF7 was the clear */
    } gm;                             /* valid for PLATREVAMP_EV_GM */
    struct {
        int outcome;                  /* MMO_DUEL_* (PLATREVAMP_EV_DUEL_OUTCOME) */
        int flags;                    /* invite byte, carried (no measured meaning) */
        int request_type;             /* the second invite byte, likewise */
        char name[PLATREVAMP_ENTITY_NAME_MAX]; /* the challenger's name */
    } duel;                           /* valid for PLATREVAMP_EV_DUEL_* */
    struct {
        int battle_id;                /* the server's id for this fight */
        int net_id;                   /* 0 computes the fight, 1 presents it */
        int count;                    /* opponent party members stored */
        char peer_name[PLATREVAMP_ENTITY_NAME_MAX];
    } link_battle;                    /* valid for PLATREVAMP_EV_LINK_BATTLE */
    struct {
        int state;                    /* MMO_TRADE_STATE_*, or 0 for an entry */
        int entry;                    /* 1 when the peer's record arrived */
        char peer[PLATREVAMP_ENTITY_NAME_MAX];
    } trade;                          /* valid for PLATREVAMP_EV_TRADE */
    struct {
        int opcode;                   /* the s2c that updated the store */
        int rows;                     /* rows on the held page */
        s32 total;                    /* matches behind that page */
    } gtl;                            /* valid for PLATREVAMP_EV_GTL */
} platrevamp_event;

/* The server's authoritative overworld state, consumed from the select/resync
 * world-state block (Phase 4.2) and translated to engine ids through the 4.1 id
 * map where a translation exists. `valid` is 0 until the block has been consumed;
 * a host reads this on the JOINED event to seat the session from server truth
 * instead of a local placeholder.
 *
 * Species and items are ENGINE ids (0 = the server id had no verified engine
 * correspondence — a Gen-3-only key item, say — counted rather than guessed).
 * Position, money, gender, name and character id are raw server values. Money
 * is the cash balance: LocalPlayerState (0xF3) seats it and a live 0x0C
 * (mask bit 0x1) replaces it. The
 * server map id translates to an engine map header through
 * mmo_id_map_header_from_server (a DS header is bank<<8|map); party species/bag
 * items are held for the callers that seat them. The
 * flag/var counts are a summary; the full server-owned progression store (the
 * world-flag table, the set story flags and the story variables) is
 * platrevamp_client_story_store, read on JOINED and never written back. */
typedef struct {
    int valid;
    int region;               /* server region id */
    int bank_id;              /* server bank id (identifies a GBA map with map_id) */
    int map_id;               /* server map id; header is mmo_id_map_header_from_server */
    int x, y, z;              /* server tile */
    /* The current map's server-owned scene, seated from its LoadMap. Raw server
     * ordinals; 0 on the GBA-only fields when the current map is an NDS map. */
    int map_is_nds;
    int weather, lighting, map_type, encounter_type;
    int map_width, map_height;
    s32 money;
    int gender;
    s64 character_id;         /* the selected character's id; 0 until pick */
    char name[MMO_TEXT_BYTES(MMO_CHAR_NAME_MAX)]; /* as the list / SelectedCharacter carried it */
    int party_count;          /* party members present (<= 6) */
    u16 party_species[6];     /* engine species ids; 0 = untranslatable */
    int party_untranslatable; /* party species with no engine id */
    /* party_* above is a summary of platrevamp_client_party(), which is the party
     * itself. Both come from the server; the party container is the one that
     * carries the monsters, and it seats these once it has arrived. */
    int item_count;           /* bag stacks on the wire — summary of platrevamp_client_bag() */
    int item_untranslatable;  /* stacks whose item id had no engine id */
    int flag_count;           /* story flags set (enabled) — summary of the store */
    int var_count;            /* story variables received — summary of the store */
    /* The badges earned, in the wire's own numbering (the first gym's 0), as
     * many as MMO_WS_BADGE_MAX holds of badge_count on the wire. The fused
     * client seats them into the save's TrainerInfo, which this engine's own
     * field-move routines ask before every rock, tree and boulder. */
    int badge_count;
    s16 badges[MMO_WS_BADGE_MAX];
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
#define PLATREVAMP_WORLD_FLAG_GROUPS 8    /* the game client has 4 slots; headroom */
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

/* --- the local script VM's own state ------------------------------------- *
 *
 * `platrevamp_story_store` above is retail's: a GBA flag id space the server owns
 * outright and the client only reads. This one is the other half of the switch
 * to local scripts. The engine's script VM runs the cutscene here, and it
 * reads and writes the game's own `VarsFlags` block while it does — so the
 * block is the working copy, the server is the record of it, and the traffic
 * is a seat on join (s2c 0xCB) and a delta whenever the VM writes (c2s 0xCB).
 *
 * The two id spaces do not meet and must not be merged: these ids are
 * Platinum's own, from the engine's `generated/vars_flags.h`. Vars are held
 * rebased by VARS_START so the array is dense; the wire carries the un-rebased
 * id.
 *
 * The sizes are `MMO_SCRIPT_FLAG_MAX` / `_VAR_BASE` / `_VAR_MAX` from game.h,
 * where the wire's own id space is declared; platrevamp_script.c pins those three
 * to the engine header that defines them, so a bump that moves either table
 * stops the build rather than truncating a seat. */

typedef struct {
    int seated;                                       /* a seat has arrived */
    unsigned seq;                                     /* bumped by each seat */
    u8  flag[(MMO_SCRIPT_FLAG_MAX + 7) / 8];          /* bit per flag id */
    u16 var[MMO_SCRIPT_VAR_MAX];                      /* indexed id - BASE */
    int flags_set;                                    /* set bits, for a log line */
    int vars_set;                                     /* non-zero vars */
    int out_of_range;                                 /* ids the seat could not hold */
    int running_shoes;                                /* synthetic flag 3000, see below */
    unsigned badges;                                  /* bit i = Sinnoh badge i, flags 3001.. */
    int respawn;                                      /* synthetic var 3009; 0 = none seated */
    int partner;                                      /* synthetic var 3010; 0 = nobody following */
    int partner_x, partner_z, partner_dir;            /* synthetic vars 3011..3013 */
    /* Save blocks seated whole (game.h, mmo_save_block). Held by value because
     * the frame they arrived in is reused before the field this seats into
     * exists: a seat lands in the join burst, ahead of the map. */
    int block_count;
    struct {
        int id;                                       /* engine SaveTableEntryID */
        int len;
        u8  data[MMO_SAVE_BLOCK_BYTES];
    } block[MMO_SAVE_BLOCK_MAX];
    int blocks_dropped;                               /* past the caps above */
} platrevamp_script_state;

/* Synthetic flag ids: state the engine keeps OUTSIDE VarsFlags (PlayerData
 * booleans and their kin) still needs a row in the server's story record, or
 * a rejoin loses it — the play path rolls a fresh save every join. The server
 * stores them like any other vm flag and never needs to know.
 *
 * THE BAND IS 2912..3071 and it is declared, not implied. It used to be "ids
 * just past the engine's NUM_FLAGS (2912)", which was a sentence rather than a
 * number, and on 2026-08-30 a ported trainer's defeated-flag block was laid
 * across it: beating one particular trainer would have granted the running
 * shoes rather than being remembered. `PLATREVAMP_SYNTHETIC_FLAGS_START` and
 * `_MAX` in mods/platrevamp/patches/include/vars_flags.h.patch are the band, the
 * ported block starts after it, and platrevamp_script.c will not compile if an id
 * here falls outside it. A new synthetic id goes in this band and nowhere
 * else. */
#define MMO_SCRIPT_FLAG_RUNNING_SHOES 3000
/* The eight Sinnoh badges, one flag each: 3001 is the Coal Badge and 3008 the
 * Beacon Badge. They are TrainerInfo bits the gym scripts set, and nothing
 * reported them, so a badge earned online was gone at the next login and every
 * HM gate refused again. The seat carries them too, so the reporter's shadow
 * starts as what the server already holds. */
#define MMO_SCRIPT_FLAG_BADGE_BASE 3001
#define MMO_SCRIPT_BADGE_COUNT 8
/* The engine's black-out warp id (spawn_locations.c, 1..20), as a synthetic
 * VAR row in the same band: FieldOverworldState is not on the wire, and a
 * fresh save answers 1 -- the player's own bed in Twinleaf -- for every white
 * out of the session, however far the character has come. */
#define MMO_SCRIPT_VAR_RESPAWN 3009

/* WHICH NPC IS WALKING BEHIND THE PLAYER, as its local id on the map plus one,
 * so zero can mean nobody.
 *
 * A scripted partner is a map object the scene marks persistent and whose
 * header row it then HIDES, so that a map load cannot spawn a second copy of
 * him (Route201_SetRivalPartner is the worked example: SetMovementType
 * FOLLOW_PLAYER, SetObjectFlagIsPersistent TRUE, SetFlag HIDE_RIVAL). On a
 * cartridge the persistent object rides the saved object table and comes back
 * with the save. A session has no save: the play path mints a fresh one every
 * join, so the object is gone and only the hidden row is left, and the scene
 * that comes next reaches for an npc who is not there.
 *
 * Carrying the whole object table instead was measured and rejected: it is
 * MapObjectSave[64], 5120 bytes, saved by MapObjectMan_SaveAll for EVERY live
 * object rather than the persistent ones, so it churns whenever any npc wanders
 * and nothing in a session writes it anyway. The local id is the one fact that
 * cannot be re-derived, and the engine rebuilds the rest from the map's own row
 * (MapObjectMan_AddMapObjectFromLocalID). */
#define MMO_SCRIPT_VAR_PARTNER 3010

/* And where that npc was standing, so they come back where they were rather
 * than at the spawn their header row names. The row's tile is where the story
 * FIRST put them, which on Route 201 is most of a screen from a player who has
 * walked the escort halfway; rebuilt there they teleport home and then jog
 * back, which is a worse lie than not having them at all. Three rows because
 * the wire's var is one u16 and a Sinnoh tile needs two of them, plus the
 * facing so they are turned the right way before their first step. Only ever
 * written while somebody is actually following, so they cost nothing for the
 * whole of a game that is not in an escort. */
#define MMO_SCRIPT_VAR_PARTNER_X   3011
#define MMO_SCRIPT_VAR_PARTNER_Z   3012
#define MMO_SCRIPT_VAR_PARTNER_DIR 3013

/* --- the server-owned party ---------------------------------------------- *
 *
 * The party belongs to the server. It arrives as a monster container
 * (PokemonContainerPacket 0x13, container PARTY) in the world-state block and
 * again on every change the server makes — a heal, a catch, a level — and the
 * client holds what it was sent. Nothing here is computed or persisted: the
 * engine's own party save block is server-seated (MMO_SAVE_SERVER), so a local
 * save file is not where the party comes from.
 *
 * The engine's party cap is 6 and so is the game client's own party table, so a
 * container above that is truncated with the on-wire count kept in `total`. Only
 * `species` crosses the id map here; the rest are raw server values that the
 * display layer translates as it needs them. */
#define PLATREVAMP_PARTY_MAX 6

typedef struct {
    s64 id;                   /* the monster's server id; updates key on it */
    u16 species;              /* engine species id; 0 = untranslatable */
    u16 dex_id;               /* server National Dex id, as sent */
    int slot;                 /* the server's slot within the container */
    int level;
    int hp;                   /* current HP */
    s32 xp;
    int egg;
    char nickname[MMO_TEXT_BYTES(MMO_MON_NAME)]; /* empty when the species name is shown */
    char ot[MMO_TEXT_BYTES(MMO_MON_NAME)];       /* original trainer */
    u16 move_id[4];           /* server move ids; 0 = empty slot */
    u16 move[4];              /* engine move ids; 0 = empty slot or untranslatable */
    u8  move_pp[4];
    u8  move_pp_up[4];        /* PP Ups on each slot, 0..3 */
    /* What a detail screen draws. None of it is computed here and none of it is
     * the engine's: every value is the server's record, in the order the engine's
     * own `enum PokemonStat` uses (hp, atk, def, speed, spAtk, spDef), so the six
     * index an engine stat array directly. The displayed stat totals are not on
     * the wire at all — the server sends level, nature, IVs and EVs, and the
     * six numbers come from the engine's own `Pokemon_CalcStats`, which holds the
     * only base-stat table on this side and computes them with arithmetic
     * identical to the server's — same expression, same truncation, same nature
     * modifier — so nothing here recomputes them and the two cannot drift. */
    u8  ev[6];
    u8  iv[6];
    /* What a contest scores on. The five conditions are in contest-type order
     * (cool, beauty, cute, smart, tough), so an index reaches `MON_DATA_COOL + i`
     * directly; `sheen` is how saturated with poffins the monster is, and the
     * ribbon mask is the engine's own `ribbonsDS2` layout, one bit per (type,
     * rank) pair. The mask is what decides which contest rank this monster may
     * enter, so it is not decoration: the party menu counts the bits of a type
     * and refuses a rank above that count. */
    u8  cond[MMO_MON_CONDITIONS];
    u8  sheen;
    u64 ribbons_super;
    /* The personality the engine rolled for this monster when it was caught,
     * carried on the record ever since. It is not decoration and it is not a
     * seed the client may re-roll: Gen 4 keeps no gender, no ability slot and
     * no nature of its own, it reads all three out of this one word -- the
     * nature is `seed % 25` (which is where `nature` above comes from, on the
     * server as well as here), the ability is bit 0, and the gender is the low
     * byte against the species' ratio. So a seat that invents a personality
     * invents a gender and an ability to go with it, and the same monster is a
     * different one on the next client to draw it. */
    u32 seed;
    int nature;               /* 0..24, engine nature ids (identical numbering) */
    int friendship;           /* 0..255 */
    /* What it is carrying, both ways round: the server's wire id and the engine
     * id the seat writes onto the monster. 0 is carrying nothing in both, and
     * `held_item` non-zero with `held_item_engine` 0 is an item the record names
     * and this build cannot seat (idmap.h). Every hold rule the game has reads
     * the engine one: the Everstone that stops an evolution, the Razor Claw
     * that is the whole of one, Leftovers, the Exp. Share. */
    int held_item;            /* server wire item id; 0 = carrying nothing */
    u16 held_item_engine;     /* engine item id; 0 = nothing or untranslatable */
    int form;                 /* alternate forme id, 0 for the ordinary one */
    int shiny;
    /* 0 or 1 index the species' two engine abilities. 2 means the hidden ability,
     * which Gen 4 has no concept of and the engine cannot name: a caller MUST NOT
     * draw an ability for it. `ability_unrenderable` says so without the caller
     * having to know why 2 is special. */
    int ability_slot;
    int ability_unrenderable;
    int move_unmapped;        /* move slots with no engine id (see idmap.h) */
    /* WHERE AND WHEN THIS MONSTER WAS CAUGHT, which the summary screen draws and
     * this client used to invent. The party is rebuilt from these records at
     * every join (platrevamp_encounter.c), so a field the record does not carry is
     * a field the engine gets a fresh answer for -- which is how every Pokemon
     * anyone owned came to have been met today, in the Mystery Zone.
     *
     * `caught_map_header` is the engine's own MapHeaderID, crossed here rather
     * than mod-side so the id map stays in one place; -1 where the record
     * carried no place or the place is one this engine cannot draw. The engine
     * wants a location label, one MapHeader_GetMapLabelTextID further on, and
     * that call needs the engine, so the mod makes it. `caught_at` is unix
     * seconds, 0 where the record carried none. */
    int caught_map_header;
    /* The engine's own location label, where the record carries one in place of
     * a map; 0 for a record that carries none. It crosses unchanged: the file it
     * came from is this engine's own save, so its label is already an index into
     * this engine's location names. The seat prefers it to the label it would
     * work out from `caught_map_header`, because a record only ever carries one
     * of the two. */
    int caught_location_label;
    s32 caught_at;
    /* What it is suffering from, as the engine's own condition word: the sleep
     * counter in the bottom three bits, then poison, burn, freeze, paralysis
     * and bad poison a bit each, and the bad poison's own counter above them.
     * 0 is a healthy monster. Every rule that sets or clears one is the engine's
     * (a move, a Full Heal, a Center, the step chain a poisoned party pays), so
     * the record keeps the engine's number rather than a name of the server's
     * and the seat writes it straight back onto MON_DATA_STATUS. */
    int status;
} platrevamp_party_mon;

typedef struct {
    int valid;                /* 1 once a party container has been received */
    int count;                /* members held (<= PLATREVAMP_PARTY_MAX) */
    int total;                /* members the server sent */
    int untranslatable;       /* members whose species has no engine id */
    int unmapped_moves;       /* move slots across the party with no engine id */
    int hidden_abilities;     /* members on a hidden ability the engine cannot draw */
    int malformed;            /* party containers the client could not read */
    int trailing;             /* bytes past the last record of the last container:
                               * non-zero means the server wrote a record at a
                               * length the game client does not read */
    platrevamp_party_mon mon[PLATREVAMP_PARTY_MAX];
} platrevamp_party;

/* --- the PC ---------------------------------------------------------------- *
 *
 * The same monster records, in the container the game client sizes at 660. Boxes
 * are a view over that one flat list rather than containers of their own, so a
 * box is `slot / box_size` and nothing here holds one.
 *
 * A record's `slot` is where it sits, and the PC is sparse: a deposit picks the
 * slot and leaves the ones before it empty, so `count` is how many monsters are
 * stored and says nothing about which slots they occupy. Entries are held in
 * slot order.
 *
 * One packet carries at most 255 records, so a full PC arrives in several: the
 * first replaces the container and the rest merge into it, keyed by monster id,
 * which is how the game client applies one. */
#define PLATREVAMP_STORAGE_MAX 660

/* Slots to a box, which is the box screen's own count and the server's
 * (PC_BOX_SIZE). The wire never says it: a box is `slot / PLATREVAMP_BOX_SIZE`. */
#define PLATREVAMP_BOX_SIZE 30

/* The day care's slots, which is what the building holds. */
#define PLATREVAMP_DAYCARE_MAX 2

typedef struct {
    int valid;      /* 1 once a PC container has been received */
    int count;      /* monsters held */
    int total;      /* records the last container packet declared */
    int dropped;    /* records past PLATREVAMP_STORAGE_MAX the client could not hold */
    int malformed;  /* PC containers the client could not read */
    int trailing;   /* bytes past the last record the game client reads */
    platrevamp_party_mon *mon; /* `count` entries in slot order, or NULL until one
                             * arrives; owned by the client */
} platrevamp_storage;

/* --- the server-owned bag ------------------------------------------------ *
 *
 * The bag belongs to the server. It arrives as an ItemStacks snapshot (0x40,
 * the BattleSideParty shape with the item id in the front-sprite field and
 * the quantity in the back-sprite) in the world-state block and again on
 * every change the server makes — a gift, a shop settlement — and as a
 * single-stack update on 0x42 (the BattleSideAddPokemon shape) when only
 * one count changed. The client holds what it was sent. Nothing here is
 * computed or persisted: the engine's own bag save block is server-seated
 * (MMO_SAVE_SERVER), so a local save file is not where the bag comes from.
 *
 * A snapshot with replace set wipes the bag before the stacks land; without
 * that flag, and on a 0x42, each stack is merged by its object id. Quantity
 * 0 removes the stack. The engine pocket sizes sum to 476, so a snapshot
 * above that is truncated with the on-wire count kept in `total`. Item ids
 * cross the 4.1 map; an unmapped one is counted, never guessed, and the
 * engine bag refuses it out loud rather than seating another item's icon. */
#define PLATREVAMP_BAG_MAX 476

typedef struct {
    s64 object_id;            /* the stack's server id; updates key on it */
    u16 item_id;              /* server wire id (region*1000 + index) */
    u16 engine_id;            /* engine item id; 0 = untranslatable */
    int quantity;
} platrevamp_bag_stack;

typedef struct {
    int valid;                /* 1 once a snapshot or update has been received */
    int count;                /* stacks held (<= PLATREVAMP_BAG_MAX) */
    int total;                /* stacks the last snapshot declared */
    int untranslatable;       /* stacks whose item id has no engine id */
    int dropped;              /* stacks past PLATREVAMP_BAG_MAX the client could not hold */
    int malformed;            /* bag packets the client could not read */
    /* The Y-registered key item as a wire id, 0 for none; seated by s2c 0xDD
     * behind the bag it points into. registered_valid says the seat arrived
     * at all, so a session against an older server leaves the engine's own
     * register alone instead of clearing it every join. */
    u16 registered_item;
    int registered_valid;
    platrevamp_bag_stack stack[PLATREVAMP_BAG_MAX];
} platrevamp_bag;

/* --- the server-owned mart --------------------------------------------- *
 *
 * The shelf belongs to the server. It arrives as s2c 0x23 when a clerk
 * opens, and as the single-byte close when the window goes away. Buy
 * and sell are intents: the client names the item and the
 * count, and the bag (0x42) and cash (0x0C) the server sends back are
 * what it then holds. Nothing here is priced or persisted. */
#define PLATREVAMP_SHOP_MAX MMO_SHOP_ITEM_MAX

typedef struct {
    u16 item_id;              /* server wire id */
    u16 engine_id;            /* engine item id; 0 = untranslatable */
    s16 stock;
    s32 price;
} platrevamp_shop_item;

typedef struct {
    int valid;                /* 1 once a catalog or close has been received */
    int open;                 /* 1 while a catalog is on the counter */
    int kind;                 /* en0 type; -1 after a close */
    u8  flags;
    u8  currency_kind;
    s64 npc_entity_id;        /* 0 when flags bit 0x40 was unset */
    int count;                /* lines held (<= PLATREVAMP_SHOP_MAX) */
    int total;                /* lines the last open declared */
    int untranslatable;       /* lines whose item id has no engine id */
    int dropped;              /* lines past PLATREVAMP_SHOP_MAX */
    int malformed;            /* catalog packets the client could not read */
    platrevamp_shop_item item[PLATREVAMP_SHOP_MAX];
} platrevamp_shop;

/* --- a server-driven dialog box ---------------------------------------- *
 *
 * The string belongs to the client: the server sends a text id, this
 * holds the resolved bank/entry the engine message loader takes. A
 * close (actionType 0x64) clears `open`. An id this engine has no
 * string for is counted, never guessed into another bank. */
typedef struct {
    int valid;                /* 1 once a 0x21 has been received */
    int open;                 /* 1 while a box with a text id is up */
    int close;                /* 1 if the last packet was the close */
    s8  flags;
    s8  action_type;
    s32 text_id;
    s64 entity_id;
    s32 context_value;
    int arg_count;
    int resolved;             /* 1 if bank/entry mapped */
    u16 bank;
    u16 entry;
    int locked;               /* 1 while s2c 0x0E said the lock is held */
    int awaiting;             /* 1 while a box still owes a 0x21 reply */
    int malformed;            /* 0x21 bodies the client could not read */
    const char *why;          /* static reason when resolve failed */
    int choice_count;         /* 0 unless action_type is a 0x23 or 0x31 menu */
    s16 choice_bank;          /* 0 unless action_type is 0x31; the DS text bank */
    s16 choices[MMO_DIALOG_MENU_MAX];
    /* String variables this box fills, from the tag-4 message args: the
     * names the DS Buffer* commands would have read off a save. The
     * engine's own StringTemplate is what puts them in the line. */
    int strvar_count;
    mmo_dialog_strvar strvar[MMO_DIALOG_STRVAR_MAX];
} platrevamp_dialog;

/* --- a server-driven movement sequence --------------------------------- *
 *
 * s2c 0x0D names an entity and a list of action bytes. The bytes stay
 * as they arrived; `mapped` is how many this client will play. Entity
 * -1 and the session's own id are the local avatar. */
typedef struct {
    int valid;                /* 1 once a 0x0D has been received */
    s64 entity_id;
    u8  flag;
    u8  count;
    u8  actions[MMO_SCRIPT_MOVE_MAX];
    int is_self;
    int slot;                 /* entity-table slot, or -1 */
    int mapped;
    int unknown;              /* count of bytes with no action */
    int malformed;            /* 0x0D bodies the client could not read */
    int dropped;              /* sequences past the arrival queue's depth */
} platrevamp_script_move;

/* Scripted movement sequences held between arrival and playback. A cutscene
 * beat sends several at once (the player's turn and an npc's walk are one
 * moveSelfAndNpcs), and they are all parsed before the host drains an event,
 * so each needs a copy of its own. */
#define PLATREVAMP_SCRIPT_MOVE_QUEUE 8

/* --- map / cutscene npcs (s2c 0x12) ------------------------------------ *
 *
 * Players ride LoadEntity. An npc is a different opcode, and a different
 * kind of map object: not a PlayerAvatar (watching one of those walk
 * sends a MovementPacket from their tile). The store holds what 0x12
 * named; the fused glue seats each row as a MapObject, matching an
 * existing map object by tile when one is already there so a spawn of
 * someone the map already drew is a bind, not a double.
 *
 * Entity ids stay s64: the server's npc band is 0x1A69… and its low
 * 32 bits are not unique against character ids. */
#define PLATREVAMP_NPC_MAX 32

typedef struct {
    s64 entity_id;
    int graphics_id;
    int x, y;
    int facing;               /* engine DIR_* */
    int movement;             /* this server's unk3 high byte */
    int live;
} platrevamp_npc;

typedef struct {
    int valid;                /* 1 once a 0x12 has been received */
    int count;                /* live rows */
    int dropped;              /* past PLATREVAMP_NPC_MAX */
    int malformed;            /* 0x12 bodies the client could not read */
    platrevamp_npc npc[PLATREVAMP_NPC_MAX];
} platrevamp_npc_store;

/* --- the server-owned objective store ---------------------------------- *
 *
 * Retail's instance-window is driven by s2c 0xD3 / 0xD4. The
 * definition table (name, type, string id) is not on the wire; the
 * server only sends id / value / count.
 * This holds those triples. A bulk replaces the list; a single upserts
 * by id. Nothing here is written back. */
#define PLATREVAMP_OBJECTIVE_MAX MMO_OBJECTIVE_MAX

typedef struct {
    s8  id;
    s32 value;
    s16 count;
} platrevamp_objective;

typedef struct {
    int valid;                /* 1 once a 0xD3 or 0xD4 has been received */
    int count;                /* entries held */
    int dropped;              /* entries past PLATREVAMP_OBJECTIVE_MAX */
    int malformed;            /* bodies the client could not read */
    platrevamp_objective entry[PLATREVAMP_OBJECTIVE_MAX];
} platrevamp_objectives;

/* --- the server-owned friends list ------------------------------------- *
 *
 * Retail's contacts map is driven by s2c 0x63 (replace when mode is
 * 0, else upsert), 0x64 (one insert), 0x65 (one delete) and 0x66
 * (the online bit). Names and ids are verbatim. The four sprite
 * shorts stay packed; nothing here draws them. Add and remove go
 * up as a name (c2s 0x62 / 0x63); the list the server sends back
 * is what this then holds. */
#define PLATREVAMP_FRIEND_MAX MMO_FRIEND_MAX

typedef struct {
    s64 player;
    s32 unknown;
    int online;
    char name[MMO_TEXT_BYTES(MMO_CHAR_NAME_MAX)];
    u8  unk0;
    s32 last_seen;
    u8  kind;
    u8  packed_slots;
    s16 sprite[MMO_FRIEND_SPRITE_COUNT];
} platrevamp_friend;

typedef struct {
    int valid;                /* 1 once a 0x63/0x64/0x65/0x66 has arrived */
    int count;                /* entries held */
    int dropped;              /* entries past PLATREVAMP_FRIEND_MAX */
    int malformed;            /* bodies the client could not read */
    platrevamp_friend entry[PLATREVAMP_FRIEND_MAX];
} platrevamp_friends;

/* --- the server-owned guild -------------------------------------------- *
 *
 * Retail's team is driven by s2c 0x80 (membership + gs() profile),
 * 0x81 (gs() again), 0x88 (replace/upsert the roster), 0x83 (one
 * insert), 0x84 (rank), 0x85 (drop), 0x86 (online bit) and 0x89
 * (the activity log). Create / leave / invite / kick / rank / motd
 * go up as the matching c2s; the packets the server sends back are
 * what this then holds. The Poketch glance paints MOTD and who is
 * on; the roster is a full-screen application. */
#define PLATREVAMP_GUILD_MEMBER_MAX MMO_GUILD_MEMBER_MAX
#define PLATREVAMP_GUILD_LOG_MAX    MMO_GUILD_LOG_MAX

typedef struct {
    u8  rank;
    s64 entity_id;
    s32 joined_at;
    int online;
    char name[MMO_TEXT_BYTES(MMO_CHAR_NAME_MAX)];
    u8  unk0;
    s32 last_seen;
    u8  kind;
    u8  packed_slots;
    s16 sprite[MMO_FRIEND_SPRITE_COUNT];
} platrevamp_guild_member;

typedef struct {
    int valid;                /* 1 once a guild packet has arrived */
    int in_guild;
    mmo_guild_profile profile;
    int member_count;
    int dropped;
    int malformed;
    platrevamp_guild_member member[PLATREVAMP_GUILD_MEMBER_MAX];
    int log_valid;
    s16 log_total;
    int log_count;
    mmo_guild_log_entry log[PLATREVAMP_GUILD_LOG_MAX];
} platrevamp_guild;

/* --- the server-owned mailbox ------------------------------------------ *
 *
 * Retail's letters are driven by s2c 0x97 (one page of the inbox or
 * the sent box), 0x98 (the three counts), 0x96 (the compose result)
 * and 0x99 (one opened letter). Compose / page / open / delete go
 * up as c2s 0x95 / 0x99 / 0x96 / 0x97; the packets the server sends
 * back are what this then holds. Nothing here draws a window. */
#define PLATREVAMP_MAIL_MAX MMO_MAIL_MAX

typedef struct {
    int valid;                /* 1 once a mail packet has arrived */
    int inbox;                /* 0x98 inbox count */
    int inbox_seen;
    int sent;                 /* 0x98 sent count */
    int listed_sent;          /* 1 if entry[] is the sent box */
    s16 page;
    int count;                /* entries the last 0x97 held */
    int dropped;
    int malformed;
    int result;               /* last 0x96 code; -1 if none */
    /* Climbs on every 0x96. A window watches it so one answer is shown
     * once, rather than for as long as the code sits in `result`. */
    unsigned result_seq;
    int have_detail;
    int detail_sent;          /* 1 when the open letter came from the sent box */
    mmo_mail detail;
    mmo_mail entry[PLATREVAMP_MAIL_MAX];
} platrevamp_mail;

/* --- the server-owned link --------------------------------------------- *
 *
 * Retail's co-op group is the link window. s2c 0xD0 replaces it
 * (present 0 clears), 0xD1 inserts one member, 0xD2 drops one, and
 * 0xDA names the captain. Invite / kick / leave / assign-captain
 * go up as c2s 0xD0 / 0xD1 / 0xD3 / 0xD4; the packets the server
 * sends back are what this then holds. The fused window is the
 * communication club's join list (`platrevamp_union_try_open`). */
#define PLATREVAMP_LINK_MAX MMO_LINK_MAX

typedef struct {
    int valid;                /* 1 once a link packet has arrived */
    int present;
    s64 leader;
    int count;
    int dropped;
    int malformed;
    mmo_link_member member[PLATREVAMP_LINK_MAX];
} platrevamp_link;

/* --- the server-driven UI outside dialog -------------------------------- *
 *
 * Retail's HUD (`NA0`) and session controller hold these. The join
 * sends two empty 0x59 pages (Ew1 0 and 1) and a 0xF1 scale; a
 * later packet replaces the matching slot. The page blob is oM0's
 * raw bytes. A confirm (0xD9) has no text — it names an entity
 * and two timeouts. Nothing here is drawn: the constructors a
 * later kit can parameterize are still the seated four. */
#define PLATREVAMP_UI_NAME_MAX   MMO_UI_NAME_MAX
#define PLATREVAMP_UI_OPTION_MAX MMO_UI_OPTION_MAX
#define PLATREVAMP_UI_ROW_MAX    MMO_UI_ROW_MAX

typedef struct {
    int valid;                /* 1 once any of these packets arrived */
    int last_op;              /* the opcode that last updated it */
    int malformed;
    int scale_valid;
    s8  scale;
    int menu_visible;
    s8  menu_type;            /* last 0x58 type; 0 when hidden */
    int page_valid[MMO_UI_MENU_TYPES];
    int page_present[MMO_UI_MENU_TYPES];
    int page_len[MMO_UI_MENU_TYPES];
    u8  page[MMO_UI_MENU_TYPES][MMO_UI_PAGE_MAX];
    int names_valid;
    mmo_name_choices names;
    int options_valid;
    mmo_option_list options;
    int list_valid;
    mmo_list_window list;
    int confirm_valid;
    mmo_confirm_prompt confirm;
    int prompt_open;
    mmo_menu_prompt prompt;
} platrevamp_ui;

/* --- chunked data-sync -------------------------------------------------- *
 *
 * Retail reassembles three kinds of blob the server may push: a
 * signed gzip transfer (0xAB begins, 0xAC appends, XOR then
 * GZIPInputStream), a stream keyed by a long (0x77, last flag
 * closes it) and an image (0xF6, control 2 cancels). 0xA6 / 0xA7
 * carry a bloom-filter bitset; the reply is an empty count — this
 * client holds no local overlay records. The ECDSA check and the
 * native opener on a finished transfer are not run. */
#define PLATREVAMP_SYNC_DIGEST_MAX MMO_SYNC_DIGEST_MAX
#define PLATREVAMP_SYNC_SIG_MAX    MMO_SYNC_SIG_MAX
#define PLATREVAMP_SYNC_PLAIN_MAX  MMO_SYNC_PLAIN_MAX
#define PLATREVAMP_SYNC_STREAM_MAX MMO_SYNC_STREAM_MAX
#define PLATREVAMP_SYNC_IMAGE_MAX  MMO_SYNC_IMAGE_MAX

typedef struct {
    int valid;
    int last_op;
    int malformed;
    int digest_valid;
    int digest_op;
    u16 digest_bits;
    u16 digest_len;
    u8  digest[PLATREVAMP_SYNC_DIGEST_MAX];
    int transfer_valid;
    s64 transfer_id;
    s32 transfer_size;
    int transfer_sig_len;
    u8  transfer_sig[PLATREVAMP_SYNC_SIG_MAX];
    int transfer_got;
    int transfer_done;
    int transfer_open_ok;
    int transfer_plain_len;
    u8  transfer_plain[PLATREVAMP_SYNC_PLAIN_MAX];
    int stream_valid;
    s64 stream_id;
    int stream_got;
    int stream_done;
    int stream_len;
    u8  stream[PLATREVAMP_SYNC_STREAM_MAX];
    int image_valid;
    s8  image_ctrl;
    s8  image_type;
    int image_last;
    int image_len;
    u8  image[PLATREVAMP_SYNC_IMAGE_MAX];
} platrevamp_sync;

/* --- matchmaking, tournaments and score boards -------------------------- *
 *
 * Five s2c packets, four of which the retail client reads from its
 * tournament window rather than from a matchmaking one. The client holds the last of each and
 * sends the eleven c2s of the group on request; nothing here is drawn. Join
 * sends none of them, so every field below is empty until a live change. */
typedef struct {
    int valid;
    int last_op;
    int malformed;
    int rentals_valid;
    mmo_rentals rentals;
    int page_valid;
    mmo_tourney_page page;
    int count_valid;
    mmo_tourney_count count;
    int matchups_valid;
    mmo_matchups matchups;
    int board_valid;
    mmo_score_board board;
} platrevamp_compete;

/* --- staff panels, notes and moderation --------------------------------- *
 *
 * Three s2c a normal player is never sent, held so that receiving one is a
 * recorded fact rather than an unknown opcode. Nothing here is drawn, and
 * nothing in the session depends on it. The two c2s of the group are sent
 * on request; the server answers neither. */
typedef struct {
    int valid;
    int last_op;
    int malformed;
    int lookup_valid;
    mmo_gm_lookup lookup;
    int panel_valid;
    mmo_gm_panel panel;
    int entry_valid;
    mmo_gm_panel_entry entry;
} platrevamp_gm;

typedef struct platrevamp_client platrevamp_client;

/* Allocate an idle client, or NULL on out-of-memory. */
platrevamp_client *platrevamp_client_new(void);

/* Tear down any live session and free the client. */
void platrevamp_client_free(platrevamp_client *c);

/* Begin the session described by cfg (copied). Non-blocking: it kicks off the
 * connect and returns 0. Returns -1 only if the connect could not even be
 * started, in which case the status is already FAILED and an PLATREVAMP_EV_FAILED
 * event is queued. Safe to call on a client that has already run a session:
 * whatever socket it still holds is closed first. */
int platrevamp_client_start(platrevamp_client *c, const platrevamp_config *cfg);

/* The state byte (MMO_LOGIN_* in login.h) of the last LoginResponse that
 * refused this client, or -1 if the current session has not been refused.
 * Cleared by every start. A caller that redials a broken link reads this to
 * tell a server that is down -- worth retrying -- from one that is up and has
 * answered no. */
int platrevamp_client_login_refusal(const platrevamp_client *c);

/* Advance the session by one frame's worth of I/O. Never blocks, never sleeps.
 * Call once per frame; it is a no-op on a terminal (DISCONNECTED/FAILED) client. */
void platrevamp_client_pump(platrevamp_client *c);

/* Dequeue one pending event into *ev. Returns 1 if one was written, 0 if the
 * queue is empty. Drain it in a loop each frame after pumping. */
int platrevamp_client_poll_event(platrevamp_client *c, platrevamp_event *ev);

/* The current coarse status, for a connection indicator. */
platrevamp_status platrevamp_client_status(const platrevamp_client *c);

/* Give whatever has already been queued up to ms milliseconds to reach the
 * server. Returns 0 once nothing is left, -1 if something never went (and says
 * so on stderr). The last thing a session sends needs this: the disconnect
 * below frees the send queue rather than emptying it. */
int platrevamp_client_flush(platrevamp_client *c, int ms);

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

/* Say `timestamp` in every ClientHello this client sends from now on, instead of
 * reading the clock. The ServerHello's signature covers the timestamp the client
 * sent, so a test driving the FSM against a ServerHello signed once, offline,
 * has to be able to say the millisecond it was signed for. Zero (the default)
 * means the clock.
 *
 * This is not the predictable-key hazard mmo_session_start_seeded carries: the
 * ephemeral key still comes from OS entropy, and the timestamp is a plaintext
 * field on the wire either way. What it costs is the server's skew check, which
 * a pinned timestamp will eventually fail — so it is for offline fixtures. */
void platrevamp_client_pin_hello_time(platrevamp_client *c, s64 timestamp);

/* Trust `root` (a 65-byte uncompressed P-256 point, kept by reference) instead
 * of the pinned root key for every session this client starts; NULL is the
 * pinned key again. For fixtures signed under a key the build does not pin. */
void platrevamp_client_trust_root(platrevamp_client *c, const u8 *root);

/* Send the local player's confirmed one-tile step to the server. `from_x`/`from_z`
 * are the tile the player just LEFT (the field's x and z map axes; z is the
 * server's y, its north-south axis); `dir` is the engine facing DIR_* stepped
 * (NORTH=0, SOUTH=1, WEST=2, EAST=3); `running` is nonzero for a run. Frames a
 * MovementPacket and queues it. No-op returning -1 unless the session is IN_GAME
 * and no script lock is held (a locked send is dropped, not a tear-down);
 * returns 0 on success, or -1 (tearing the session down) if the send failed. */
int platrevamp_client_send_move(platrevamp_client *c, int from_x, int from_z,
                             int dir, int running);

/* Send a step that covered more than one tile. `tiles` is 1..3, the number the
 * engine's own movement action moves the avatar: a walk is 1, a ledge hop
 * (JUMP_FAR) 2, a Distortion World gap (JUMP_DISTORTION_WORLD) or a top-gear
 * ramp jump (JUMP_FARTHER) 3. The server works the length out of its own terrain
 * wherever the terrain settles it and only reads this on a bike ramp, where the
 * cycling gear decides between 1 and 3 and nothing on the wire carries a gear.
 * platrevamp_client_send_move is this with tiles = 1. */
int platrevamp_client_send_move_tiles(platrevamp_client *c, int from_x, int from_z,
                                   int dir, int running, int tiles);

/* Send a turn in place. `dir` is the engine facing DIR_* the avatar is now
 * looking. Frames a FaceDirectionPacket. No-op returning -1 unless IN_GAME;
 * returns 0 on success, or -1 (tearing the session down) if the send failed. */
int platrevamp_client_send_face(platrevamp_client *c, int dir);

/* Send a chat line. A line beginning with '/' is a server command (e.g.
 * "/testbattle" to start a wild battle for a developer character). Frames a
 * ChatMessageSendPacket and queues it. No-op returning -1 unless IN_GAME; returns
 * 0 on success, or -1 (tearing the session down) if the send failed. */
int platrevamp_client_send_chat(platrevamp_client *c, const char *text);

/* Send a chat line on a channel: `mode` is MMO_CHAT_NORMAL (the local map),
 * MMO_CHAT_GLOBAL or MMO_CHAT_TRADE (server-wide). MMO_CHAT_WHISPER is
 * refused — a whisper carries a target and goes through
 * platrevamp_client_send_whisper. Otherwise platrevamp_client_send_chat exactly. */
int platrevamp_client_send_chat_mode(platrevamp_client *c, int mode,
                                  const char *text);

/* Send a line into the current battle (BattleChatMessagePacket 0x4B). The
 * server scopes it to the sender's battle and answers with a notice when
 * there is none. No-op returning -1 unless IN_GAME and `text` is non-empty. */
int platrevamp_client_send_battle_chat(platrevamp_client *c, const char *text);

/* Report the local player's own spawn tile — the tile the server placed it on.
 * Seeded from the join's LocalPlayerState and overwritten by the self LoadEntity
 * when that packet arrives. `x`/`z` are the field axes (z is the server's y).
 * This is the from-tile the server validates a MovementPacket against. Returns 0
 * and writes *x/*z when known, or -1 before the world-state block has placed the
 * player (either pointer may be NULL). */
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

/* The local script VM's seated flags and vars (see platrevamp_script_state). Never
 * NULL; `seated` is 0 until the server's 0xCB arrives. The pointer is owned by
 * the client and stays live until the next start(). */
const platrevamp_script_state *platrevamp_client_script_state(const platrevamp_client *c);

/* The server-owned party (see platrevamp_party). Never NULL; `valid` is 0 until the
 * first party container arrives. The pointer is owned by the client and stays
 * live until the next start(). */
const platrevamp_party *platrevamp_client_party(const platrevamp_client *c);

/* The server-owned PC (see platrevamp_storage). Never NULL; `valid` is 0 until the
 * first PC container arrives. The pointer is owned by the client and stays live
 * until the next start(). */
const platrevamp_storage *platrevamp_client_storage(const platrevamp_client *c);

/* Who the server says is boarding at the day care, in the same shape as the PC
 * and seated from the same container packet. Never NULL; `valid` is 0 until the
 * first day care container arrives.
 *
 * This is the custody record and not the boarder itself: the game keeps its own
 * copy of a boarded monster (that copy is what gains the levels and runs up the
 * bill) and this says whose it is and which slot it sits in, so a withdrawal
 * puts back the monster the server already knows about instead of minting a
 * second one. */
const platrevamp_storage *platrevamp_client_daycare(const platrevamp_client *c);

/* The server-owned bag (see platrevamp_bag). Never NULL; `valid` is 0 until the
 * first item snapshot arrives. The pointer is owned by the client and stays
 * live until the next start(). */
const platrevamp_bag *platrevamp_client_bag(const platrevamp_client *c);

/* The server-owned mart (see platrevamp_shop). Never NULL; `valid` is 0 until the
 * first catalog arrives. The pointer is owned by the client and stays live
 * until the next start(). */
const platrevamp_shop *platrevamp_client_shop(const platrevamp_client *c);

/* The last dialog box (see platrevamp_dialog). Never NULL; `valid` is 0
 * until the first 0x21 or 0x0E arrives. The pointer is owned by the
 * client and stays live until the next start(). */
const platrevamp_dialog *platrevamp_client_dialog(const platrevamp_client *c);

/* The last scripted movement sequence (see platrevamp_script_move). Never
 * NULL; `valid` is 0 until the first 0x0D arrives. The pointer is owned
 * by the client and stays live until the next start(). */
const platrevamp_script_move *platrevamp_client_script_move(const platrevamp_client *c);

/* Take the oldest sequence that has arrived and not been played yet, or NULL
 * when there is none. The returned pointer is owned by the client and stays
 * valid until PLATREVAMP_SCRIPT_MOVE_QUEUE more sequences have arrived. */
const platrevamp_script_move *platrevamp_client_script_move_take(platrevamp_client *c);

/* The map / cutscene npc store (see platrevamp_npc_store). Never NULL;
 * `valid` is 0 until the first 0x12 arrives. The pointer is owned by
 * the client and stays live until the next start(). */
const platrevamp_npc_store *platrevamp_client_npcs(const platrevamp_client *c);

/* The server-owned objective store (see platrevamp_objectives). Never
 * NULL; `valid` is 0 until the first 0xD3 or 0xD4 arrives. The pointer
 * is owned by the client and stays live until the next start(). */
const platrevamp_objectives *platrevamp_client_objectives(const platrevamp_client *c);

/* The server-owned friends list (see platrevamp_friends). Never NULL;
 * `valid` is 0 until the first 0x63/0x64/0x65/0x66 arrives. The
 * pointer is owned by the client and stays live until the next
 * start(). */
const platrevamp_friends *platrevamp_client_friends(const platrevamp_client *c);

/* Ask the server to add or remove a friend by the name the list
 * shows. No-op returning -1 unless IN_GAME and `name` is non-empty;
 * returns 0 on success, or -1 (tearing the session down) if the
 * send failed. The store updates when the list comes back. */
int platrevamp_client_add_friend(platrevamp_client *c, const char *name);
int platrevamp_client_remove_friend(platrevamp_client *c, const char *name);

/* 1 if `name` is on the friends list this client holds, else 0. */
int platrevamp_client_is_friend(const platrevamp_client *c, const char *name);

/* Block `name` with retail's default reason ("--"). No-op returning -1
 * unless IN_GAME and `name` is non-empty. */
int platrevamp_client_block(platrevamp_client *c, const char *name);

/* Ask `name` to trade (c2s 0x51). No-op returning -1 unless IN_GAME
 * and `name` is non-empty. The server may not answer yet. */
int platrevamp_client_trade_request(platrevamp_client *c, const char *name);

/* Send a whisper (chat mode 4) to `name`. No-op returning -1 unless
 * IN_GAME and `text` is non-empty. An empty `name` is sent as-is: the
 * server answers it with its own "Whisper who?" notice, which is the
 * feedback the chat box shows for a reply with nobody to go to. */
int platrevamp_client_send_whisper(platrevamp_client *c, const char *name,
                                const char *text);

/* The server-owned guild (see platrevamp_guild). Never NULL;
 * `valid` is 0 until the first 0x80/0x81/0x83/0x84/0x85/0x86/0x88
 * arrives. The pointer is owned by the client and stays live until
 * the next start(). */
const platrevamp_guild *platrevamp_client_guild(const platrevamp_client *c);

/* Ask the server to found, leave, or disband a guild, invite or
 * kick a member, assign a rank, or set the motd. Create/invite need
 * a non-empty name. No-op returning -1 unless IN_GAME; returns 0 on
 * success, or -1 (tearing the session down) if the send failed. The
 * store updates when the server answers. */
int platrevamp_client_guild_create(platrevamp_client *c, const char *name,
                                const char *tag);
int platrevamp_client_guild_invite(platrevamp_client *c, const char *name);
int platrevamp_client_guild_leave(platrevamp_client *c);
int platrevamp_client_guild_disband(platrevamp_client *c);
int platrevamp_client_guild_kick(platrevamp_client *c, s64 member);
int platrevamp_client_guild_rank(platrevamp_client *c, s64 member, u8 rank);
int platrevamp_client_guild_motd(platrevamp_client *c, const char *text);
int platrevamp_client_guild_log(platrevamp_client *c, s16 page);

/* The server-owned mailbox (see platrevamp_mail). Never NULL;
 * `valid` is 0 until the first 0x96/0x97/0x98/0x99 arrives. The
 * pointer is owned by the client and stays live until the next
 * start(). */
const platrevamp_mail *platrevamp_client_mail(const platrevamp_client *c);

/* Ask the server to send a letter, fetch a page, open one, or
 * delete one. Compose needs a recipient, a subject and a body.
 * No-op returning -1 unless IN_GAME; returns 0 on success, or -1
 * (tearing the session down) if the send failed. The store updates
 * when the server answers. */
int platrevamp_client_mail_send(platrevamp_client *c, const char *recipient,
                             const char *subject, const char *body);
int platrevamp_client_mail_page(platrevamp_client *c, s16 page, int sent);
int platrevamp_client_mail_read(platrevamp_client *c, s64 mail_id);
int platrevamp_client_mail_delete(platrevamp_client *c, s64 mail_id, s16 page);

/* The server-owned link (see platrevamp_link). Never NULL; `valid` is
 * 0 until the first 0xD0/0xD1/0xD2/0xDA arrives. The pointer is
 * owned by the client and stays live until the next start(). */
const platrevamp_link *platrevamp_client_link(const platrevamp_client *c);

/* Invite a name, leave, kick an id, or hand the captain to an id.
 * No-op returning -1 unless IN_GAME; returns 0 on success, or -1
 * (tearing the session down) if the send failed. The store updates
 * when the server answers. */
int platrevamp_client_link_invite(platrevamp_client *c, const char *name);
int platrevamp_client_link_leave(platrevamp_client *c);
int platrevamp_client_link_kick(platrevamp_client *c, s64 member);
int platrevamp_client_link_captain(platrevamp_client *c, s64 member);

/* The last server-driven UI outside dialog (see platrevamp_ui). Never
 * NULL; `valid` is 0 until the first 0x58/0x59/0x5A/0x5B/0x5C/
 * 0xD6/0xD8/0xD9/0xF1 arrives. The pointer is owned by the client
 * and stays live until the next start(). */
const platrevamp_ui *platrevamp_client_ui(const platrevamp_client *c);

/* The last digest / transfer / stream / image (see platrevamp_sync).
 * Never NULL for a live client; valid is 0 until one of those
 * packets has arrived. */
const platrevamp_sync *platrevamp_client_sync(const platrevamp_client *c);

/* The last rental offer, tournament page, entry count, bracket and score
 * board (see platrevamp_compete). Never NULL for a live client. */
const platrevamp_compete *platrevamp_client_compete(const platrevamp_client *c);

/* The last staff lookup, panel body and panel row the server pushed (see
 * platrevamp_gm). Never NULL for a live client. */
const platrevamp_gm *platrevamp_client_gm(const platrevamp_client *c);

/* Send c2s 0xA2 as the note-add action: an id and a note. Requires a live
 * in-game session; -1 otherwise. */
int platrevamp_client_admin_note_add(platrevamp_client *c, s64 target,
                                  const char *text);

/* Send c2s 0xA2 as the note-delete action: the account id and the note's. */
int platrevamp_client_admin_note_delete(platrevamp_client *c, s64 target,
                                     s64 note_id);

/* Send c2s 0xA9: confirm a moderation action on one id. */
int platrevamp_client_moderation_confirm(platrevamp_client *c, s64 target);

/* The queue: enter (c2s 0x49), leave (0x47), cancel the search (0x6B). */
int platrevamp_client_queue_join(platrevamp_client *c);
int platrevamp_client_queue_leave(platrevamp_client *c);
int platrevamp_client_queue_cancel(platrevamp_client *c);

/* A queue action (c2s 0x4C). The three the wire byte distinguishes: pick a
 * tier, name a target and one of its slots, or ask for the teleport. */
int platrevamp_client_queue_tier(platrevamp_client *c, s32 tier_id);
int platrevamp_client_queue_target(platrevamp_client *c, s64 target, s16 slot);
int platrevamp_client_queue_teleport(platrevamp_client *c);

/* The languages this session will be matched in (c2s 0x6C). */
int platrevamp_client_queue_langs(platrevamp_client *c, const s8 *langs, int count);

/* The battle tier for one party slot (c2s 0x4A). */
int platrevamp_client_tier_select(platrevamp_client *c, s8 slot, s8 tier);

/* Sign up (c2s 0x48), in the two shapes the wire has. `queues` names the
 * queues and `slots` the party each is entered with, and there has to be at
 * least one: the leading byte is the discriminator as well as the count, so an
 * empty list reads as the tournament form. Withdrawing is `queue_leave`. */
int platrevamp_client_queue_signup(platrevamp_client *c, const s8 *queues,
                                const s8 *slots, int count);
int platrevamp_client_tourney_signup(platrevamp_client *c, s64 tourney_id, s8 slot);

/* Tournaments: register or withdraw (c2s 0xC1), ask for a page (0x75),
 * accept the teleport into the venue (0x44). */
int platrevamp_client_tourney_register(platrevamp_client *c, int register_);
int platrevamp_client_tourney_view(platrevamp_client *c, s8 tourney_id, int active,
                                s16 tab);
int platrevamp_client_tourney_teleport(platrevamp_client *c);

/* Boards: one high-score category (c2s 0x74), the co-op board (0x7B). */
int platrevamp_client_score_board(platrevamp_client *c, s8 category);
int platrevamp_client_coop_board(platrevamp_client *c);

/* 1 while a script lock or an unanswered box is held. A step or face
 * sent in that window is dropped: the server would reset it, and the
 * leak is the thing this exists to stop. */
int platrevamp_client_in_dialog(const platrevamp_client *c);

/* Advance or answer the open box. `response` is 0 for a message
 * advance, 1 for yes and 0 for no, and a 1-based index for a menu
 * (cancel is count+1). Echoes the last box's flags byte. No-op
 * returning -1 unless IN_GAME and a box is waiting; returns 0 on
 * success, or -1 (tearing the session down) if the send failed. */
int platrevamp_client_reply_dialog(platrevamp_client *c, u8 response);

/* Press A on the tile the player faces. The body is empty: the server
 * uses the last reported position and facing. No-op returning -1 unless
 * IN_GAME. */
int platrevamp_client_interact_tile(platrevamp_client *c);

/* Press A on a server entity. `token` is 0 when this client has no
 * retail hash for that entity. No-op returning -1 unless IN_GAME. */
int platrevamp_client_interact_entity(platrevamp_client *c, s64 entity_id,
                                   s64 token);

/* Ask the open clerk for `quantity` of wire item `item_id`. The server
 * decides; the bag and cash it sends back are what the client then holds.
 * No-op returning -1 unless IN_GAME; returns 0 on success, or -1 (tearing
 * the session down) if the send failed. */
int platrevamp_client_shop_buy(platrevamp_client *c, s16 item_id, s16 quantity);

/* Offer `quantity` of the bag stack `item_entity_id` (the object id the
 * bag packet gave that stack). Same return as buy. */
int platrevamp_client_shop_sell(platrevamp_client *c, s64 item_entity_id,
                             s16 quantity);

/* Use wire item `item_id` on monster `target_entity_id` (the id the party
 * packet gave that member). The server applies the effect; the bag and
 * party it sends back are what the client then holds. No-op returning -1
 * unless IN_GAME. */
int platrevamp_client_use_item(platrevamp_client *c, u16 item_id,
                            s64 target_entity_id);

/* The three containers a move can name. They are the wire's own container bytes. */
#define PLATREVAMP_CONTAINER_PC    0
#define PLATREVAMP_CONTAINER_PARTY 1
#define PLATREVAMP_CONTAINER_DAYCARE 3

/* Move one monster from a container slot onto another: a deposit, a withdrawal,
 * or a reorder, which are one gesture on the wire. A destination that is already
 * occupied swaps with the source rather than overwriting it.
 *
 * Slots address the container, not the list: a party slot is 0..5, a PC slot is
 * 0..659 and a day care slot is 0..1. The server decides — nothing is applied locally, and the containers
 * it sends back are what the client then holds, so a refused move simply leaves
 * the PC and party as they were. Frames a PokemonMovePacket and queues it.
 *
 * No-op returning -1 unless IN_GAME, on a slot outside its container, or on a
 * pair that names one slot twice (the game client refuses to send one). Returns 0
 * on success, or -1 (tearing the session down) if the send failed. */
int platrevamp_client_move_pokemon(platrevamp_client *c, int from_container,
                                int from_slot, int to_container, int to_slot);

/* The same gesture, several pairs at once. One packet, applied in the order
 * given, answered with one pair of containers — a box screen's whole shuffle
 * costs the session one round trip instead of one per monster, and the server
 * never sees a half-applied rearrangement. Refuses a batch the game client
 * would not send: none, more than MMO_POKEMON_MOVE_MAX, or a pair naming one
 * slot twice. Returns 0, or -1. */
int platrevamp_client_move_pokemon_batch(platrevamp_client *c,
                                      const mmo_pokemon_move *moves, int n);

/* --- the battle scene ------------------------------------------------------ */

/* Where the session stands between the overworld and a battle. The server owns
 * every transition: the client never decides that a battle has begun, and never
 * decides that one is over.
 *
 * ENTERING is the window between the server moving the player into a battle
 * (EntityPresence 0x0F) and the field state that describes it (0x30). Nothing
 * useful can be drawn in it, but it is the state a scene is loaded in, and a
 * session that sits in it is a server that opened a battle and never described
 * it — which is worth being able to see. */
typedef enum {
    PLATREVAMP_BATTLE_NONE = 0,  /* in the overworld */
    PLATREVAMP_BATTLE_ENTERING,  /* moved into a battle; no field state yet */
    PLATREVAMP_BATTLE_ACTIVE,    /* the field state has arrived */
} platrevamp_battle_state;

/* Where the session stands. Reads the state above; never NULL-checks a session
 * into a battle it is not in. */
platrevamp_battle_state platrevamp_client_battle_state(const platrevamp_client *c);

/* The live field the event stream has built. `valid` is 0 until a 0x30 has
 * opened a fight this session; the rows are the entities the stream has named
 * (a delta, a move target, a switch-in). A host redraws gauges from here and
 * plays the last 0x33 through platrevamp_client_battle_anims(). The pointer is
 * owned by the client. */
#define PLATREVAMP_BATTLE_MONS 12

typedef struct {
    int valid;
    int n_events;                     /* stream packets consumed this fight */
    int prompt;                       /* 1 = an action prompt is outstanding */
    int ended;                        /* 1 = the bulk state has closed it */
    int prize;
    int switch_owed;                  /* 1 = 0x36 asked for a replacement */
    int caught;                       /* 1 = 0x37 named a ball throw */
    int caught_item;                  /* server item id on that throw; 0 if none */
    u32 caught_id;                    /* monster the 0x14 named; 0 until then */
    int caught_species;               /* server dex id from that record */
    int xp_gained;                    /* 0x79 base counter; 0 until a reward */
    int leveled;                      /* 1 = a 0x16 this fight carried stats */
    int n_mons;
    struct {
        u32 entity_id;
        int hp;                       /* -1 until a packet names it */
        int max_hp;                   /* -1 until a full switch-in names it */
        int faint;                    /* -1 until named; 1 = fainted */
        int species;
        int level;
        int xp;
        int have_stats;
        s16 stats[6];
    } mon[PLATREVAMP_BATTLE_MONS];
} platrevamp_battle_field;

const platrevamp_battle_field *platrevamp_client_battle_field(const platrevamp_client *c);

/* The command sequence the last 0x33 mapped onto. `n` is 0 until a move
 * event this fight has been mapped; the pointer is owned by the client and
 * stays live until the next start() or the next fight. A host draws from
 * here — the bytes are the engine commands, not a second description of
 * the event. */
typedef struct {
    int n;
    mmo_battle_anim cmd[MMO_BATTLE_ANIM_MAX];
} platrevamp_battle_anims;

const platrevamp_battle_anims *platrevamp_client_battle_anims(const platrevamp_client *c);

/* Send a turn intent. This is not an outcome: the server decides what happens,
 * and the client learns the answer from the event stream that follows.
 *
 * Frames a BattleActionSelectPacket and queues it. `sel` is the wire shape from
 * game.h. No-op returning -1 unless the session is IN_GAME with a battle ACTIVE
 * and the kind has an established tail; returns 0 on success, or -1 (tearing the
 * session down) if the send failed. An unknown kind returns -1 without tearing
 * the session down. */
int platrevamp_client_battle_select(platrevamp_client *c, const mmo_battle_select *sel);

/* Ask to run away: slot 0, kind RUN, no tail. Same contract as
 * platrevamp_client_battle_select. */
int platrevamp_client_battle_run(platrevamp_client *c);

/* --- the duel, and the native link battle ---------------------------------- *
 *
 * A challenge is an offer. The server puts it in front of the challenged
 * player and holds it: nothing opens until that player answers, and an answer
 * is the only thing this client ever sends about a duel. That is retail's own
 * shape and it is also the only shape a *link* battle can take, because both
 * engines have to agree to enter the same scene at the same moment.
 *
 * What an accepted challenge opens is not a stream of server-computed events.
 * It is the engine's own link battle: one client (net id 0) runs the
 * simulation and the other presents the message stream it emits, exactly as
 * two linked DS systems do, with this server as the wire between them. So
 * everything below the seat is opaque -- platrevamp_client_link_send() and
 * platrevamp_client_link_recv() carry the engine's bytes and this client does not
 * read them. */

/* The challenge the server is waiting on, or NULL when it is waiting on
 * nothing. Only one is ever open. The pointer is owned by the client and stays
 * live until the next start(). */
const mmo_duel_invite *platrevamp_client_duel_pending(const platrevamp_client *c);

/* Answer the open challenge. Accepting opens a link battle (an
 * PLATREVAMP_EV_LINK_BATTLE follows); declining ends it. No-op returning -1 unless
 * the session is IN_GAME with a challenge open; returns 0 on success, or -1
 * (tearing the session down) if the send failed. */
int platrevamp_client_reply_duel(platrevamp_client *c, int accepted);

/* The link battle this client is seated in. `valid` is 0 when there is none.
 * `party` is the OPPONENT's, as the server holds it; this client's own is
 * platrevamp_client_party() as always. Both clients are given the same two
 * records, so both build the same two parties. */
typedef struct {
    int valid;
    int battle_id;
    int net_id;                   /* 0 computes the fight, 1 presents it */
    char peer_name[PLATREVAMP_ENTITY_NAME_MAX];
    int peer_gender;              /* 0 male, 1 female */
    /* The object-event graphics id the opponent walks as, resolved from the
     * cosmetic slots the seat carries (appearance.h). The engine draws a
     * battle trainer by class rather than by body, so the client turns this
     * into one; a server that sends no slots leaves the gender's own trainer
     * model here, which is what the fight was drawn with before. */
    int peer_body_gfx;
    platrevamp_party party;          /* the opponent's */
} platrevamp_link_battle;

const platrevamp_link_battle *platrevamp_client_link_battle(const platrevamp_client *c);

/* Send one blob of the running link battle. `kind` is MMO_LINK_KIND_*; the
 * payload is the engine's own and crosses verbatim. A RESULT or a LEAVE also
 * closes the seat on this side. No-op returning -1 without a seated battle, a
 * length past MMO_LINK_BLOB_MAX, or a session that is not IN_GAME. */
int platrevamp_client_link_send(platrevamp_client *c, int kind,
                             const void *data, int len);

/* Take the next blob the peer sent, oldest first. Returns 1 and fills `out`, or
 * 0 when the queue is empty. Blobs are queued rather than raised as events
 * because the engine drains them on its own clock, one per battle frame, and an
 * event per blob would flood a queue a host also reads for everything else.
 *
 * The queue is bounded: a client that stops draining while a fight is running
 * is a client whose scene has stopped, and the overflow is counted rather than
 * silently dropped -- read it with platrevamp_client_link_dropped(). */
int platrevamp_client_link_recv(platrevamp_client *c, mmo_link_battle_data *out);

/* How many blobs the queue holds. The engine sends one link message per battle
 * frame and waits for its ring to empty before the next, so a queue this deep
 * is several seconds of a fight the presenter has not drawn yet -- past that
 * the scene has stopped, and the count says so rather than the fight quietly
 * diverging. */
#define PLATREVAMP_LINK_QUEUE 64

/* Blobs the queue could not hold since the seat opened. Non-zero means the
 * fight this client is presenting is not the fight the other side computed. */
int platrevamp_client_link_dropped(const platrevamp_client *c);

/* --- the link Super Contest ------------------------------------------------ *
 *
 * A Super Contest against the game's own rivals needs no server at all: the
 * contest system runs out of two overlays and never touches the comm layer
 * unless the contest is a link one. This is only the link mode -- the group of
 * two to four players that mode wants, and the traffic between them.
 *
 * The shape is the Underground's: the server decides who is in the contest and
 * then relays without reading. What crosses is the contest's own comm commands,
 * id byte and body, exactly as the engine broadcast them; this client does not
 * look inside one either, it hands each to the engine's own command table.
 *
 * Two or three players are as valid as four. The engine fills the remaining
 * places with its own rivals (`npcCount = 4 - connectionCount`), so a queue
 * never has to hold anyone waiting for a fourth. */
#define PLATREVAMP_CONTEST_SEATS 4

/* Blobs held for the engine to drain. Deeper than the link battle's, because a
 * contest broadcasts from up to four senders at once and the engine takes them
 * a frame at a time. */
#define PLATREVAMP_CONTEST_QUEUE 256

typedef struct {
    int valid;            /* 1 while seated in a contest */
    int queued;           /* 1 while waiting for one to fill */
    int queued_have;      /* players in this queue so far */
    int queued_want;      /* how many it will start with at most */
    int session_id;
    int seat;             /* this client's own net id, 0..PLATREVAMP_CONTEST_SEATS-1 */
    int humans;           /* human seats; the engine fills the rest */
    int rank;
    int type;
    int party_slot;       /* the slot this client entered, as asked for */
    struct {
        char name[PLATREVAMP_ENTITY_NAME_MAX];
        int gender;       /* 0 male, 1 female */
        int story_cleared;
        int national_dex;
        int gone;         /* left before the contest ended */
    } contestant[PLATREVAMP_CONTEST_SEATS];
} platrevamp_contest;

/* The contest this client is queued for or seated in. Never NULL; `valid` and
 * `queued` say which, and both are 0 when there is neither. */
const platrevamp_contest *platrevamp_client_contest(const platrevamp_client *c);

/* Ask for a link contest at this rank and type, entering the party member in
 * `party_slot`. The answer is PLATREVAMP_EV_CONTEST, once with `queued` while the
 * group fills and again with `valid` when it starts. No-op returning -1 unless
 * IN_GAME. */
int platrevamp_client_contest_queue(platrevamp_client *c, int rank, int type,
                                 int party_slot);

/* Leave the queue. Does not leave a contest that has already started; that is
 * platrevamp_client_contest_leave(). */
int platrevamp_client_contest_cancel(platrevamp_client *c);

/* Leave a contest that has started, telling the others. */
int platrevamp_client_contest_leave(platrevamp_client *c);

/* Broadcast one of the contest's own comm commands (MMO_CONTEST_KIND_DATA, with
 * the command id as the first payload byte) or a barrier (MMO_CONTEST_KIND_SYNC,
 * one byte). The payload crosses verbatim and this client does not read it. */
int platrevamp_client_contest_send(platrevamp_client *c, int kind,
                                const void *data, int len);

/* Take the next blob another contestant sent, oldest first. Returns 1 and fills
 * `out` -- whose `seat` is the sender -- or 0 when the queue is empty. Queued
 * rather than raised as events for the same reason a link battle's blobs are:
 * the engine drains them on its own clock. */
int platrevamp_client_contest_recv(platrevamp_client *c, mmo_contest_comm *out);

/* Blobs the queue could not hold since the contest was seated. Non-zero means
 * this client is no longer running the same contest as the others. */
int platrevamp_client_contest_dropped(const platrevamp_client *c);

/* Report the placement this client computed: one byte per human seat, in seat
 * order, 0 for the winner. Every client runs the whole contest from the same
 * relayed inputs, so the server takes the vector only when all of them agree
 * and records nothing when they do not. */
int platrevamp_client_contest_result(platrevamp_client *c, const u8 *placement, int n);

/* --- the direct trade ------------------------------------------------------ *
 *
 * The same shape as a challenge: an offer by name (platrevamp_client_trade_request
 * above), a two-sided table, and nothing moves before both sides confirm the
 * pair as it stands. The offer arrives as PLATREVAMP_EV_DUEL_INVITE with
 * request_type 1; everything after the accept is PLATREVAMP_EV_TRADE. The swap
 * itself never lives here — the server resends the party (0x13), and the party
 * store is the truth of what was traded. */
typedef struct {
    int open;                  /* 1 while the table is open */
    int last_state;            /* the last s2c 0x6A state, MMO_TRADE_STATE_* */
    int role;                  /* this side's net id at the table, 0 or 1 */
    int peer_gender;           /* 0 male, 1 female: the sprite the peer wears */
    char peer[PLATREVAMP_ENTITY_NAME_MAX];
    int self_slot;             /* the party slot this side offered, -1 none */
    int self_confirmed;        /* this side locked the standing pair */
    int peer_confirmed;        /* the peer locked it (cleared by any re-pick) */
    int have_peer_mon;
    platrevamp_party_mon peer_mon; /* the peer's offer, id-mapped like the party */
} platrevamp_trade;

/* The trade table this client holds. Never NULL; `open` is 0 outside a trade.
 * The pointer is owned by the client and stays live until the next start(). */
const platrevamp_trade *platrevamp_client_trade(const platrevamp_client *c);

/* One trade action (c2s 0x50): MMO_TRADE_ACTION_ACCEPT answers a standing
 * offer, _CONFIRM locks the pair as it stands, _CANCEL walks away from either.
 * No-op returning -1 unless IN_GAME; returns 0 on success, or -1 (tearing the
 * session down) if the send failed. */
int platrevamp_client_trade_action(platrevamp_client *c, int action);

/* Offer the party monster in `slot` (c2s 0x52). Re-picking is allowed until
 * both sides confirm, and any re-pick clears both confirmations. No-op
 * returning -1 unless IN_GAME with the table open and 0 <= slot < 6. */
int platrevamp_client_trade_select(platrevamp_client *c, int slot);

/* The engine trade scene's own traffic (bidi 0xBF): send one message to the
 * other chair, and take the next one the server relayed, oldest first. The
 * bytes cross unread — their meaning belongs to the two engines, exactly as
 * a link battle's blobs do. recv returns 1 with a message, 0 when the queue
 * is empty. The queue is bounded like the link battle's; what it could not
 * hold is counted by platrevamp_client_trade_comm_dropped. */
#define PLATREVAMP_TRADE_COMM_QUEUE 64

int platrevamp_client_trade_comm_send(platrevamp_client *c, int channel, int cmd,
                                   const void *data, int len);
int platrevamp_client_trade_comm_recv(platrevamp_client *c, mmo_trade_comm *out);
int platrevamp_client_trade_comm_dropped(const platrevamp_client *c);

/* --- the global trade link ------------------------------------------------- *
 *
 * The shelf: anonymous listings of monsters and item stacks anyone can search
 * and buy. Open a session, ask for pages, list, take back, buy; every answer
 * lands in the one store below and fires PLATREVAMP_EV_GTL. The goods themselves
 * never live here either — a bought monster arrives as a party or PC resend,
 * a bought stack as a bag update, money as the usual 0x0C delta. */
typedef struct {
    s64 listing_id;
    int kind;                 /* MMO_GTL_KIND_POKEMON or _ITEM */
    s32 price;
    s32 listed_at;            /* unix seconds */
    s32 expires_at;           /* unix seconds */
    int quantity;
    u16 item_id;              /* item rows: the server's item id space */
    int have_mon;
    platrevamp_party_mon mon;    /* monster rows, id-mapped like the party */
    s16 stats[6];             /* hp, atk, def, spd, spAtk, spDef */
    int own_state;            /* own pages: MMO_GTL_ST_* */
    int own_remaining;        /* own pages: units still up */
    int own_unclaimed;        /* own pages: sold units awaiting Claim */
} platrevamp_gtl_row;

typedef struct {
    int session_open;         /* 1 once a 0xDC has arrived */
    s64 session_ts;           /* its timestamp, echoed on a reopen */
    int request_id;           /* the page below answers this request */
    int kind;                 /* MMO_GTL_KIND_* of the held page */
    int page;
    s32 total;                /* matches behind the held page */
    int count;
    platrevamp_gtl_row row[MMO_GTL_PAGE_ROWS];
    int quote_count;          /* item pages: the cheapest ask per item */
    struct {
        u16 item_id;
        s32 price;
    } quote[MMO_GTL_PAGE_ROWS];
    int log_rows;             /* the last trade log's row count, -1 before one */
    mmo_gtl_log log;          /* the last trade log's rows */
    mmo_gtl_result result;    /* the last 0xAF answer */
    int result_seq;           /* bumps on every 0xAF; 0 before the first */
    int next_request;         /* the request id counter the searches spend */
} platrevamp_gtl;

/* The shelf as this client last saw it. Never NULL; `session_open` is 0 until
 * a 0xDC arrives. The pointer is owned by the client and stays live until the
 * next start(). */
const platrevamp_gtl *platrevamp_client_gtl(const platrevamp_client *c);

/* Open (or reopen) a trade link session (c2s 0xA5). The 0xDC that answers
 * fires PLATREVAMP_EV_GTL and also pays out anything this character sold while
 * away. No-op returning -1 unless IN_GAME. */
int platrevamp_client_gtl_open(platrevamp_client *c);

/* Ask for one page (c2s 0x9B). `kind` is MMO_GTL_KIND_*, `sort` is
 * MMO_GTL_SORT_*; `filter` narrows a monster search and may be NULL. The
 * species in a filter is the server's own id space — map an engine species
 * with mmo_id_species_to_server first. No-op returning -1 unless IN_GAME. */
int platrevamp_client_gtl_search(platrevamp_client *c, int kind, int sort, int page,
                              const mmo_gtl_search *filter);

/* Put a party or PC monster up by its id (c2s 0x9A). The monster leaves the
 * party or box when the server accepts — the resend says so. No-op returning
 * -1 unless IN_GAME or when price is outside 1..999999. */
int platrevamp_client_gtl_list_mon(platrevamp_client *c, s64 mon_id, s32 price);

/* Put an item stack up (c2s 0x9A). `item_id` is the server's id space. */
int platrevamp_client_gtl_list_item(platrevamp_client *c, u16 item_id, s32 quantity,
                                 s32 price);

/* Take an own listing back (c2s 0xA1). A listing with unclaimed money on it
 * refuses with MMO_GTL_R_UNSETTLED — claim first. */
int platrevamp_client_gtl_cancel(platrevamp_client *c, s64 listing_id);

/* Buy `quantity` units of a listing (c2s 0x9C). A monster is one unit. */
int platrevamp_client_gtl_buy(platrevamp_client *c, s64 listing_id, int quantity);

/* Claim the settled money on the named listings (c2s 0x54). The 0xAF that
 * answers carries the total collected. */
int platrevamp_client_gtl_claim(platrevamp_client *c, const s64 *listing_ids,
                             int count);

/* Lower a standing listing's price (c2s 0x55). Raising is refused, and a
 * second change inside the server's cooldown answers PRICE_COOLDOWN. */
int platrevamp_client_gtl_price(platrevamp_client *c, s64 listing_id, s32 new_price);

/* Buy `quantity` of an item across listings, cheapest first (c2s 0xA3).
 * `budget` caps the whole spend; the 0xAF answer carries what was filled. */
int platrevamp_client_gtl_market(platrevamp_client *c, u16 item_id, int quantity,
                              s32 budget);

/* Ask for the trade log (c2s 0x9F). The 0x5E that answers fires
 * PLATREVAMP_EV_GTL and sets `log_rows`. */
int platrevamp_client_gtl_log(platrevamp_client *c);

/* --- the Underground, and talking to someone in it ------------------------- *
 *
 * Sinnoh's Underground is a link session with a map: every action down there is
 * a comm command the engine sends and receives back, and a client alone in the
 * cavern loops all of them to itself. What that loop cannot do is reach a
 * second person, so the parts of the place that are ABOUT another person need a
 * wire, and this is it.
 *
 * The shape is a link battle's, one step smaller. The pairing -- who is
 * standing on the tile you pressed A at, and whether they can be talked to --
 * is the server's, because it is the only party holding both positions and it
 * is what the retail group's net id 0 decides. Everything the two conversations
 * then say is the engines' own comm traffic, and it crosses verbatim: this
 * client does not read a byte of a DATA blob any more than it reads a link
 * battle's.
 *
 * The kinds, the availability values, the refusal codes and the roles are all
 * MMO_UG_* in game.h; the refusals are the engine's own `enum TalkResult`, so
 * what arrives can be handed straight to its `UndergroundPlayer_ProcessTalkEvent`.
 */

/* One conversation's traffic, queued because the cavern's menus run on an
 * engine frame rather than on the event queue's clock. Deep enough for a whole
 * trainer-case exchange and the state changes either side of it. */
#define PLATREVAMP_UG_TALK_QUEUE 32

/* Send one underground-talk message. `kind` is MMO_UG_TALK_*; `entity_id` is
 * the player it is about (0 where the kind names nobody) and `data` its bytes.
 * No-op returning -1 unless the session is IN_GAME, or on a length past
 * MMO_UG_TALK_MAX; returns 0 on success, or -1 (tearing the session down) if
 * the send failed. */
int platrevamp_client_ug_talk_send(platrevamp_client *c, int kind, s64 entity_id,
                                const void *data, int len);

/* Take the next underground-talk message the server sent, oldest first.
 * Returns 1 and fills `out`, or 0 when the queue is empty. */
int platrevamp_client_ug_talk_recv(platrevamp_client *c, mmo_underground_talk *out);

/* Messages the queue could not hold since the session started. Non-zero means a
 * conversation this client is in has lost something the other side said. */
int platrevamp_client_ug_talk_dropped(const platrevamp_client *c);

/* The server entity standing on (x, z) of the map this client is on, or 0 when
 * nobody is. The id is the one the spawn packet carried, which is the peer's
 * character id -- the same value platrevamp_client_ug_talk_send() names a player
 * by. Reads the reconcile model's *rendered* tiles, so it answers about the
 * avatars actually drawn rather than about where the server last said they
 * were, which is the question an A press asks. */
u32 platrevamp_client_entity_at(const platrevamp_client *c, int x, int z);

/* The live entity with this id, as a SPAWN-shaped event (the same shape
 * platrevamp_client_live_entities fills): its rendered tile, its facing and the
 * appearance the spawn packet carried. Returns 1 and fills `out`, or 0 when
 * nothing on this map has that id. */
int platrevamp_client_entity_by_id(const platrevamp_client *c, u32 id,
                                platrevamp_event *out);

/* --- move learn ------------------------------------------------------------ */

/* The slot an offer carries when the moveset was full, and the slot an answer
 * carries to keep the moveset as it is. */
#define PLATREVAMP_MOVE_LEARN_NO_SLOT (-1)

/* Move slots a monster has. */
#define PLATREVAMP_MOVE_SLOTS 4

/* The offer the server is waiting on, or NULL when it is waiting on nothing. The
 * fields are the PLATREVAMP_EV_MOVE_LEARN ones. Only one offer is ever open: the
 * server sends the next move a level up taught only once this one is answered.
 * The pointer is owned by the client and stays live until the next start(). */
const platrevamp_event *platrevamp_client_move_learn_pending(const platrevamp_client *c);

/* Answer the open offer. `slot` is 0..PLATREVAMP_MOVE_SLOTS-1 — the move slot the
 * new move takes over — or PLATREVAMP_MOVE_LEARN_NO_SLOT to turn it down and keep
 * the moves the monster has.
 *
 * The server decides: nothing is applied locally, and the party it sends back is
 * what the client then holds. Frames a MoveLearnReplyPacket and queues it.
 *
 * No-op returning -1 unless IN_GAME, with no offer open, or on a slot outside
 * the range above. Returns 0 on success, or -1 (tearing the session down) if the
 * send failed. */
int platrevamp_client_reply_move_learn(platrevamp_client *c, int slot);

/* --- evolution ------------------------------------------------------------- */

/* The evolution the server is waiting on, or NULL when it is waiting on nothing.
 * The fields are the PLATREVAMP_EV_EVOLUTION ones. Only one is ever open — a second
 * prompt replaces it, the way the game client's screen does. The pointer is owned
 * by the client and stays live until the next start(). */
const platrevamp_event *platrevamp_client_evolution_pending(const platrevamp_client *c);

/* Answer the open evolution: `accept` non-zero once the evolution has played
 * through, or 0 to stop it. Stopping one the server marked as not cancelable is
 * refused here rather than sent.
 *
 * The species is the server's: nothing is applied locally, and the container it
 * sends back is what the client then holds. Frames an
 * EvolutionPromptResponsePacket and queues it.
 *
 * No-op returning -1 unless IN_GAME, with nothing open, or on a decline the
 * prompt does not permit. Returns 0 on success, or -1 (tearing the session down)
 * if the send failed. */
int platrevamp_client_reply_evolution(platrevamp_client *c, int accept);

/* --- breeding and eggs ----------------------------------------------------- *
 *
 * None of this is decided here. The client names two parents and the server
 * answers with what their egg would be; the egg itself arrives as an ordinary
 * party or PC monster with `egg` set, and it hatches when the server clears that
 * flag — which is why a hatch is an event and not a computation. */

/* Incubator slots the client holds at once (the game client's own cap: a
 * permanent one plus seven temporary). */
#define PLATREVAMP_INCUBATOR_SLOTS_MAX 8

/* Uses a temporary incubator has before it breaks — the denominator its wear bar
 * is drawn against. */
#define PLATREVAMP_INCUBATOR_USES_FULL 500

typedef struct {
    s64 id;         /* carried verbatim: the game client reads and drops it */
    int uses_left;  /* out of PLATREVAMP_INCUBATOR_USES_FULL */
} platrevamp_incubator_slot;

typedef struct {
    int valid;      /* 1 once the server has sent the slots */
    int count;      /* slots held (<= PLATREVAMP_INCUBATOR_SLOTS_MAX) */
    int total;      /* slots the server sent */
    platrevamp_incubator_slot slot[PLATREVAMP_INCUBATOR_SLOTS_MAX];
} platrevamp_incubators;

/* The incubator slots the server last sent, never NULL. `valid` is 0 until one
 * has arrived. Owned by the client; live until the next start(). */
const platrevamp_incubators *platrevamp_client_incubators(const platrevamp_client *c);

/* The gender a pairing is asked for. ANY is what it starts at and what it falls
 * back to when the server says the gender is not selectable. */
#define PLATREVAMP_BREED_GENDER_ANY    (-1)
#define PLATREVAMP_BREED_GENDER_FIRST  0
#define PLATREVAMP_BREED_GENDER_SECOND 1

/* How a forecast move would come to be known. */
#define PLATREVAMP_BREED_MOVE_LEVEL_UP 0
#define PLATREVAMP_BREED_MOVE_EARLY    1
#define PLATREVAMP_BREED_MOVE_PARENT   2
#define PLATREVAMP_BREED_MOVE_EGG      3
#define PLATREVAMP_BREED_MOVE_ITEM     4

/* Who the egg's original trainer would be: the player, the player but not for
 * the purposes of an "own OT" count, or someone else. */
#define PLATREVAMP_BREED_OT_SELF          0
#define PLATREVAMP_BREED_OT_SELF_UNMARKED 1
#define PLATREVAMP_BREED_OT_UNKNOWN       2

#define PLATREVAMP_BREED_STATS      6
#define PLATREVAMP_BREED_OUTCOMES   8
#define PLATREVAMP_BREED_MOVES      4
#define PLATREVAMP_BREED_SHININESS  8

typedef struct {
    int value;    /* the IV this outcome gives, 0..31 */
    float chance; /* its share, as a percentage */
    s32 label;    /* a game-client string id naming the pass, or <= 0 for none */
} platrevamp_breed_outcome;

typedef struct {
    int guaranteed;  /* the IV is fixed, not rolled */
    int item_id;     /* the held item that fixed it, 0 for none */
    int outcome_count;
    platrevamp_breed_outcome outcome[PLATREVAMP_BREED_OUTCOMES];
} platrevamp_breed_stat;

/* What the server says a pairing would produce. Species and moves are the
 * server's ids with the engine's beside them, the way the party carries both;
 * `stat` is indexed hp, atk, def, speed, spAtk, spDef, the same order as a party
 * member's IVs. Everything past `has_preview` is only meaningful when it is set —
 * the server answers a pairing it will not breed with the parents alone. */
typedef struct {
    int valid;                  /* 1 once a forecast has arrived */
    s64 parent[2];
    int has_preview;
    int species;                /* server National Dex id, as sent */
    u16 engine_species;         /* the same through the id map; 0 = untranslatable */
    int form;
    int stat_count;
    platrevamp_breed_stat stat[PLATREVAMP_BREED_STATS];
    int shininess_count;
    int shininess[PLATREVAMP_BREED_SHININESS]; /* rarity kinds, each equally likely */
    int move_count;
    int move_id[PLATREVAMP_BREED_MOVES];       /* server move ids */
    u16 move[PLATREVAMP_BREED_MOVES];          /* engine move ids; 0 = untranslatable */
    int move_source[PLATREVAMP_BREED_MOVES];   /* PLATREVAMP_BREED_MOVE_* */
    int ot;                     /* PLATREVAMP_BREED_OT_* */
    int nature;                 /* 0..24, engine nature ids (identical numbering) */
    int gender_selectable;      /* the gender buttons apply to this pairing */
    s32 gender_cost[2];         /* what FIRST and SECOND cost; ANY is free */
} platrevamp_breeding_forecast;

/* The last forecast the server sent, never NULL. `valid` is 0 until one has
 * arrived. Owned by the client; live until the next start(). */
const platrevamp_breeding_forecast *
platrevamp_client_breeding_forecast(const platrevamp_client *c);

/* Ask what two parents would produce, for `gender` (one of the three above). The
 * game client sends this when the second parent is put down and again on every
 * gender button. The answer is an PLATREVAMP_EV_BREEDING_FORECAST.
 *
 * No-op returning -1 unless IN_GAME, or on a gender outside the three. Returns 0
 * on success, or -1 (tearing the session down) if the send failed. */
int platrevamp_client_breeding_preview(platrevamp_client *c, s64 own_id,
                                    s64 partner_id, int gender);

/* Commit the pairing the forecast describes. `session` is the breeding session's
 * own byte, and `item_key` is the key of the breeding item selected, or
 * PLATREVAMP_BREED_NO_ITEM for none.
 *
 * The egg is the server's to make: nothing is applied here, and what comes back
 * is a monster container carrying an egg. No-op returning -1 unless IN_GAME, or
 * on a gender outside the three. */
#define PLATREVAMP_BREED_NO_ITEM (-1)
int platrevamp_client_breeding_submit(platrevamp_client *c, int session, s64 own_id,
                                   s64 partner_id, int gender, int item_key);

/* Report what a local script just wrote. `flags`, `vars` and `blocks` are the
 * changes only -- an empty set sends nothing and returns 0. This is a statement,
 * not a request: the write has already landed in the client's own save block,
 * and the server's answer is to record it.
 *
 * A block goes whole or not at all; there is no delta inside one, because the
 * engine's struct is the format and nothing on either end reads a field of it.
 *
 * No-op returning -1 unless IN_GAME. Returns 0 on success, or -1 (tearing the
 * session down) if the send failed. */
int platrevamp_client_send_script_state(platrevamp_client *c,
                                     const mmo_script_flag *flags, int nflags,
                                     const mmo_script_var *vars, int nvars,
                                     const mmo_save_block *blocks, int nblocks);

/* Offer a whole save file to the server, as this character.
 *
 * `report` is the encoded blob offline_import.h writes -- the same bytes the
 * server joins back together -- and it goes up in pieces, because a save with
 * eighteen full boxes in it is far larger than one packet. The server answers
 * once, on MMO_GAME_OP_OFFLINE_RESULT, and that answer lands in the fields
 * below; nothing here waits for it.
 *
 * No-op returning -1 unless IN_GAME. Returns 0 when every piece went out, or
 * -1 (tearing the session down) if one failed. */
int platrevamp_client_send_offline_report(platrevamp_client *c,
                                       const u8 *report, size_t len);

/* Offer the session records behind that save, as the evidence for it.
 *
 * `chain` is the encoded blob offline_chain.h describes -- the anchor the
 * offline play started from and every session since, each with its own input
 * recording. It goes up the same channel as the report and in the same pieces;
 * the server can tell the two apart because each names itself in its first
 * bytes.
 *
 * Send it only after a save has LANDED and only when the answer to it set
 * `wants_chain`: the chain is evidence for an import that exists, and a server
 * that is not replaying anything would only be made to read megabytes it will
 * throw away. The answer comes back on the same opcode as the import's, with a
 * MMO_IMPORT_STATUS_CHECK_* status.
 *
 * No-op returning -1 unless IN_GAME. Returns 0 when every piece went out, or
 * -1 (tearing the session down) if one failed. */
int platrevamp_client_send_offline_chain(platrevamp_client *c,
                                      const u8 *chain, size_t len);

/* Offer the image a session just wrote out for offline play, encoded as
 * offline_chain.h's offline-copy blob, in the same numbered pieces. The
 * answer lands in the same place as the other two. */
int platrevamp_client_send_offline_export(platrevamp_client *c,
                                       const u8 *blob, size_t len);

/* What the server said about the last save this client offered.
 *
 * `status` is one of MMO_IMPORT_STATUS_*; MMO_IMPORT_STATUS_NONE until an
 * answer arrives. `notes` are the clamps and drops the door made on the way
 * through, which the player is meant to read -- a save that landed with half a
 * million of its money left behind has landed, and saying only "it landed"
 * would be saying the wrong thing. */
#define MMO_IMPORT_STATUS_NONE      (-1)
#define MMO_IMPORT_STATUS_LANDED    0
#define MMO_IMPORT_STATUS_TRY_AGAIN 1
#define MMO_IMPORT_STATUS_REFUSED   2
/* The two answers to a session chain rather than to a save: what the server
 * did with the evidence offered for the import that just landed. Neither says
 * anything about the save, which has already landed either way. */
#define MMO_IMPORT_STATUS_CHECK_QUEUED   3
#define MMO_IMPORT_STATUS_CHECK_DECLINED 4
/* The two answers to the offline copy a session sends as it leaves: whether
 * the server kept the image, to check the offline play that follows against.
 * The copy on the player's disk is theirs either way. */
#define MMO_IMPORT_STATUS_EXPORT_KEPT     5
#define MMO_IMPORT_STATUS_EXPORT_DECLINED 6
/* The session records behind the save are on file; nothing is replayed until
 * the player asks for a monster, or for everything, and pays for the stretch. */
#define MMO_IMPORT_STATUS_CHAIN_KEPT      7
/* One past the last status. An answer at or past this is one this build has
 * no word for and reads as no answer at all; grow it with the list above, and
 * the table of words in platrevamp_import.c grows with it by construction. */
#define MMO_IMPORT_STATUS_COUNT 8

#define MMO_IMPORT_NOTE_MAX  32
#define MMO_IMPORT_TEXT_MAX  256

typedef struct {
    int  status;
    char message[MMO_IMPORT_TEXT_MAX];
    char notes[MMO_IMPORT_NOTE_MAX][MMO_IMPORT_TEXT_MAX];
    int  nnotes;
    /* How many notes the server sent, which may be more than were kept. */
    int  nnotes_sent;
    /* Set on a landed save when this server would look at the session records
     * behind it. Nothing is owed either way: a server that is not checking is
     * one where the import simply stays marked, so a client that sends nothing
     * loses nothing but the chance to have the mark lifted. */
    int  wants_chain;
} platrevamp_import_answer;

/* The last answer, or NULL before one has arrived. */
const platrevamp_import_answer *platrevamp_client_import_answer(const platrevamp_client *c);

/*
 * A SCENE IS ONE WRITE, NOT A HUNDRED. While a scripted scene is on the field
 * the character's record ops (the script state, a scripted grant, a bag or
 * money delta) are held here instead of going out one at a time, and they
 * leave together when the scene is over.
 *
 * The reason is what happens when a session ends in the middle of one. A
 * cartridge cannot save during a cutscene, so a power cut there costs the
 * scene and nothing else: it plays again from the last save. A session has no
 * save button, the server is being told continuously, so half a scene used
 * to become permanent, with the flag that says it played already recorded and
 * the rest of it never run. Holding the writes puts the cartridge's bargain
 * back: either the whole scene is the record or none of it is.
 *
 * Only the four ops above are held. Where the player stands is already sent at
 * rest and nowhere else (the field is never settled inside a scene), so
 * position commits with the rest of it by construction.
 *
 * `on` non-zero starts holding; zero sends what is held, in the order it was
 * written, and stops. Dropping throws it away instead, which is what a
 * deliberate leave from inside a scene does. A disconnect drops it too: the
 * frames were never encrypted, so there is nothing to replay onto a new
 * session's stream.
 */
void platrevamp_client_hold_records(platrevamp_client *c, int on);
void platrevamp_client_drop_records(platrevamp_client *c);

/* How many records are waiting. Zero when nothing is held. */
int platrevamp_client_held_records(const platrevamp_client *c);

/* Report that a local script (or a local door) has already changed map.
 * `header` is the engine map header id, `dir` an engine DIR_*. The server moves
 * its own record of where this player is and re-seats presence; it does not
 * send the client a map to load, because the client is already standing on it.
 *
 * No-op returning -1 unless IN_GAME. Returns 0 on success, or -1 (tearing the
 * session down) if the send failed. */
int platrevamp_client_send_script_warp(platrevamp_client *c, int header, int x, int z,
                                    int dir);

/* Report that a local script gave — or a ball caught — the player a monster.
 * `dex` is the server's dex id, `level` the level it arrived at, and the
 * nickname (UTF-16LE, `nick_bytes` bytes, may be NULL/0 for the species name)
 * is the name its trainer typed. `seed` is the engine's personality value and
 * `iv_bits` its six IVs packed five bits each in stat order, so the server
 * records the monster the player actually caught instead of rolling a second
 * one over it; a seed of 0 is a caller with no individual to report. The
 * server seats the grant into the character's own containers, which is where
 * battles and wild encounters are decided from. Same contract as the warp
 * report above. */
int platrevamp_client_send_script_grant(platrevamp_client *c, int dex, int level,
                                     int hp, int container, int slot,
                                     u32 seed, u32 iv_bits, int shiny,
                                     const uint8_t *nick_utf16le,
                                     size_t nick_bytes);

/* Report that the box screen let the monster with this server id go. The
 * record follows, or the next seat resurrects it. Same contract as above. */
int platrevamp_client_send_pokemon_release(platrevamp_client *c, s64 id);

/* Report what an engine-run battle left each party member as (see
 * mmo_battle_mon_outcome in game.h). The server writes the values onto the
 * monsters it stores, keyed by their server ids. Same contract as above. */
int platrevamp_client_send_battle_outcome(platrevamp_client *c,
                                       const mmo_battle_mon_outcome *mons,
                                       int n);

/* Report that the engine's own arithmetic consumed (delta < 0) or gained
 * (delta > 0) `delta` of the wire item id `item`. The server moves its bag
 * and answers with the stack, which is what the display bag then shows.
 * Same contract as the warp report above. */
int platrevamp_client_send_bag_delta(platrevamp_client *c, int item, int delta);

/* Report that the engine's own arithmetic spent (delta < 0) or earned
 * (delta > 0) cash. The server moves its record and answers with the money
 * line the display then shows. Same contract as above. */
int platrevamp_client_send_money_delta(platrevamp_client *c, int delta);

/* Report that the bag screen registered the wire item id `item` to Y, or
 * cleared it (item 0). A statement like the bag delta above: the engine's
 * own register already moved, the server's part is to record it. */
int platrevamp_client_send_registered_item(platrevamp_client *c, int item);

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
/* The account's character list, once a HOLD join has received it or a
 * create has come back. Never NULL; `held` is 0 until then. The pointer
 * is owned by the client and stays live until the next start(). */
const mmo_character_list *platrevamp_client_characters(const platrevamp_client *c);

/* 1 while a HOLD join is waiting for the host to pick or create. */
int platrevamp_client_picking(const platrevamp_client *c);

/* Pick one row of the held list and continue the join. No-op returning
 * -1 unless picking, or on an index outside the held rows. */
int platrevamp_client_pick_character(platrevamp_client *c, int index);

/* Object-event graphics id for the seated character: a catalog body if
 * the list row kept one, otherwise the gender trainer. */
int platrevamp_client_body_gfx(const platrevamp_client *c);

/* The last measured round trip to the game server, in milliseconds, or -1 when
 * nothing has been measured yet (no world session, or the first ping still out).
 *
 * Measured on the KeepAlive (0xC2) the server echoes byte for byte, once every
 * two seconds while a session is up: what comes back includes the socket and
 * this session's own mailbox depth, which together are the delay a player feels.
 * A ping with no answer inside six seconds reads as six seconds rather than as
 * the last good number, so a link that has stopped answering says so.
 *
 * The Underground's connection icon is drawn from this (platrevamp_underground.c),
 * and so is the Poketch NET app's footer. */
int platrevamp_client_latency_ms(const platrevamp_client *c);

/* What the server says the local player is riding, as MMO_TRANSPORT_* bits
 * (game.h). MMO_TRANSPORT_NONE until a spawn or an EntityTransportation says
 * otherwise, and only the surfing bit is ever set today.
 *
 * This is read rather than asked: the badge and the party that decide whether a
 * player may surf are the server's, and so is the tile — so the answer arrives
 * as a fact and the drawing side puts the avatar in that state. */
int platrevamp_client_transportation(const platrevamp_client *c);

/* Submit a CreateCharacter from the creator screens. The server answers
 * with a fresh list; a count that does not move is a refusal and the
 * session stays on the picker (platrevamp_client_create_error names why).
 * No-op returning -1 unless picking. */
int platrevamp_client_create_character(platrevamp_client *c,
                                    const mmo_create_character *in);

/* The last create refusal, or NULL. */
const char *platrevamp_client_create_error(const platrevamp_client *c);

/* Delete one of this account's characters, by the id the list carries. The
 * server answers with a result and does not resend the list, so a success is
 * followed by a fresh RequestCharacters and the shorter list arrives as another
 * CHARACTERS event — the same event the first list fired, so a screen that
 * redraws on it needs nothing new. A refusal leaves the list whole and the
 * session picking, with platrevamp_client_delete_error naming it.
 *
 * No-op returning -1 unless picking, or when the id is not on the list this
 * client holds. */
int platrevamp_client_delete_character(platrevamp_client *c, s64 character_id);

/* The last delete refusal, or NULL. */
const char *platrevamp_client_delete_error(const platrevamp_client *c);

void platrevamp_client_reset_entities(platrevamp_client *c);

/* One SPAWN-shaped event per live remote entity, at the tile and appearance
 * the model currently holds. Does not drain the event queue or change the
 * model. Returns the count written into out. The fused glue calls this the
 * first frame the field is safe, so a peer who arrived during title (or a
 * map change) still gets an avatar and a nameplate. */
int platrevamp_client_live_entities(const platrevamp_client *c, platrevamp_event *out, int max_out);

/* How many other players the client is tracking on this map, drawn or not:
 * past the visible number only the nearest are drawn, and this still counts
 * the rest. */
int platrevamp_client_peer_count(const platrevamp_client *c);

#define PLATREVAMP_CHAT_LOG 16

/* The last lines the server delivered, oldest first. Returns the count
 * written into out (at most min(max_out, PLATREVAMP_CHAT_LOG)). */
int platrevamp_client_chat(const platrevamp_client *c, platrevamp_event *out, int max_out);

#endif /* MMO_CLIENT_H */
