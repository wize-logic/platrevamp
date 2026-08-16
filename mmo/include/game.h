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
#define MMO_GAME_OP_CREATE_CHAR 0x03 /* c2s CreateCharacter */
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

/* c2s PokemonMovePacket: a monster picked up from one container slot and put
 * down on another. Deposits, withdrawals and reorders are all this one gesture,
 * and a batch may carry several at once (the game client pairs the slots it
 * dragged and sends them together). Chat only ever goes up on 0x08; the game
 * client keeps chat off this opcode entirely. */
#define MMO_GAME_OP_POKEMON_MOVE 0x09

/* The move-learn pair. A monster that levels past a move it can learn gets one
 * of these per move: the slot the move went into, or MMO_MOVE_LEARN_NO_SLOT when
 * every slot was taken. Only the slotless one is a question, and the answer goes
 * back on 0x0A naming the slot to drop — or MMO_MOVE_LEARN_NO_SLOT to keep the
 * moveset as it is. Both directions carry exactly one move; the game client
 * neither sends nor reads a list. (0x0A s2c is WorldFlagTableReset — the two
 * directions have their own opcode tables and this is not the same packet.) */
#define MMO_GAME_OP_MOVE_LEARN_PROMPT 0x17 /* s2c MoveLearnPrompt */
#define MMO_GAME_OP_MOVE_LEARN_REPLY  0x0A /* c2s MoveLearnReply */

/* The evolution pair. The server decides a monster evolves and names the species
 * it becomes; the client only plays it. The answer says whether the evolution
 * went through — the game client sends `true` the moment its animation reaches
 * the species swap, and `false` only when the player stopped it, which the prompt
 * has to permit. A prompt that does not permit it still gets an answer: closing
 * the screen on a prompt that cannot be cancelled counts as accepting. */
#define MMO_GAME_OP_EVOLUTION_PROMPT 0x18 /* s2c EvolutionPrompt */
#define MMO_GAME_OP_EVOLUTION_REPLY  0x0B /* c2s EvolutionPromptResponse */

/* The breeding group. The player picks two parents, the server answers with what
 * the egg would be, and a submit commits it. 0x73 is a different packet in each
 * direction — the request going up, the forecast coming down — the way 0x0A is.
 * An egg itself is not a packet: it is a monster record with its egg flag set,
 * and it hatches when the server clears that flag and re-sends the container. */
#define MMO_GAME_OP_BREEDING_ASSIGN   0x73 /* c2s AssignBreedingSlot */
#define MMO_GAME_OP_BREEDING_FORECAST 0x73 /* s2c BreedingForecast */
#define MMO_GAME_OP_BREEDING_SUBMIT   0x40 /* c2s SubmitBreedingParty */
#define MMO_GAME_OP_EGG_INCUBATORS    0x7E /* s2c EggIncubatorSlots */

/* s2c BattleFieldStatePacket: the field state that opens a battle scene. Carries
 * whether the opponent is wild or a trainer; the server decides an encounter has
 * begun and sends this, the client no longer rolls one locally. */
#define MMO_GAME_OP_BATTLE_FIELD_STATE 0x30

/* The battle scene's two ends. s2c EntityPresence says which scene the server
 * holds an entity in; for the local player that is the only per-player frame
 * that marks both the way in and the way out. c2s MapLoadedAck with an empty
 * body is what the server waits on before it settles a finished battle, and c2s
 * BattleActionSelect is the turn intent that ends one. */
#define MMO_GAME_OP_ENTITY_PRESENCE      0x0F /* s2c EntityPresence */
#define MMO_GAME_OP_MAP_LOADED_ACK       0x33 /* c2s MapLoadedAck (empty = ready) */
#define MMO_GAME_OP_BATTLE_ACTION_SELECT 0x32 /* c2s BattleActionSelect */

/* s2c presence opcodes: other entities appearing, stepping, turning and leaving
 * (GameProtocol.kt). LoadEntity shares 0x05 with the c2s RequestPlayer; a s2c
 * LoadEntity is a spawn. Two step variants exist — 0xE4 EntityMove for NDS maps
 * (S16 tile) and 0xEA GbaEntityMove for GBA maps (U8 tile) — and two removals —
 * 0x08 EntityLeave (left view) and 0xB7 EntityDespawn (removed). */
#define MMO_GAME_OP_LOAD_ENTITY   0x05  /* s2c LoadEntity: another entity spawned */
#define MMO_GAME_OP_ENTITY_TURN   0x07  /* s2c EntityFaceTurn */
#define MMO_GAME_OP_ENTITY_SNAP   0x11  /* s2c NpcUpdate: seat a pose, no walk */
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
 * Returns -1 on a truncated body. A join that has to name a later row uses
 * mmo_game_read_character_list instead. */
int mmo_game_read_first_character_id(const u8 *body, size_t n, s64 *out_id);

/* The name the server accepts on CreateCharacter, and the twelve cosmetic slots
 * a SkinSet can populate. Type is 10 bits and colour is 6, packed into one
 * little-endian word per present slot. */
#define MMO_CHAR_NAME_MAX     32
#define MMO_SKIN_SLOTS        12
#define MMO_SKIN_TYPE_MASK    0x03FFu
#define MMO_SKIN_COLOR_SHIFT  10
#define MMO_SKIN_COLOR_MASK   0x3Fu
#define MMO_SKIN_HAS_OVERRIDES 0x8000u

/* Slot order is the wire's: bit 0 of the mask is the forehead, bit 11 the bike.
 * The names are only for the CLI; the packet carries the bit, not the word. */
enum {
    MMO_SKIN_FOREHEAD = 0,
    MMO_SKIN_HAT,
    MMO_SKIN_HAIR,
    MMO_SKIN_EYES,
    MMO_SKIN_FACIAL_HAIR,
    MMO_SKIN_BACK,
    MMO_SKIN_TOP,
    MMO_SKIN_GLOVES,
    MMO_SKIN_FOOTWEAR,
    MMO_SKIN_LEGGINGS,
    MMO_SKIN_FISHING_ROD,
    MMO_SKIN_BIKE
};

typedef struct {
    u8  present;   /* 1 if this slot contributes a word to the mask */
    u16 type;      /* 0..1023 */
    u8  color;     /* 0..63 */
} mmo_skin_slot;

typedef struct {
    int          region_selection_index; /* SkinSet leading byte */
    mmo_skin_slot slot[MMO_SKIN_SLOTS];
} mmo_skin_set;

typedef struct {
    const char  *name;             /* Latin-1, at most MMO_CHAR_NAME_MAX */
    int          gender;           /* 0 male, 1 female */
    int          starting_region;  /* wire region id */
    mmo_skin_set appearance;
} mmo_create_character;

/* The leading fields of the first CharactersList entry, enough to name what
 * came back after a create. `gender` is -1 when the body ended before rivalSex. */
typedef struct {
    int  count;
    s64  id;
    char name[MMO_CHAR_NAME_MAX + 1];
    int  gender;
} mmo_character_ref;

/* Write a CreateCharacter body (no opcode): UTF-16LE name, S8 gender, S8
 * starting region, then a SkinSet — regionSelectionIndex, U16LE slot mask,
 * one U16LE packed word per set bit. Returns 0, or -1 if the name is empty
 * or longer than 32, the gender is not 0/1, or a slot's type/colour does not
 * fit the 10+6 packing. */
int mmo_game_write_create_character(mmo_wbuf *w, const mmo_create_character *in);

/* Like mmo_game_read_first_character_id, and when the body continues far enough
 * it also takes the first CharacterInfo's UTF-16 name and rivalSex (the field
 * that stores the character's own gender). Returns 0, or -1 on a truncated
 * count/id. A list that stops after the id still succeeds: name is empty and
 * gender is -1. */
int mmo_game_read_first_character(const u8 *body, size_t n, mmo_character_ref *out);

/* One CharactersList entry, after the count. `gender` and `region` are -1 when
 * the CharacterInfo ended before those fields. */
typedef struct {
    s64  id;
    char name[MMO_CHAR_NAME_MAX + 1];
    int  gender; /* rivalSex */
    int  region; /* positionRegionId */
} mmo_character;

/* How many entries a join will hold. The packet's U8 allows 255; nothing here
 * has seen an account with more than a handful, and a later row is still
 * walked so a name/region pick past this cap still works. */
#define MMO_CHAR_LIST_MAX 16

typedef struct {
    int           count; /* the U8 on the wire */
    int           held;  /* entries stored, min(count, MMO_CHAR_LIST_MAX) */
    mmo_character entry[MMO_CHAR_LIST_MAX];
} mmo_character_list;

/* Walk every CharacterEntry: CharacterInfo (the short form the server writes
 * and the 31914 list capture uses), both SkinSets, the optional guild, and
 * the party. Returns 0, or -1 on a truncated body. A well-formed list is
 * consumed to its last byte. */
int mmo_game_read_character_list(const u8 *body, size_t n, mmo_character_list *out);

/* Choose one row of a walked list. A non-empty `name` is a case-insensitive
 * exact match; `index` >= 0 is that 0-based slot; `region` >= 0 is the unique
 * character whose positionRegionId is that id. At most one of those may be
 * set; none means slot 0. Returns the index, or -1 with a short reason in
 * `err` (a missing name, an index past the list, a region with zero or two
 * or more matches, or two selectors at once). */
int mmo_game_pick_character(const mmo_character_list *list,
                            const char *name, int index, int region,
                            char *err, size_t errcap);

/* --- presence: other entities (opcode already stripped) ------------------ *
 *
 * Server entity ids are S64; the client keys its compact entity model on the low
 * 32 bits, which are unique within a map session. Tile coordinates come across as
 * the server's (x, y): x is the field's x axis, y is the field's z axis (the
 * north-south axis; see mmo_game_write_movement). Directions arrive as server
 * Direction ordinals; map them with mmo_game_dir_to_ds before handing them to the
 * engine. Each reader returns 0 on success, -1 on a truncated/malformed body. */

/* A LoadEntityPacket (0x05): a full spawn. `name` is the low-byte (Latin-1)
 * rendering of the packet's UTF-16LE name (truncated to cap).
 *
 * The layout below is the one the 31914 client reads, taken from its own reader
 * rather than from our encoder, and it differs from ours in four places:
 *
 *   - the byte after the entity id is the peer's **gender**, which selects the
 *     body its sprite is drawn from. Our server left it a reserved zero, so every
 *     peer used to render male;
 *   - the heading is the low **two bits** of one packed byte, whose 0x08 bit is a
 *     separate boolean. Reading the whole byte as a heading turns a set 0x08 into
 *     a nonsense direction;
 *   - the SkinSet's slot mask carries a flag in its top bit: when set, every
 *     populated slot's 16-bit word is followed by one more byte. Missing them
 *     desynchronises the rest of the packet, name included;
 *   - the flags 0x10 tail is a bare UTF-16 string — a prefix shown in brackets
 *     before the name — with no leading 32-bit field.
 *
 * `status_flags` and `entity_state` are the two bytes after the heading. Their
 * meaning is not established by a capture: the retail client tests the first
 * bitwise and keeps the second as a small enum, so they are carried verbatim
 * under descriptive names rather than given invented ones.
 *
 * origin: retail | mmo_load_entity — the 0x05 layout, transcribed from the
 * retail client's own reader rather than from our encoder */
typedef struct {
    u32  entity_id;
    int  gender;         /* body the sprite is drawn from (0 male, 1 female) */
    int  region_id, bank_id, map_id;
    int  x, y, z;
    int  facing;         /* heading: the low 2 bits of the packed heading byte */
    int  facing_flag;    /* that byte's 0x08 bit; retail matches it against a
                          * tile's own flag when binding an entity to a tile */
    int  skin_region;    /* SkinSet.regionSelectionIndex (U8 leading byte) */
    int  skin_count;     /* number of populated cosmetic skin slots */
    mmo_skin_set appearance; /* kept slots; type/colour as the packet sent them */
    int  status_flags;   /* per-entity bit set; per-bit meaning unestablished */
    int  entity_state;   /* small enum, 0 = none; meaning unestablished */
    int  has_follower;   /* flags & 0x04 */
    int  follower_dex;   /* followerDexId when has_follower, else 0 */
    char name[64];
    char name_prefix[32]; /* flags & 0x10; drawn as "[prefix]name" */
} mmo_load_entity;
int mmo_game_read_load_entity(const u8 *body, size_t n, mmo_load_entity *out);

/* A GbaEntityMovePacket (0xEA): one entity's new tile after a step on a GBA map.
 * Tile x/y are U8 (the game client sign-extends them, so a GBA grid never
 * exceeds 127 tiles); `movement_mode` doubles as the model's move-speed index
 * (default 2 = walk). The step ends in one packed byte: the low two bits are the
 * heading, bit 3 a boolean the game client carries in the position record, and
 * the rest is unread. `dir_flags` keeps that byte whole. */
typedef struct {
    u32 entity_id;
    int bank_id, map_id;
    int x, y;
    int movement_mode;
    int direction;       /* heading, the packed byte's low two bits */
    int dir_flags;       /* the packed byte verbatim */
} mmo_gba_move;
int mmo_game_read_gba_move(const u8 *body, size_t n, mmo_gba_move *out);

/* An EntityMovePacket (0xE4): one entity's new tile after a step on an NDS map.
 * Tile x/y are S16; the trailing byte is packed as in mmo_gba_move. */
typedef struct {
    u32 entity_id;
    int x, y;
    int direction;       /* heading, the packed byte's low two bits */
    int dir_flags;       /* the packed byte verbatim */
} mmo_entity_move;
int mmo_game_read_entity_move(const u8 *body, size_t n, mmo_entity_move *out);

/* An NpcUpdatePacket (0x11): a whole pose seated on one entity at once, which the
 * game client applies by dropping the entity's queued walk and placing it — the
 * scripted-cutscene reposition, and the only packet that moves the local player
 * without a step. Same field order as a full-mask step: id, region, bank, map,
 * S16 tile, movement mode, then the packed heading byte. */
typedef struct {
    u32 entity_id;
    int region_id, bank_id, map_id;
    int x, y;
    int movement_mode;
    int direction;       /* heading, the packed byte's low two bits */
    int dir_flags;       /* the packed byte verbatim */
} mmo_entity_snap;
int mmo_game_read_entity_snap(const u8 *body, size_t n, mmo_entity_snap *out);

/* An EntityFaceTurnPacket (0x07): one entity turned in place. `facing` is an S8:
 * 0..3 is a heading, -1 asks for the heading that points at the local player,
 * and anything else the game client drops on the floor. */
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
 * an NDS map carries an unknown halfword, a U8-prefixed list of halfword pairs
 * and lighting/weather/mapType, a GBA map the full tile block (dimensions, border
 * tiles, an optional gzip inner blob, the connection list and an optional
 * trailer). This reader consumes the whole body so the inbound stream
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
    /* NDS-only (0 on a GBA map). Both are carried, not interpreted: `nds_unknown`
     * is the leading halfword and `nds_pair_count` how many halfword pairs the
     * list held — the meaning of neither is established. */
    int nds_unknown;
    int nds_pair_count;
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
 * that opens a battle. Only the head is decoded — the backdrop byte and the
 * OpposingSide byte — which is enough to know a battle has begun and whether it
 * is wild or a trainer. The side byte is not at a fixed offset: it follows a
 * descriptor list, a monster-block list and a presence word, and is present only
 * when the presence word's low-order side bit is set. Reaching it is a walk, and
 * a shape the walk cannot cross — a non-empty monster-block list, or a presence
 * word without the side bit — returns -1 rather than reading a byte off a guessed
 * offset. The party and opponent blocks that follow are a later phase's. Returns
 * 0, or -1 on a body this reader cannot walk. */
int mmo_game_read_battle_field_state(const u8 *body, size_t n,
                                     mmo_battle_field_state *out);

/* The scene an EntityPresencePacket names. The retail client keeps the byte as a
 * small enum and only two of its values are ever seen: the overworld, and a
 * battle. Anything else is carried as its raw value and acted on by nobody. */
#define MMO_PRESENCE_OVERWORLD 0
#define MMO_PRESENCE_IN_BATTLE 1

typedef struct {
    u32 entity_id;
    int status;      /* raw status byte (MMO_PRESENCE_*) */
} mmo_entity_presence;

/* An EntityPresencePacket (0x0F): an entity id at full width then one status
 * byte, which is what the retail client's own reader takes (`f/Bz0.qP1` reads a
 * long then a byte it looks up in an enum). Ids are truncated to 32 bits the way
 * every other presence packet's is. Returns 0, or -1 on a short body. */
int mmo_game_read_entity_presence(const u8 *body, size_t n,
                                  mmo_entity_presence *out);

/* The turn intents a battler may send (BattleAction.kt). Only the run-away kind
 * is framed here; the rest of the surface — a move, an item, a switch, each with
 * its own tail — is a later task's. */
#define MMO_BATTLE_ACTION_MOVE   0
#define MMO_BATTLE_ACTION_ITEM   1
#define MMO_BATTLE_ACTION_SWITCH 2
#define MMO_BATTLE_ACTION_RUN    3

/* Frame a BattleActionSelectPacket (0x32) body carrying the run-away intent: the
 * slot reference, then the action kind, and — for a run — nothing else. Fleeing
 * is the server's decision; this only says the player asked. */
void mmo_game_write_battle_run(mmo_wbuf *w);

/* Frame a ChatMessageSendPacket (0x08) body carrying `text` as a plain chat line
 * (mode 0, no separate message field), the form the server routes to its
 * chat-command dispatcher. */
void mmo_game_write_chat(mmo_wbuf *w, const char *text);

/* One monster moved from one container slot to another. Both slots are signed on
 * the wire; the game client refuses to send a negative one, and so does the
 * writer below. */
typedef struct {
    u8  from_container;
    s16 from_slot;
    u8  to_container;
    s16 to_slot;
} mmo_pokemon_move;

/* The most pairs one PokemonMovePacket carries. The count is a byte and the game
 * client refuses a batch longer than this, so a longer one would be a packet no
 * real client sends. */
#define MMO_POKEMON_MOVE_MAX 127

/* Frame a PokemonMovePacket (0x09) body: a byte pair count, then per pair the
 * source container byte, the source slot little-endian, and the same two for the
 * destination. Returns 0, or -1 on a batch the game client would not send — none,
 * more than MMO_POKEMON_MOVE_MAX, a negative slot, or a pair that lands where it
 * started. */
int mmo_game_write_pokemon_move(mmo_wbuf *w, const mmo_pokemon_move *moves,
                                int count);

/* --- move learn (0x17 / 0x0A) -------------------------------------------- */

/* The slot a move learn carries when the moveset was full, and the slot an
 * answer carries when the player kept the moves it had. */
#define MMO_MOVE_LEARN_NO_SLOT (-1)

/* Move slots a monster has. The chooser the game client opens draws exactly this
 * many buttons plus the new move. */
#define MMO_MOVE_SLOTS 4

/* One move a monster gained. `slot` is the move slot it went into, or
 * MMO_MOVE_LEARN_NO_SLOT when it needs an answer first. */
typedef struct {
    s64 monster_id;
    int slot;
    int move_id;
} mmo_move_learn;

/* Read a MoveLearnPromptPacket (0x17) body: the monster id, a signed slot byte
 * and the move id. Returns 0, or -1 on a short body. */
int mmo_game_read_move_learn(const u8 *body, size_t n, mmo_move_learn *out);

/* Frame a MoveLearnReplyPacket (0x0A) body: the same three fields back. `slot`
 * is 0..MMO_MOVE_SLOTS-1 to drop that move, or MMO_MOVE_LEARN_NO_SLOT to keep
 * the moveset. Returns 0, or -1 on a slot outside that range. */
int mmo_game_write_move_learn_reply(mmo_wbuf *w, s64 monster_id, int slot,
                                    int move_id);

/* --- evolution (0x18 / 0x0B) --------------------------------------------- */

/* One monster the server has decided is evolving. `species` is what it becomes,
 * as a server National Dex id; `cancelable` is whether the player is allowed to
 * stop it, which is the server's call and not a client preference. */
typedef struct {
    s64 monster_id;
    int species;
    int cancelable;
} mmo_evolution;

/* Read an EvolutionPromptPacket (0x18) body: the monster id, the species it
 * becomes and the cancelable byte. Returns 0, or -1 on a short body. */
int mmo_game_read_evolution(const u8 *body, size_t n, mmo_evolution *out);

/* Frame an EvolutionPromptResponsePacket (0x0B) body: the monster id and whether
 * the evolution went through. Returns 0. */
int mmo_game_write_evolution_reply(mmo_wbuf *w, s64 monster_id, int accepted);

/* --- breeding and eggs (0x73, 0x40, 0x7E) -------------------------------- *
 *
 * Nothing here is decided on this side. The client names two parents and the
 * server answers with the egg it would produce; the numbers in that answer are
 * the server's arithmetic and are only drawn.
 *
 * Field meanings below are the 31914 client's own reader and the screen it feeds
 * — string ids from its `data/strings` are quoted where they establish one.
 * Anything they do not establish is carried at its own width under a name that
 * says so.
 *
 * origin: retail | mmo_incubators — the breeding and incubator field meanings,
 * and the two constants below, from the retail client's own screen and item
 * text */

/* Incubator slots the client is shown at once: a permanent one plus the seven
 * temporary ones the game client's own text caps them at ("Up to 7 temporary
 * Incubator can be used at the same time"). The wire count is a byte, so a
 * longer list is truncated with the on-wire count kept, the way a container is. */
#define MMO_INCUBATOR_SLOTS_MAX 8

/* A temporary incubator breaks after this many uses — the denominator the game
 * client fills its wear bar with (`uses / 500`), and the number its item text
 * quotes ("It can be used up to 500 times before it breaks"). */
#define MMO_INCUBATOR_USES_FULL 500

/* One incubator slot. The id is read at full width and dropped by the game
 * client's own reader, so it is carried here verbatim and unnamed rather than
 * guessed at; `uses_left` is what the wear bar and the "{00} uses left" line
 * draw. */
typedef struct {
    s64 id;
    int uses_left;
} mmo_incubator_slot;

typedef struct {
    int total;                 /* slots on the wire */
    int count;                 /* slots stored (<= MMO_INCUBATOR_SLOTS_MAX) */
    int trailing;              /* bytes past the last slot the game client reads */
    mmo_incubator_slot slot[MMO_INCUBATOR_SLOTS_MAX];
} mmo_incubators;

/* Read an EggIncubatorSlotsPacket (0x7E) body: a byte count, then per slot an
 * id and a halfword of uses. Returns 0, or -1 on a body that runs short. */
int mmo_game_read_incubators(const u8 *body, size_t n, mmo_incubators *out);

/* Forecast caps. The stat entries are one per stat the game client draws (its IV
 * grid is the engine's six) and the move list is one per move slot, but every
 * count on the wire is a byte: a longer list is truncated with the on-wire count
 * kept, and the reader still crosses the whole body so `trailing` stays honest. */
#define MMO_BREED_STATS_MAX      6
#define MMO_BREED_CONTRIB_MAX    8
#define MMO_BREED_MOVES_MAX      4  /* the four rows its move grid has */
#define MMO_BREED_SHININESS_MAX  8

/* One IV the egg might get in a stat, and how likely it is. The game client
 * sorts these, prints the lowest and highest `value` as the stat's range, and
 * lists each as "{value}: {chance}%" — or under `label`, a string id in its own
 * text table naming the pass ("High pass", "Low pass", "Average"), when the
 * server sends one above zero. */
typedef struct {
    int value;                 /* the IV this outcome would give, 0..31 */
    float chance;              /* its share, drawn as a percentage */
    s32 label;                 /* a game-client string id, or <= 0 for none */
} mmo_breed_outcome;

/* One stat's forecast. Entries are indexed by stat in the order the game client's
 * own stat enum uses — hp, atk, def, speed, spAtk, spDef — which is the order a
 * monster record's IVs are already in, so a stat indexes both the same way.
 * `guaranteed` draws the value green, and `item_id` is the held item that fixed
 * it ("Guaranteed inheritance due to {item}"), 0 when nothing did. */
typedef struct {
    int guaranteed;
    int item_id;
    int outcome_total;
    int outcome_count;
    mmo_breed_outcome outcome[MMO_BREED_CONTRIB_MAX];
} mmo_breed_stat;

/* How a forecast move would be known. The game client draws string 2533 + this
 * byte beside the move, which is what names them. */
#define MMO_BREED_MOVE_LEVEL_UP  0 /* "Normally learned move." */
#define MMO_BREED_MOVE_EARLY     1 /* "…taught early by parents." */
#define MMO_BREED_MOVE_PARENT    2 /* "<type> move known by a parent." */
#define MMO_BREED_MOVE_EGG       3 /* "EGG move known by a parent." */
#define MMO_BREED_MOVE_ITEM      4 /* "…due to an item held by a parent." */

/* Who the egg's original trainer would be. The game client draws the player's own
 * OT for 0 and 1, marks 1 with an asterisk ("doesn't count for the 'Caught OT'")
 * and draws "Unknown OT" for 2; a byte outside 0..2 reads as 2, as its own reader
 * does. */
#define MMO_BREED_OT_SELF         0
#define MMO_BREED_OT_SELF_UNMARKED 1
#define MMO_BREED_OT_UNKNOWN      2

/* A BreedingForecastPacket (0x73 s2c). Everything past `has_preview` is only
 * present when it is set — the server answers a pairing it will not breed with
 * the two parents and a zero byte. */
typedef struct {
    s64 parent[2];
    int has_preview;
    int species;               /* server National Dex (cross via the id map) */
    int form;
    int stat_total, stat_count;
    mmo_breed_stat stat[MMO_BREED_STATS_MAX];
    int shininess_total, shininess_count;
    int shininess[MMO_BREED_SHININESS_MAX]; /* rarity kinds, each equally likely */
    int move_total, move_count;
    int move_id[MMO_BREED_MOVES_MAX];       /* server move ids */
    int move_source[MMO_BREED_MOVES_MAX];   /* MMO_BREED_MOVE_* */
    int ot;                    /* MMO_BREED_OT_* */
    int nature;                /* 0..24, the same numbering the engine uses */
    /* Whether the player may pick the egg's gender for this pairing. The game
     * client hides the three gender buttons and the cost line when it is clear,
     * drops any choice already made back to MMO_BREED_GENDER_ANY, and draws the
     * gender the forecast itself came out with instead. */
    int gender_selectable;
    /* What the two gender buttons cost. The game client labels both with
     * "Gender Cost: ${00}" and charges gender_cost[0] for MMO_BREED_GENDER_FIRST
     * and gender_cost[1] for MMO_BREED_GENDER_SECOND; leaving it open is free. */
    s32 gender_cost[2];
    int trailing;              /* bytes past the last field the game client reads */
} mmo_breeding_forecast;

/* Read a BreedingForecastPacket (0x73) body. Returns 0, or -1 on a body that runs
 * short. */
int mmo_game_read_breeding_forecast(const u8 *body, size_t n,
                                    mmo_breeding_forecast *out);

/* The gender the player asked the egg to be. The game client's three buttons send
 * exactly these three values and nothing else; ANY is what a pairing starts at
 * and what it drops back to when the server says the gender is not selectable. */
#define MMO_BREED_GENDER_ANY    (-1)
#define MMO_BREED_GENDER_FIRST  0
#define MMO_BREED_GENDER_SECOND 1

/* Ask the server what a pairing would produce (0x73 c2s): the player's own
 * monster, the partner's, and the gender being asked for. Sent when the second
 * parent is put down and again on every gender button; the forecast above is the
 * answer. Returns 0, or -1 on a gender outside the three the buttons send. */
int mmo_game_write_breeding_assign(mmo_wbuf *w, s64 own_id, s64 partner_id,
                                   int gender);

/* Parents a submit carries. The game client's breeding screen has exactly two
 * parent tiles and its packet's array is unprefixed, so the count is not on the
 * wire — the server takes it from the body length. */
#define MMO_BREED_PARENTS 2

/* The byte a submit carries when no breeding item was selected. */
#define MMO_BREED_NO_ITEM (-1)

/* Frame a SubmitBreedingPartyPacket (0x40) body: the breeding session's own byte,
 * the two parents at full width and unprefixed, the gender choice, and the
 * selected item's key. `item_key` is the byte the game client takes off the item
 * it has selected — one field of its item table, whose meaning nothing here
 * establishes — or MMO_BREED_NO_ITEM for none. Returns 0, or -1 on a gender
 * choice outside the three buttons. */
int mmo_game_write_breeding_submit(mmo_wbuf *w, int session,
                                   const s64 parent[MMO_BREED_PARENTS],
                                   int gender, int item_key);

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
 * (gbaVar - 0x4000). The wire key is a halfword, so it can name more than this
 * range holds; a key past the end is kept here but dropped by the store.
 * LocalPlayerState carries the whole set the character has, so this is the most
 * it is read for. */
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
    u16 var_key[MMO_WS_VAR_MAX];     /* gbaVar - 0x4000 */
    s8  var_val[MMO_WS_VAR_MAX];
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
 * stream holding a big-endian U16 bit-array length, that many bytes of flag
 * bits, and a U8-counted list of keyed 32-bit flag words (big-endian S16 key,
 * S32 value); an empty group is an empty bit array. Inflates each group into
 * `blocks` — a flat array of `group_cap` slots, `block_cap` bytes each, slot i at
 * blocks + i*block_cap — leaving just the bit array there, its length in
 * `lens[i]`, and the group count in *count. The keyed words are walked but not
 * kept: nothing reads them yet, and walking them is what proves the block was
 * crossed to its exact end. Returns 0, or -1 on a malformed frame, more groups
 * than group_cap, a block larger than block_cap, a group that fails to inflate,
 * or a block whose parts do not add up to its inflated length. */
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

/* --- monster containers (0x13) ------------------------------------------- *
 *
 * One container (party, PC, daycare, a battle box) and the monsters in it. The
 * game client keeps one object per container kind and applies the packet to it;
 * this reader is that packet, walked field for field the way the client's own
 * reader walks it. The record inside is the same one the character list carries,
 * so it must end exactly where the client stops — a record one byte out desyncs
 * every record after it in the list. */

/* Container kinds, as the wire byte names them. The client maps the byte through
 * its own container table; only the two the client sizes explicitly are named
 * here (its party table holds 6, its PC table 660). */
#define MMO_CONTAINER_PC    0
#define MMO_CONTAINER_PARTY 1

/* Moves per record: four slots always go on the wire, empty ones included. */
#define MMO_MON_MOVES 4

/* Stats per record, in the order the record itself uses: HP, attack, defense,
 * speed, special attack, special defense. That order is the game client's own
 * stat enum (its EV array is indexed by it, and so is the IV word's bit
 * position), and it is also the engine's `enum PokemonStat`, so an EV or IV read
 * here indexes an engine stat array directly. */
#define MMO_MON_STATS 6

/* Natures are derived, not sent: the client computes `nature = seed % 25` and
 * looks the result up in a 25-entry table whose order is the usual one (0 hardy,
 * 1 lonely, … 24 quirky) — the same numbering the engine uses. */
#define MMO_MON_NATURES 25

/* Ability slots. 0 and 1 are the species' two ordinary abilities; 2 is the
 * hidden ability, which is a post-Gen-4 concept the engine cannot draw. The
 * client only trusts a hidden slot from a container that deals in battle
 * monsters; anywhere else a 2 without the hidden-ability rarity bit is read back
 * as slot 0. This is the bit set of container bytes it trusts. */
#define MMO_ABILITY_SLOT_HIDDEN   2
#define MMO_CONTAINER_HIDDEN_OK   0x9210u  /* containers 4, 9, 12 and 15 */
/* Trainer and nickname buffers. The engine's own name cap is 7 characters; the
 * wire is not bounded by that, so a longer name is truncated here rather than
 * refused. */
#define MMO_MON_NAME 32

/* One monster record. Named fields are the ones with an established meaning; the
 * rest are crossed at their own width and dropped (see PokemonCodec's notes on
 * why a record is never walked as opaque runs). */
typedef struct {
    s64 id;                      /* the monster's own id; the client keys on it */
    s64 owner_id;
    int container;               /* the record's own container byte */
    int slot;                    /* containerSlot */
    u16 dex_id;                  /* server National Dex (cross via the id map) */
    s32 seed;
    char ot[MMO_MON_NAME];       /* original trainer */
    char nickname[MMO_MON_NAME]; /* empty when the species name is shown */
    int level;
    int hp;                      /* current HP */
    s32 xp;
    u16 move_id[MMO_MON_MOVES];  /* server move ids; 0 = empty slot */
    u8  move_pp[MMO_MON_MOVES];
    u8  move_pp_up[MMO_MON_MOVES]; /* PP Ups applied, 0..3 (two bits per slot) */
    u8  ev[MMO_MON_STATS];       /* effort, in the stat order above */
    u8  iv[MMO_MON_STATS];       /* the word below, unpacked, same stat order */
    s32 iv_bits;                 /* packed 30-bit word, six 5-bit stats */
    int nature;                  /* 0..24, derived from `seed` (not on the wire) */
    int ability_slot;            /* 0, 1, or MMO_ABILITY_SLOT_HIDDEN */
    int friendship;              /* 0..255; the summary shows it as a percentage */
    int form;                    /* alternate forme, 0 for the ordinary one */
    u16 rarity;                  /* shiny/hidden-ability/alpha/... bit set */
    s32 caught_at;               /* unix seconds */
    int egg;
} mmo_monster;

/* Rarity bits, checked against the game client's own accessors. Bit 0 and bit 3
 * are both shiny (the client treats either as shiny and bit 3 as the rarer of
 * the two); the client also reads bit 7, a bit 8 it only honours on species 492,
 * and a bit 10 about who may hold the monster, none of which are named here
 * because nothing establishes what they mean. */
#define MMO_RARITY_SHINY          0x0001
#define MMO_RARITY_HIDDEN_ABILITY 0x0002
#define MMO_RARITY_ALPHA          0x0004
#define MMO_RARITY_SECRET_SHINY   0x0008
#define MMO_RARITY_FATEFUL        0x0010

/* A PokemonContainerPacket (0x13). `has_change` asks the client to replace the
 * container before applying the records; without it the records are merged into
 * what is already there, keyed by monster id. `deleted` drops the container
 * entirely and carries no records. `unknown_word` rides a third flag bit; the
 * client reads it and never uses it, so it is carried verbatim.
 *
 * `trailing` is how many bytes were left after the last record the client would
 * read. It is zero for a well-formed packet and non-zero for an encoder that
 * writes a record at the wrong length — the defect class that locked a character
 * out of the game — so a caller reports it rather than ignoring it. */
typedef struct {
    int container;        /* the wire container byte (MMO_CONTAINER_*) */
    int has_change;
    int deleted;
    int has_unknown_word; /* flags bit 2: the word below was present */
    u16 unknown_word;
    int total;            /* records on the wire */
    int count;            /* records stored (<= cap) */
    int trailing;         /* bytes past the last record the client reads */
} mmo_pokemon_container;

/* Read a monster-container packet, storing the first `cap` records into `mons`.
 * Returns 0, or -1 on a body that runs short, or on a record count or trailing
 * list length above 127: the client sizes both arrays from a *signed* byte, so
 * either one throws there and the character never finishes loading. */
int mmo_game_read_pokemon_container(const u8 *body, size_t n,
                                    mmo_pokemon_container *out,
                                    mmo_monster *mons, int cap);

#endif /* MMO_GAME_H */
