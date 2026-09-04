/* platrevamp_save_blocks.c — the save blocks nobody was keeping.
 *
 * `mmo/src/save_policy.c` sorts every one of the engine's save blocks into
 * three classes, and it has said for a long time that the SERVER class is
 * "seated from the server and never persisted". For most blocks that is true:
 * the party, the bag, the flags and the tile each have their own wire op and
 * their own owner. For five of them it was a promise nothing kept. They were
 * never seated, never reported and never written to disk, so what the game
 * wrote into them lived for exactly one session:
 *
 *   IMAGE_CLIPS           the fashion case — every accessory and backdrop the
 *                         player owns, which is what the visual round of a
 *                         contest dresses a Pokemon in — plus the five winner
 *                         portraits the Contest Hall gallery draws
 *   POFFINS               a hundred cooked poffins, and the only thing in this
 *                         game that raises a contest condition
 *   SEAL_CASE             ball capsules and their seals, which play when a
 *                         contestant is sent out
 *   LINK_CONTEST_RECORDS  the link contest placement board
 *   OPTIONS               the in-game Settings screen -- text speed, sound
 *                         mode, battle scene and style, the frame. Part of the
 *                         PLAYER block rather than one of its own, so it
 *                         crosses under an id of this client's; see below
 *   TRAINER_ID            the trainer id and the secret id, likewise part of
 *                         PLAYER. Was written from the character's entity id,
 *                         whose low sixteen bits are the server's kind tag, so
 *                         every card on the server read IDNo 36864
 *   POKEDEX               every species seen and caught, which is what makes a
 *                         catch the FIRST one. Minted empty at every join, so
 *                         every Pokemon a player ever caught was new to the
 *                         dex, every time, and the entry screen opened again
 *                         for a species they had had for weeks. The server has
 *                         held the same facts all along (`Pokedex.kt` keeps
 *                         them as story flags, and marks a catch on the grant
 *                         this client already reports) — it just had nowhere
 *                         to put them back. This is that place: the engine's
 *                         own block, whole, which also carries the two things
 *                         the flags do not — the forms and languages a dex
 *                         entry lists, and whether the dex has been obtained
 *                         at all.
 *
 * WHY THEY GO WHOLE, AND AS OPAQUE BYTES. Each is a struct the engine defines
 * and this client has no reason to understand: a fashion case is a bitfield of
 * what is owned, a poffin case is a hundred eight-byte rows. There is nothing
 * for the two ends to negotiate about them and no per-field op worth inventing,
 * so a block crosses as its own bytes and the server records them as a blob.
 * The one thing this side insists on is that a seated block is exactly the size
 * this build's engine says the block is — a shorter or longer one is a record
 * from a different build, and writing half a struct over a live save is worse
 * than refusing it.
 *
 * WHY A SHADOW DIFF, AND WHY ON THIS OP. Same two answers platrevamp_script.c
 * gives for VarsFlags. The engine hands out raw pointers into these blocks and
 * writes them from screens all over the game (the dress-up app, the poffin
 * case, the capsule editor, `Contest_EndContest`), so there is no funnel to
 * hook; comparing against a shadow catches every writer and needs no engine
 * patch at all. And they ride ScriptState (0xCB) because they are the same
 * shape of traffic as that op already carries — an absolute seat on join, a
 * report of what changed after — for the same reason: the client runs the scene
 * that writes them, so the client is the writer and the server is the record.
 *
 * WHAT IS DELIBERATELY LEFT OUT. GAME_RECORDS is also unseated and also holds
 * contest counters, but it holds live ones too (steps taken, saves made), so a
 * diff over it would be a packet every few seconds for numbers only a record
 * book reads. It stays where it is until something wants it.
 */

#include <stdio.h>
#include <string.h>

#include "constants/savedata/save_table.h"

#include "field/field_system.h"
#include "field_system.h"
#include "game_options.h"
#include "sound.h"
#include "trainer_info.h"
#include "save_player.h"
#include "savedata.h"

#include "../../../include/client.h"

/* platrevamp_poketch.c: whether the device is switched on is the story's answer,
 * and it has to be asked again after this file writes the Poketch block. */
extern void platrevamp_poketch_seat(SaveData *save, const platrevamp_script_state *st);

/* The in-game Settings screen: text speed, sound mode, battle scene, battle
 * style and the frame. Not a save table entry of its own -- the engine keeps
 * the four of them as a two-byte bitfield at the front of the PLAYER block,
 * beside the trainer's name, id, money and clock. Those neighbours are the
 * server's and are seated from the character record every join, so the whole
 * block cannot ride this list: the seat and the record would each be writing
 * the other's fields, and a money change or a ticking clock would report the
 * options with it every few seconds.
 *
 * So the options cross as a block of their own under an id no save table
 * entry will ever have. The server stores what arrives against the id it
 * arrives under and reads nothing inside it, so an id it does not know is an
 * id it does not need to know; the assert below is what keeps that true if
 * the engine's table ever grows this far.
 *
 * The button mode is in these two bytes and is deliberately not what decides
 * anything: it moved out to the launcher, and platrevamp_input.c answers
 * Options_ButtonMode from there rather than from the save. Seating the bits
 * is therefore harmless and keeps the block whole. */
#define PLATREVAMP_SAVE_BLOCK_OPTIONS 0xC0

/* The trainer id, which is the visible IDNo in its low half and the secret id
 * in its high half. Also part of PLAYER, and here for the same reason as the
 * options -- but with one thing of its own.
 *
 * It used to be written from the character's entity id, and the server puts a
 * kind tag in the low sixteen bits of that, so every player on the server read
 * 36864 off their trainer card: 0x9000, the tag saying "this is a character".
 * The id is not the server's to hand out anyway. `GameStartNewSave` already
 * rolls a real one out of the engine's RNG, the way a cartridge does at the
 * start of a game -- the only thing missing was somewhere to keep it, so it
 * was rolled fresh on every join and the card reported a different number
 * every time it was not reporting the tag.
 *
 * This is that place. And because the engine's default here is a fresh roll
 * rather than a fixed struct, it is the one block reported even when the
 * server sent nothing for it: leaving it unreported is what would make the
 * next join roll again. */
#define PLATREVAMP_SAVE_BLOCK_TRAINER_ID 0xC1

typedef char platrevamp_save_blocks_own_ids[
    (PLATREVAMP_SAVE_BLOCK_OPTIONS >= SAVE_TABLE_ENTRY_MAX &&
     PLATREVAMP_SAVE_BLOCK_TRAINER_ID >= SAVE_TABLE_ENTRY_MAX) ? 1 : -1];

/* NOT a save block, and it rides here because the wire has no op left of its
 * own: the world's date and time, stated by the server on every join. It is
 * nobody's saved state -- it is not kept, not reported back and not listed
 * below -- but the seat is already the one absolute s2c statement a joining
 * client gets, and this is the same kind of thing said at the same moment.
 * platrevamp_worldclock.c keeps it; mmo/DIVERGENCE.md registers it. */
#define PLATREVAMP_SAVE_BLOCK_WORLD_CLOCK 0xC2

/* Whether a block's engine default is a fresh roll rather than a fixed
 * struct, and so has to reach the server on the first join that has one. */
static int block_is_minted(int id)
{
    return id == PLATREVAMP_SAVE_BLOCK_TRAINER_ID;
}

/* The blocks this file keeps. Order is the report's order and nothing depends
 * on it. Adding one here is the whole change: the wire, the store and the seat
 * are all keyed by the engine's own SaveTableEntryID. */
static const int kBlocks[] = {
    SAVE_TABLE_ENTRY_IMAGE_CLIPS,
    SAVE_TABLE_ENTRY_POFFINS,
    SAVE_TABLE_ENTRY_SEAL_CASE,
    SAVE_TABLE_ENTRY_LINK_CONTEST_RECORDS,
    SAVE_TABLE_ENTRY_POKEDEX,
    /* The Poketch, which is a settings struct with a registry of which apps
     * the player has been given. Nothing else records that: the story flag
     * behind the device says the president handed it over, and there is no
     * flag at all behind a gift app -- Route 207's Dowsing Machine, the
     * Solaceon daycare's checker and the Poketch Co terminals all call
     * RegisterPoketchApp, which writes here and nowhere else. Without this
     * every one of them was re-offered on the next join. */
    SAVE_TABLE_ENTRY_POKETCH,
    PLATREVAMP_SAVE_BLOCK_OPTIONS,
    PLATREVAMP_SAVE_BLOCK_TRAINER_ID,
};

#define BLOCK_COUNT ((int)(sizeof kBlocks / sizeof kBlocks[0]))

/* One frame may carry every block this file keeps; the wire's own cap is what
 * would stop it, so say here that it does not. */
typedef char platrevamp_save_blocks_fit[
    (BLOCK_COUNT <= MMO_SAVE_BLOCK_MAX) ? 1 : -1];

static u8 s_shadow[BLOCK_COUNT][MMO_SAVE_BLOCK_BYTES];
static int s_len[BLOCK_COUNT];   /* this build's size for the block, once known */
static int s_wide[BLOCK_COUNT];  /* the block is past the wire's width; skipped */
static int s_owed[BLOCK_COUNT];  /* minted here; the server has yet to hear it */
static int s_watching;
static unsigned s_applied;       /* the seat generation already written */
static int s_reported;

void platrevamp_save_blocks_reset(void)
{
    memset(s_shadow, 0, sizeof s_shadow);
    memset(s_len, 0, sizeof s_len);
    memset(s_wide, 0, sizeof s_wide);
    memset(s_owed, 0, sizeof s_owed);
    s_watching = 0;
    s_applied = 0;
    s_reported = 0;
}

/* Where one block lives in this save, and how wide this build makes it. Every
 * id on the list but one is a save table entry answered by the engine's own
 * table; the options are the part of PLAYER this client keeps, and the engine
 * hands those out by themselves. */
static u8 *block_body(SaveData *save, int id, int *out_len)
{
    int len;
    u8 *at;

    if (id == PLATREVAMP_SAVE_BLOCK_OPTIONS) {
        len = (int)sizeof(Options);
        at = (u8 *)SaveData_GetOptions(save);
    } else if (id == PLATREVAMP_SAVE_BLOCK_TRAINER_ID) {
        TrainerInfo *info = SaveData_GetTrainerInfo(save);

        len = (int)sizeof(u32);
        at = (info != NULL) ? (u8 *)&info->id : NULL;
    } else {
        len = SaveTableEntry_BodySize(id);
        at = SaveData_SaveTable(save, id);
    }
    if (out_len != NULL)
        *out_len = len;
    return at;
}

/* This build's size for a block, and the pointer to it. Returns NULL for a
 * block the save has no room for or one wider than the wire carries — the
 * second is said once and then remembered, because it would otherwise be said
 * on every frame for the whole session. */
static u8 *block_at(SaveData *save, int i, int *out_len)
{
    void *at;
    int len = 0;

    if (s_wide[i])
        return NULL;
    at = block_body(save, kBlocks[i], &len);
    if (len <= 0)
        return NULL;
    if (len > MMO_SAVE_BLOCK_BYTES) {
        printf("platrevamp: save block %d is %d bytes, past the wire's %d —"
               " not kept\n", kBlocks[i], len, MMO_SAVE_BLOCK_BYTES);
        s_wide[i] = 1;
        return NULL;
    }
    if (at == NULL)
        return NULL;
    s_len[i] = len;
    if (out_len != NULL)
        *out_len = len;
    return at;
}

/* Write the server's seat into the blocks, then take the shadow to be what
 * stands afterwards — including for a block the server did not send, whose
 * engine defaults are then the baseline and are reported the first time the
 * player changes one. */
static void seat_apply(SaveData *save, const platrevamp_script_state *st)
{
    int seated = 0;
    int options_seated = 0;
    int i, k;

    /* The world's clock first: it is not one of the blocks below and the
     * engine's RTC cache refreshes within ten frames of it landing, which is
     * before the map this seat arrives ahead of is ever lit. */
    for (k = 0; k < st->block_count; k++) {
        if (st->block[k].id == PLATREVAMP_SAVE_BLOCK_WORLD_CLOCK) {
            extern void platrevamp_world_clock_seat(const u8 *b, int len);

            platrevamp_world_clock_seat(st->block[k].data, st->block[k].len);
            break;
        }
    }

    for (i = 0; i < BLOCK_COUNT; i++) {
        int len = 0;
        u8 *at = block_at(save, i, &len);

        if (at == NULL)
            continue;
        s_owed[i] = block_is_minted(kBlocks[i]);
        for (k = 0; k < st->block_count; k++) {
            if (st->block[k].id != kBlocks[i])
                continue;
            /* A block the server holds at a different width is a record from
             * another build. Half a struct written over a live save is worse
             * than none, so it is refused and named. */
            if (st->block[k].len != len) {
                printf("platrevamp: save block %d seated at %d bytes, this build"
                       " holds %d — refused\n",
                       kBlocks[i], st->block[k].len, len);
                break;
            }
            memcpy(at, st->block[k].data, (size_t)len);
            s_owed[i] = 0;
            if (kBlocks[i] == PLATREVAMP_SAVE_BLOCK_OPTIONS)
                options_seated = 1;
            seated++;
            break;
        }
        memcpy(s_shadow[i], at, (size_t)len);
    }

    /* The one setting in the options block that is not re-read where it is
     * used. Everything else in there is asked for at the moment it matters --
     * a text speed per printed line, a frame per drawn window, a battle scene
     * when a battle starts -- but the sound mode was handed to the mixer at
     * boot (`SoundSystem_Init`) and nothing asks again, so a seated stereo
     * would have stayed mono for the whole session. Retail's own settings
     * screen does exactly this call when the player changes it. */
    if (options_seated)
        Sound_SetPlaybackMode(Options_SoundMode(SaveData_GetOptions(save)));

    /* The device is the story's, not the block's. A character who has been
     * handed the Poketch but whose stored block predates the gift would
     * otherwise have it switched off again a frame into the field, by a
     * block written before the president said a word. Enabling is
     * idempotent and never turns one off, so a block that already says on
     * stays on and this only closes the gap. platrevamp_poketch.c. */
    platrevamp_poketch_seat(save, st);

    if (st->blocks_dropped)
        printf("platrevamp: %d seated save block(s) past this client's caps were"
               " dropped\n", st->blocks_dropped);
    /* The world clock rode the same list and is not one of these, so it is
     * not counted as a block that failed to seat. */
    for (k = 0, i = st->block_count; k < st->block_count; k++) {
        if (st->block[k].id == PLATREVAMP_SAVE_BLOCK_WORLD_CLOCK)
            i--;
    }
    if (seated || i)
        printf("platrevamp: %d save block(s) seated of %d sent\n", seated, i);
    s_applied = st->seq;
    s_watching = 1;
}

/* Which blocks the last collect queued, so a send that succeeded can advance
 * exactly those shadows and one that failed can advance none. */
static int s_queued[BLOCK_COUNT];
static int s_queued_n;

/* One report pass. Called from platrevamp_script.c's own tick, on the same
 * countdown and for the same reason: this is the other half of what that op
 * carries, and a second clock over the same packet would only mean two packets
 * where one does.
 *
 * The entries point at the live save blocks, not at the shadow, and the shadow
 * is not moved here — `platrevamp_save_blocks_commit` does that once the frame has
 * actually gone. A shadow advanced by a send that then failed is a change this
 * client would never notice again. Returns the number of blocks queued. */
int platrevamp_save_blocks_collect(void *fieldSystemVoid, platrevamp_client *c,
                                mmo_save_block *out, int cap)
{
    FieldSystem *fs = fieldSystemVoid;
    const platrevamp_script_state *st;
    SaveData *save;
    int n = 0;
    int i;

    s_queued_n = 0;
    if (c == NULL || fs == NULL || fs->saveData == NULL || out == NULL)
        return 0;
    save = fs->saveData;

    /* The seat shares the script state's generation, because it arrives in the
     * same packet: one frame cannot have seated one half and not the other. */
    st = platrevamp_client_script_state(c);
    if (st != NULL && st->seated && st->seq != s_applied) {
        seat_apply(save, st);
        return 0;
    }
    if (!s_watching)
        return 0;

    for (i = 0; i < BLOCK_COUNT && n < cap; i++) {
        int len = 0;
        const u8 *at = block_at(save, i, &len);

        if (at == NULL)
            continue;
        if (!s_owed[i] && memcmp(at, s_shadow[i], (size_t)len) == 0)
            continue;
        out[n].id = kBlocks[i];
        out[n].len = len;
        out[n].data = at;
        s_queued[n] = i;
        n++;
    }
    s_queued_n = n;
    return n;
}

/* The frame went. Take the shadow to be what was sent, and say so once per
 * block so a report that should not have happened can be traced to a block
 * without a second build. */
void platrevamp_save_blocks_commit(void *fieldSystemVoid)
{
    FieldSystem *fs = fieldSystemVoid;
    int k;

    if (fs == NULL || fs->saveData == NULL)
        return;
    for (k = 0; k < s_queued_n; k++) {
        int i = s_queued[k];
        int len = s_len[i];
        const u8 *at = block_body(fs->saveData, kBlocks[i], NULL);

        if (at == NULL || len <= 0)
            continue;
        memcpy(s_shadow[i], at, (size_t)len);
        s_owed[i] = 0;
        s_reported++;
        printf("platrevamp: save block %d reported (%d bytes, %d this session)\n",
               kBlocks[i], len, s_reported);
    }
    s_queued_n = 0;
}
