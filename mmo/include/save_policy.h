#ifndef PLATREVAMP_SAVE_POLICY_H
#define PLATREVAMP_SAVE_POLICY_H
/* save_policy.h — who owns each block of the engine's save file.
 *
 * The engine keeps its whole game state in one RAM-mirrored save image and
 * hands out raw pointers into it (SaveData_SaveTable): every accessor reads and
 * writes the block in place, and the engine self-checks its own CRC and
 * persists the image through the DS card-backup path to a real .sav file. A
 * single-player game owns all of that. A server-authoritative client does not:
 * the money, party, bag, flags and position the engine reads are the server's,
 * not the client's, so they cannot be trusted from a local file — they must be
 * seated from the server each session and never written back to disk.
 *
 * But the engine cannot simply stop reading those blocks; every SaveData_Get*
 * still dereferences the image, and a missing block faults. So the client keeps
 * the image, and this module says, per block, what is allowed to happen to it:
 *
 *   MMO_SAVE_LOCAL   - the device's own identity and the cry it recorded. The
 *                      engine reads and writes them; they persist to the local
 *                      file.
 *   MMO_SAVE_SERVER  - server-authoritative game state. Seated into the image
 *                      from the server (Phase 4's WorldState) and read from
 *                      there, but never persisted locally: a save of one of
 *                      these blocks is trapped, not written.
 *   MMO_SAVE_SERVICE - inherently-networked features (GTS, Wi-Fi lists,
 *                      mystery gift, mail). These become out-of-band server
 *                      services; the engine's own paths for them are stubbed
 *                      (pc/stubs.list), so the block stays inert — neither
 *                      seated nor persisted.
 *
 * The two operational questions the rest of the client asks are
 * mmo_save_persist_locally() (may a save of this block reach the disk?) and
 * mmo_save_seat_from_server() (does this block get filled from server state?).
 * A session never answers the first with a file: PLATREVAMP_SESSION forces
 * PC_SAVE=none before the backup chip is asked, so the whole image stays
 * in RAM and is seated from the server. A boot with no server still uses
 * the named (or default) .sav, and only LOCAL blocks are meant to land
 * in it.
 *
 * The block ids below mirror the engine's enum SaveTableEntryID exactly
 * (include/constants/savedata/save_table.h). MMO_SAVE_ENTRY_MAX is the oracle:
 * it must equal the engine's SAVE_TABLE_ENTRY_MAX (38). A caller in the fused
 * binary that bridges to a real SaveTableEntryID should assert, with the engine
 * header in scope, that the two enums still agree. */

/* Ownership class of a save block. */
typedef enum {
    MMO_SAVE_LOCAL = 0, /* settings/device: read and persisted locally */
    MMO_SAVE_SERVER,    /* game state: seated from the server, never persisted */
    MMO_SAVE_SERVICE,   /* inherently-networked: an out-of-band service, block inert */
} mmo_save_class;

/* Mirror of the engine's enum SaveTableEntryID (order and count pinned to
 * include/constants/savedata/save_table.h). Do not renumber independently. */
enum {
    MMO_SAVE_ENTRY_SYSTEM = 0,
    MMO_SAVE_ENTRY_PLAYER,
    MMO_SAVE_ENTRY_PARTY,
    MMO_SAVE_ENTRY_BAG,
    MMO_SAVE_ENTRY_VARS_FLAGS,
    MMO_SAVE_ENTRY_POKETCH,
    MMO_SAVE_ENTRY_FIELD_PLAYER_STATE,
    MMO_SAVE_ENTRY_POKEDEX,
    MMO_SAVE_ENTRY_DAYCARE,
    MMO_SAVE_ENTRY_PAL_PAD,
    MMO_SAVE_ENTRY_MISC,
    MMO_SAVE_ENTRY_FIELD_OVERWORLD_STATE,
    MMO_SAVE_ENTRY_UNDERGROUND,
    MMO_SAVE_ENTRY_REGULATION_BATTLES,
    MMO_SAVE_ENTRY_IMAGE_CLIPS,
    MMO_SAVE_ENTRY_MAILBOX,
    MMO_SAVE_ENTRY_POFFINS,
    MMO_SAVE_ENTRY_RECORD_MIXED_RNG,
    MMO_SAVE_ENTRY_JOURNAL,
    MMO_SAVE_ENTRY_TRAINER_CASE,
    MMO_SAVE_ENTRY_GAME_RECORDS,
    MMO_SAVE_ENTRY_SEAL_CASE,
    MMO_SAVE_ENTRY_CHATOT,
    MMO_SAVE_ENTRY_FRONTIER,
    MMO_SAVE_ENTRY_RIBBONS,
    MMO_SAVE_ENTRY_ENCOUNTERS,
    MMO_SAVE_ENTRY_GLOBAL_TRADE,
    MMO_SAVE_ENTRY_TV_BROADCAST,
    MMO_SAVE_ENTRY_RANKINGS,
    MMO_SAVE_ENTRY_WIFI_LIST,
    MMO_SAVE_ENTRY_WIFI_HISTORY,
    MMO_SAVE_ENTRY_MYSTERY_GIFT,
    MMO_SAVE_ENTRY_PAL_PARK_TRANSFER,
    MMO_SAVE_ENTRY_LINK_CONTEST_RECORDS,
    MMO_SAVE_ENTRY_UNLOCKED_EASY_CHAT_WORDS,
    MMO_SAVE_ENTRY_EMAIL,
    MMO_SAVE_ENTRY_WIFI_QUESTIONS,
    MMO_SAVE_ENTRY_PC_BOXES,

    MMO_SAVE_ENTRY_MAX
};

/* 1 if id is a real save-table entry (0 <= id < MMO_SAVE_ENTRY_MAX). */
int mmo_save_id_valid(int save_table_id);

/* The ownership class of a block. An out-of-range id is treated as
 * MMO_SAVE_SERVER — the fail-safe: an unknown block is never persisted locally
 * — and a warning is written to stderr rather than the call being trusted. */
mmo_save_class mmo_save_class_of(int save_table_id);

/* May a save of this block reach the local disk? True only for MMO_SAVE_LOCAL. */
int mmo_save_persist_locally(int save_table_id);

/* Is this block filled from server state (Phase 4 WorldState)? True for
 * MMO_SAVE_SERVER; false for local blocks (already real) and services (inert). */
int mmo_save_seat_from_server(int save_table_id);

/* Human-readable names, for logs and traps. */
const char *mmo_save_class_name(mmo_save_class c);
const char *mmo_save_entry_name(int save_table_id);

#endif /* PLATREVAMP_SAVE_POLICY_H */
