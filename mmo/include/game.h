/* game.h — the game server's transport and its JoinPacket handshake (7777).
 *
 * The game protocol reuses the session handshake and envelope (session.c): one
 * AES-128-CTR stream per direction, and — because the game server negotiates
 * checksumSize 2 — a CRC-16 frame tag rather than the login stream's HMAC. What
 * it adds is compression — but only in the S->C direction. Measured against the
 * running server: the handshake installs a CompressionEncoder on the server and a
 * CompressionDecoder on the client, and NOTHING the other way
 * (ServerSessionHandshakeHandler / ClientSessionHandshakeHandler). So the client
 * SENDS packets uncompressed — plain [opcode][body], exactly like the login
 * stream — and only its INBOUND packets carry the compression framing
 * `[opcode][flag][segment]`: flag 0 the body raw below a 256-byte threshold, flag
 * 1 a persistent raw-DEFLATE segment (deflate.c). Hence one inflater per
 * connection and no deflater; mmo_game_recv unwraps it, mmo_game_send does not
 * add it.
 *
 * The first packet after the handshake is the JoinPacket, carrying the userId
 * and session token the login server issued (handoff.c). The server verifies the
 * token and replies with a JoinResponse; a canJoin response is the transport's
 * end-to-end oracle. See JoinPacket.kt / JoinResponsePacket.kt / LoginService.kt. */
#ifndef MMO_GAME_H
#define MMO_GAME_H

#include <stddef.h>

#include "mmo.h"
#include "codec.h"
#include "session.h"
#include "deflate.h"

/* Game-protocol opcodes (GameProtocol.kt). Join is 0x01 in both directions. */
#define MMO_GAME_OP_JOIN     0x01  /* c2s */
#define MMO_GAME_OP_JOIN_RSP 0x01  /* s2c */

/* The join-to-world sequence past JoinResponse (LoginService: onCharacterRequest,
 * onCharacterSelected, onRequestPlayer). Each c2s/s2c pair shares an opcode. */
#define MMO_GAME_OP_REQ_CHARS  0x02  /* c2s RequestCharacters (empty body) */
#define MMO_GAME_OP_CHARS_LIST 0x02  /* s2c CharactersList */
#define MMO_GAME_OP_SELECT_CHAR 0x04 /* c2s SelectCharacter */
#define MMO_GAME_OP_REQ_PLAYER 0x05  /* c2s RequestPlayer (empty body) */
#define MMO_GAME_OP_LOAD_MAP   0x10  /* s2c LoadMap; reloadPlayer=true -> ask for the player */
#define MMO_GAME_OP_RENDER     0xB4  /* s2c RenderScreen; true = standing in the map */

/* A server-driven warp (a door, staircase, ledge, arrow-warp or a script). The
 * server owns the transition: when the local player steps onto a warp tile it
 * runs the warp, leaves the old map's presence group and streams a fixed s2c
 * sequence — MapTransition, RenderScreen(false), MapTransitionAck(WARP), then a
 * LoadMap with reloadPlayer set — and gates the player until the client asks for
 * it again. MapTransition (empty body) is the start signal; it is only ever sent
 * by the warp path, never on the initial join. (Seamless map-edge connections are
 * a different, LoadMap-less mechanism and belong with the map-tile work in the
 * next task.) */
#define MMO_GAME_OP_MAP_TRANSITION 0x1B /* s2c MapTransition: a warp is beginning */

/* The world-state block the server streams after SelectCharacter (on select and
 * on resync — WorldStateService.send). In send order: a WorldFlagTableReset, a
 * LocalPlayerState, one StoryFlagUpdate per set flag, seven PokemonContainer
 * (party/PC/boxes/daycare), then the bag ItemStacks snapshot; LoadMap (0x10)
 * terminates the block. Only the three carrying overworld state the client seats
 * in Phase 4.2 have readers here — the party species ride LocalPlayerState, so
 * PokemonContainer (full monster detail, Phase 6) is consumed but not parsed. */
#define MMO_GAME_OP_WORLD_FLAG_RESET   0x0A /* s2c WorldFlagTableReset: the flag table */
#define MMO_GAME_OP_STORY_FLAG         0x2A /* s2c StoryFlagUpdate: one GBA flag */
#define MMO_GAME_OP_POKEMON_CONTAINER  0x13 /* bidi PokemonContainer (consumed; Phase 6) */
#define MMO_GAME_OP_ITEM_STACKS        0x40 /* s2c bag snapshot (BattleSideParty shape) */
#define MMO_GAME_OP_LOCAL_PLAYER_STATE 0xF3 /* s2c LocalPlayerState */

/* c2s MovementPacket: the local player's confirmed one-tile step. */
#define MMO_GAME_OP_MOVEMENT 0x06

/* c2s ChatMessageSendPacket: a chat line. A line beginning with '/' is routed to
 * the server's chat-command dispatcher (ChatCommandService), so this doubles as
 * the way to invoke a server command such as /testbattle. */
#define MMO_GAME_OP_CHAT_SEND 0x08

/* s2c BattleFieldStatePacket: the field state that opens a battle scene. Carries
 * whether the opponent is wild or a trainer; the server decides an encounter has
 * begun and sends this, the client no longer rolls one locally. */
#define MMO_GAME_OP_BATTLE_FIELD_STATE 0x30

/* s2c presence opcodes: other entities appearing, stepping, turning and leaving
 * (GameProtocol.kt). LoadEntity shares 0x05 with the c2s RequestPlayer; a s2c
 * LoadEntity is a spawn. Two step variants exist — 0xE4 EntityMove for NDS maps
 * (S16 tile) and 0xEA GbaEntityMove for GBA maps (U8 tile) — and two removals —
 * 0x08 EntityLeave (left view) and 0xB7 EntityDespawn (removed). */
#define MMO_GAME_OP_LOAD_ENTITY   0x05  /* s2c LoadEntity: another entity spawned */
#define MMO_GAME_OP_ENTITY_TURN   0x07  /* s2c EntityFaceTurn */
#define MMO_GAME_OP_ENTITY_LEAVE  0x08  /* s2c EntityLeave */
#define MMO_GAME_OP_ENTITY_DESPAWN 0xB7 /* s2c EntityDespawn */
#define MMO_GAME_OP_ENTITY_MOVE   0xE4  /* s2c EntityMove (NDS map) */
#define MMO_GAME_OP_GBA_MOVE      0xEA  /* s2c GbaEntityMove (GBA map) */

/* s2c weather deltas streamed as the map's weather changes under the player
 * (MapWeatherModeSetPacket / OverworldWeatherControlPacket). */
#define MMO_GAME_OP_WEATHER_MODE    0xC1 /* s2c MapWeatherModeSet */
#define MMO_GAME_OP_WEATHER_CONTROL 0x1E /* s2c OverworldWeatherControl */

/* Bodies at or above this many bytes are DEFLATE-compressed (flag 1);
 * PipelineOptions.compressionThreshold default. */
#define MMO_GAME_COMPRESS_THRESHOLD 256

/* One game connection's persistent inbound compression state: the S->C inflater,
 * carrying its sliding window across packets. There is no outbound deflater —
 * the client never compresses (measured: compression is S->C only). The AES-CTR
 * and checksum state live in the session crypto passed alongside. */
typedef struct {
    mmo_inflate infl;   /* S->C */
} mmo_game_stream;

void mmo_game_stream_init(mmo_game_stream *g);

/* Frame one outbound game packet and append it to out. The client sends
 * uncompressed, so this is just the session envelope over opcode||body
 * (AES-CTR + CRC-16 + length frame) — no compression flag. Sets out->err on an
 * internal failure. */
void mmo_game_send(mmo_session_crypto *c,
                   u8 opcode, const u8 *body, size_t bodylen, mmo_wbuf *out);

/* Open one inbound game frame. payload/n is a frame body from mmo_frame_get
 * (ciphertext followed by its CRC tag). Verifies and deciphers through the
 * session envelope, then strips opcode+flag and inflates a compressed segment.
 * Writes the opcode to *opcode_out and the decoded body to body (capacity cap);
 * returns the body length, or (size_t)-1 on a checksum/decrypt/inflate failure
 * or an overflow. */
size_t mmo_game_recv(mmo_session_crypto *c, mmo_game_stream *g,
                     const u8 *payload, size_t n,
                     u8 *opcode_out, u8 *body, size_t cap);

/* --- application packets ------------------------------------------------- */

/* Write a minimal JoinPacket body (no opcode): NewAuthData(userId, token) plus
 * the fields the server's codec parses but its join handler ignores — zeroed
 * mac/revisions/languages/romMask, no roms, no clientInfo, platform LINUX,
 * arch/bitness at their first enum value, an empty unk1 and a 32-byte unk2.
 * Only the auth data is checked server-side (LoginService.onJoinGame). */
void mmo_game_write_join(mmo_wbuf *body, s32 user_id,
                         const u8 *token, size_t token_len);

/* The JoinResponse fields the client acts on. */
typedef struct {
    int can_join;
    s32 playtime;
    s32 reward_points;
    s32 balance;
} mmo_join_response;

/* Parse a JoinResponse body (opcode already stripped). Returns 0 on success; on
 * canJoin=false only can_join is set. Returns -1 on a malformed body. */
int mmo_game_read_join_response(const u8 *body, size_t n, mmo_join_response *out);

/* Write a SelectCharacterPacket body (no opcode): the characterId and its hash,
 * both S64LE (SelectCharacterPacketCodec). The server validates only the id
 * (LoginService.onCharacterSelected reads event.packet.characterId and never the
 * hash), so a hash of 0 is accepted. */
void mmo_game_write_select_character(mmo_wbuf *body, s64 character_id, s64 character_id_hash);

/* Map an engine field facing (DIR_*: NORTH=0, SOUTH=1, WEST=2, EAST=3;
 * constants/map_object.h:5) to the server's Direction ordinal (DOWN=0, UP=1,
 * LEFT=2, RIGHT=3; common/enums/Direction.kt). North and south swap because the
 * engine's north — walking up the screen — is the server's UP (decreasing y);
 * west/east pass through. Returns 0 (DOWN) for an out-of-range facing. */
u8 mmo_game_dir_from_ds(int ds_dir);

/* The inverse of mmo_game_dir_from_ds: map a server Direction ordinal (DOWN=0,
 * UP=1, LEFT=2, RIGHT=3) back to an engine field facing DIR_* (NORTH=0, SOUTH=1,
 * WEST=2, EAST=3). UP becomes NORTH and DOWN becomes SOUTH (the same north/south
 * swap, since the server's UP is decreasing y and the engine's north is walking
 * up the screen); left/right pass through. Returns SOUTH for an out-of-range
 * ordinal — the model treats a bad facing as a downward idle, never a crash. */
int mmo_game_dir_to_ds(u8 wire_dir);

/* Write a MovementPacket body (no opcode): the from-tile x,y (S16LE each) — the
 * tile the player just LEFT — then a packed U8 state = (wire_dir & 0x03) |
 * (running ? 0x80 : 0), where wire_dir is a server Direction ordinal (see
 * mmo_game_dir_from_ds). Mirrors MovementPacketCodec: "the tile I left and the
 * way I went". */
void mmo_game_write_movement(mmo_wbuf *body, s16 x, s16 y, u8 wire_dir, int running);

/* Read the first character's id from a CharactersListPacket body (opcode already
 * stripped): a U8 count, then that many CharacterEntry records, each led by a
 * CharacterInfo whose first field is the S64LE id (CharacterInfoCodec). Returns
 * the character count and, when it is >= 1, writes the first id to *out_id.
 * Returns -1 on a truncated body. */
int mmo_game_read_first_character_id(const u8 *body, size_t n, s64 *out_id);

/* --- presence: other entities (opcode already stripped) ------------------ *
 *
 * Server entity ids are S64; the client keys its compact entity model on the low
 * 32 bits, which are unique within a map session. Tile coordinates come across as
 * the server's (x, y): x is the field's x axis, y is the field's z axis (the
 * north-south axis; see mmo_game_write_movement). Directions arrive as server
 * Direction ordinals; map them with mmo_game_dir_to_ds before handing them to the
 * engine. Each reader returns 0 on success, -1 on a truncated/malformed body. */

/* A LoadEntityPacket (0x05): a full spawn, decoded field-for-field against the
 * server's LoadEntityPacketCodec. `name` is the low-byte (Latin-1) rendering of
 * the packet's UTF-16LE name (truncated to cap). `facing` is the raw server
 * Direction ordinal.
 *
 * The appearance the wire actually carries is thin, and this is measured against
 * the running server, not assumed: the SkinSet holds cosmetic slots only (hat /
 * hair / clothes / bike — no body or gender slot), `transportation` (the mount)
 * is always 0 because the server's createLoadEntity never sets it, and there is
 * no gender field at all — a peer's gender lives in CharacterInfo.rivalSex and is
 * never placed in LoadEntity. The richer appearance packets (EntityAppearanceSync
 * 0x94, EntitySpriteChange 0x90, EntityAppearancePatch 0xB5) are registered but no
 * server service sends them. So `skin_region`, `skin_count`, `transportation` and
 * the follower fields are decoded faithfully but are, on this server, defaults;
 * they exist so the reader is correct and ready when the server populates them.
 * See SETTLED §15. */
typedef struct {
    u32  entity_id;
    int  region_id, bank_id, map_id;
    int  x, y, z;
    int  facing;         /* server Direction ordinal */
    int  skin_region;    /* SkinSet.regionSelectionIndex (U8 leading byte) */
    int  skin_count;     /* number of populated cosmetic skin slots */
    int  transportation; /* mount ordinal; 0 on this server (always) */
    int  nameplate_type; /* entityNameplateType */
    int  has_follower;   /* flags & 0x04 */
    int  follower_dex;   /* followerDexId when has_follower, else 0 */
    char name[64];
} mmo_load_entity;
int mmo_game_read_load_entity(const u8 *body, size_t n, mmo_load_entity *out);

/* A GbaEntityMovePacket (0xEA): one entity's new tile after a step on a GBA map.
 * Tile x/y are U8; `movement_mode` doubles as the model's move-speed index
 * (default 2 = walk). `direction` is the raw server Direction ordinal. */
typedef struct {
    u32 entity_id;
    int bank_id, map_id;
    int x, y;
    int movement_mode;
    int direction;       /* server Direction ordinal */
} mmo_gba_move;
int mmo_game_read_gba_move(const u8 *body, size_t n, mmo_gba_move *out);

/* An EntityMovePacket (0xE4): one entity's new tile after a step on an NDS map.
 * Tile x/y are S16. `direction` is the raw server Direction ordinal. */
typedef struct {
    u32 entity_id;
    int x, y;
    int direction;       /* server Direction ordinal */
} mmo_entity_move;
int mmo_game_read_entity_move(const u8 *body, size_t n, mmo_entity_move *out);

/* An EntityFaceTurnPacket (0x07): one entity turned in place. `facing` is the raw
 * server Direction ordinal (an S8 on the wire, always 0..3). */
int mmo_game_read_face_turn(const u8 *body, size_t n, u32 *out_id, int *out_facing);

/* One entry of a GBA map's connection list (GbaConnectionCodec): the edge a
 * neighbour joins on and which map it is. `direction` is a server Direction
 * ordinal (DOWN=0, UP=1, LEFT=2, RIGHT=3 — the on-wire codec reads it as
 * ordinal+1 and this reader normalises it back); `offset` is the along-edge shift
 * (the codec's `unknown`), used to line the two maps' tiles up on a seamless
 * crossing. */
typedef struct {
    int direction;    /* server Direction ordinal (0..3) */
    int offset;       /* along-edge alignment shift (the codec's `unknown`) */
    int target_bank;
    int target_map;
} mmo_map_connection;

/* Connections kept per map; a GBA map has at most four edges, but the wire list
 * is U8-prefixed, so a longer list is truncated and the true count kept. */
#define MMO_MAP_MAX_CONNECTIONS 4

/* A LoadMapPacket (0x10), decoded whole (LoadMapPacketCodec). It opens with a
 * fixed five-byte prefix — a packed flags byte (deleteCache=1, reloadPlayer=2),
 * the region/bank/map triple and a reserved byte — then a region-dependent body:
 * an NDS map carries just lighting/weather/mapType, a GBA map the full tile block
 * (dimensions, border tiles, an optional gzip inner blob, the connection list and
 * an optional trailer). This reader consumes the whole body so the inbound stream
 * stays framed, and surfaces the scene the client renders from server state:
 * `weather`/`lighting`/`map_type` on both branches, and on a GBA map the grid
 * `width`/`height`, `encounter_type` and the `connections` that drive a seamless
 * map-edge crossing. `is_nds` says which branch was taken. Enum values are raw
 * server ordinals (Weather/Lighting/MapType/EncounterType.kt); region/bank/map are
 * raw server ids. `reload_player` marks the map the client must re-request its
 * player on; `delete_cache` marks the primary destination map of a warp. Returns
 * 0, or -1 on a truncated/malformed body. */
typedef struct {
    int reload_player;
    int delete_cache;
    int region_id, bank_id, map_id;
    int is_nds;
    int weather;      /* Weather ordinal */
    int lighting;     /* Lighting ordinal */
    int map_type;     /* MapType ordinal */
    /* GBA-only (0 on an NDS map): */
    int width, height;
    int encounter_type;               /* EncounterType ordinal */
    int connection_count;             /* stored (<= MMO_MAP_MAX_CONNECTIONS) */
    int connection_total;             /* on-wire count */
    mmo_map_connection connections[MMO_MAP_MAX_CONNECTIONS];
} mmo_load_map;
int mmo_game_read_load_map(const u8 *body, size_t n, mmo_load_map *out);

/* A MapWeatherModeSetPacket (0xC1, MapWeatherModeSetPacketCodec): a weather mode
 * toggle — `mode` (S8) and `enabled` (U8). The server streams these as the map's
 * weather changes under the player. Returns 0, or -1 on a short body. */
int mmo_game_read_map_weather_mode(const u8 *body, size_t n,
                                   int *out_mode, int *out_enabled);

/* An OverworldWeatherControlPacket (0x1E, OverworldWeatherControlPacketCodec): a
 * tagged weather-effect control keyed by `effect_type` (S8). Only the effect type
 * is surfaced — its variant payload (sky/particle/params/duration) is consumed to
 * keep the stream framed but is not acted on until a weather renderer exists.
 * Returns 0, or -1 on a malformed body. */
int mmo_game_read_weather_control(const u8 *body, size_t n, int *out_effect_type);

/* An EntityLeavePacket (0x08): S64 id only. */
int mmo_game_read_entity_leave(const u8 *body, size_t n, u32 *out_id);

/* An EntityDespawnPacket (0xB7): a reserved byte then an S16 id. */
int mmo_game_read_entity_despawn(const u8 *body, size_t n, u32 *out_id);

/* The opponent side an opening battle carries (BattleFieldStatePacket's
 * OpposingSide). The full party/opponent blocks are a later phase; only the side
 * is read here. */
#define MMO_BATTLE_OPPOSING_WILD    0xFF
#define MMO_BATTLE_OPPOSING_TRAINER 0x04

typedef struct {
    int opposing;    /* raw OpposingSide byte (MMO_BATTLE_OPPOSING_*) */
    int wild;        /* 1 = wild encounter, 0 = trainer battle */
    int background;  /* battle backdrop selector */
} mmo_battle_field_state;

/* A BattleFieldStatePacket (0x30, BattleFieldStatePacketCodec): the field state
 * that opens a battle. Only the fixed header is decoded — the constant lead-in,
 * the backdrop byte and the OpposingSide byte — which is enough to know a battle
 * has begun and whether it is wild or a trainer. The variable party and opponent
 * blocks that follow are consumed by a later phase. Returns 0, or -1 if the
 * header constants do not match or the body is short. */
int mmo_game_read_battle_field_state(const u8 *body, size_t n,
                                     mmo_battle_field_state *out);

/* Frame a ChatMessageSendPacket (0x08) body carrying `text` as a plain chat line
 * (mode 0, no separate message field), the form the server routes to its
 * chat-command dispatcher. */
void mmo_game_write_chat(mmo_wbuf *w, const char *text);

/* --- world state: the select/resync block (opcode already stripped) ------- *
 *
 * These carry the server's authoritative overworld state. Ids are Gen-3 (GBA):
 * party species are National Dex and item ids are region*1000+index, so both
 * cross the 4.1 id map before rendering. Each reader returns 0/count on success
 * and -1 on a truncated/malformed body. */

/* The most party members LocalPlayerState is read for — the engine's party cap
 * (PARTY_SIZE). A longer wire party is truncated and the true count kept. */
#define MMO_WS_PARTY_MAX 6

/* The GBA story-variable range 0x4000..0x40ff: 256 entries, keyed on the wire by
 * (gbaVar - 0x4000) so the key is a single byte. LocalPlayerState carries the
 * whole set the character has, so this is the most it is read for. */
#define MMO_WS_VAR_MAX 256

/* A LocalPlayerStatePacket (0xF3, LocalPlayerStatePacketCodec): the character's
 * region/map, tile, money, gender and party. `party_dex` are server National Dex
 * ids (translate with mmo_id_species_from_server); `party_count` is how many were
 * stored (<= MMO_WS_PARTY_MAX) and `party_total` the on-wire count. moveSpeed,
 * skin/hair, playtime, the packed flags byte, the party forms and both pokedex
 * lists are consumed but not exposed. `badge_count` is a count; the story
 * variables (GBA range 0x4000..0x40ff) are surfaced as (key, value) pairs in
 * `var_key`/`var_val`, `var_stored` held (<= MMO_WS_VAR_MAX) of `var_count` on
 * the wire — the client's server-owned progression store reads them. */
typedef struct {
    int region;
    int map_id;
    int x, y, z;
    s32 money;
    int gender;
    u16 party_dex[MMO_WS_PARTY_MAX]; /* server National Dex */
    int party_count;                 /* stored (<= MMO_WS_PARTY_MAX) */
    int party_total;                 /* on-wire count */
    int badge_count;
    int var_count;                   /* on-wire var count */
    u8  var_key[MMO_WS_VAR_MAX];     /* gbaVar - 0x4000 */
    s16 var_val[MMO_WS_VAR_MAX];
    int var_stored;                  /* stored (<= MMO_WS_VAR_MAX) */
} mmo_local_player_state;
int mmo_game_read_local_player_state(const u8 *body, size_t n,
                                     mmo_local_player_state *out);

/* A StoryFlagUpdatePacket (0x2A, StoryFlagUpdatePacketCodec): region S8, flagId
 * S16LE, enabled S16LE. One region-scoped GBA story flag set or cleared. */
int mmo_game_read_story_flag(const u8 *body, size_t n,
                             int *out_region, int *out_flag_id, int *out_enabled);

/* A WorldFlagTableResetPacket (0x0A, WorldFlagTableResetPacketCodec): a U8-count
 * list of U16LE-length-prefixed byte groups. Each non-empty group is a zlib
 * stream that inflates to a world-flag block (the server's are 67 bytes); an
 * empty group is a zero-length block. Inflates each group into `blocks` — a flat
 * array of `group_cap` slots, `block_cap` bytes each, slot i at
 * blocks + i*block_cap — writing each block's decoded length to `lens[i]` and the
 * group count to *count. Returns 0, or -1 on a malformed frame, more groups than
 * group_cap, a block larger than block_cap, or a group that fails to inflate. */
int mmo_game_read_world_flag_reset(const u8 *body, size_t n,
                                   u8 *blocks, int block_cap,
                                   int *lens, int group_cap, int *count);

/* One bag stack from the ItemStacks snapshot (0x40). */
typedef struct {
    u16 item_id;   /* server item id (region*1000 + index; cross via idmap) */
    int quantity;
} mmo_item_stack;

/* Read the bag ItemStacks snapshot (0x40). It rides the BattleSideParty wire
 * shape (side S8, replace U8, then a U16LE-prefixed list of monster records whose
 * front-sprite field carries the item id and back-sprite the quantity —
 * itemStacksPacket). Stores up to `cap` stacks into `out`, writes the on-wire
 * count to *total (may exceed cap), and returns the number stored, or -1 on a
 * malformed body. */
int mmo_game_read_item_stacks(const u8 *body, size_t n,
                              mmo_item_stack *out, int cap, int *total);

#endif /* MMO_GAME_H */
