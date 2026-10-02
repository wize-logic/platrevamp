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
 * WHAT IS DELIBERATELY LEFT OUT. RIBBONS: fourteen bytes saying which
 * description belongs to each of the seven event ribbons. Two things in this
 * engine write it and this client can reach neither -- the mystery gift script
 * command, and the wireless callback that merges another cartridge's copy into
 * ours -- so a wire for it would carry the minted zeros and nothing else.
 *
 * MISC used to be on that list, carved down to the berry patches under an id
 * of this client's, because `rivalName` was written from a compiled-in name on
 * every trainer seat and a whole MISC would have put a stored name back over a
 * changed default. The name is the world's now rather than the build's: the
 * default is written only into a block that has none (platrevamp_boot.c), so the
 * block can cross whole and the patches come with it. What else it carries is
 * `persistedMapFeatures`, which is a gym puzzle's scratch and is cleared by
 * every warp before anything reads it, the favourite Pokemon, the union room
 * greeting, and the keys to a second storage area this build has no card for --
 * read during the card load, long before any seat lands, and all of them
 * `EXTRA_SAVE_TABLE_ENTRY_NONE` in a save this client wrote.
 */

#include <stdio.h>
#include <string.h>

#include "constants/savedata/save_table.h"

#include "field/field_system.h"

#include "constants/forms.h"

#include "field_system.h"
#include "game_options.h"
#include "pokedex.h"
#include "sound.h"
#include "trainer_info.h"
#include "save_player.h"
#include "savedata.h"

#include "../../../include/client.h"
#include "../../../include/species_port.h"

/* platrevamp_pokedex.c: the dex bits for the species this game did not ship with,
 * which ride this file's Pokedex block appended to the engine's struct. */
extern int platrevamp_pokedex_side_bytes(void);
extern void platrevamp_pokedex_side_read(void *out);
extern void platrevamp_pokedex_side_write(const void *in);
extern void platrevamp_pokedex_side_clear(void);

/* platrevamp_poketch.c: whether the device is switched on is the story's answer,
 * and it has to be asked again after this file writes the Poketch block. */
extern void platrevamp_poketch_seat(SaveData *save, const platrevamp_script_state *st);

/* platrevamp_boot.c: the rival's name, when the block that just landed carries
 * none. MISC crosses whole, so the name a session ends with is the name the
 * next one starts with -- but a stored block written before this client had
 * anywhere to keep a name, or one imported from a save that never ran the
 * opening, seats an empty one over the default the field had already written.
 * Asked again here so the last word on the block is a name either way. */
extern void platrevamp_rival_name_default(SaveData *save);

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
 * platrevamp_worldclock.c keeps it; mmo/docs/DIVERGENCE.md registers it. */
#define PLATREVAMP_SAVE_BLOCK_WORLD_CLOCK 0xC2

/* Whether what this client starts a block at is something the server cannot
 * work out for itself, and so has to reach it on the first join that has one
 * rather than waiting for a change.
 *
 * TRAINER_ID because the engine's default there is a fresh roll: leaving it
 * unreported is what makes the next join roll again. MISC because the rival's
 * name in it is written here from a name compiled into the build, and a diff
 * never sees it -- the field writes it before the seat takes its shadow, so
 * the two already agree and the block sits still. Without this the server
 * holds no MISC, the block seats empty on every join, and the default that is
 * meant to fill an empty block fills every block for ever. */
static int block_is_minted(int id)
{
    return id == PLATREVAMP_SAVE_BLOCK_TRAINER_ID || id == SAVE_TABLE_ENTRY_MISC;
}

/* A report pass comes round every REPORT_INTERVAL frames, half a second, and
 * for most of these blocks that is the right clock: they change because the
 * player did something, and the change should reach the server while the thing
 * that caused it is still on the screen.
 *
 * Three of them are not like that, because the engine writes them while the
 * player is only walking. GAME_RECORDS counts every step taken, ENCOUNTERS
 * counts a repel down by one per tile, and DAYCARE runs a step counter of its
 * own whether or not anything is boarding -- so on the ordinary clock each is
 * a packet twice a second for as long as the session lasts, and each one costs
 * the server a read of the character's blocks and a write of the blob. So a
 * block may name a hold: how many further passes it sits out after one of its
 * own reports has gone. Its shadow is not advanced while it holds, so nothing
 * is dropped -- the whole diff goes out when the hold runs down -- and what
 * the hold costs is that a client which loses its connection loses up to that
 * many passes of walking.
 *
 * A hold never delays the first report after a quiet spell: the count only
 * starts when a report goes out, so a block sitting still since its last one
 * still reports on the very next pass. */
#define HOLD_NONE  0
#define HOLD_STEPS 30 /* ~15 s: a block a single footstep writes */

typedef struct {
    int id;
    int hold;
} kept_block;

/* The blocks this file keeps. Order is the report's order and nothing depends
 * on it. Adding one here is the whole change: the wire, the store and the seat
 * are all keyed by the engine's own SaveTableEntryID. */
static const kept_block kBlocks[] = {
    { SAVE_TABLE_ENTRY_IMAGE_CLIPS, HOLD_NONE },
    { SAVE_TABLE_ENTRY_POFFINS, HOLD_NONE },
    { SAVE_TABLE_ENTRY_SEAL_CASE, HOLD_NONE },
    { SAVE_TABLE_ENTRY_LINK_CONTEST_RECORDS, HOLD_NONE },
    { SAVE_TABLE_ENTRY_POKEDEX, HOLD_NONE },
    /* The Poketch, which is a settings struct with a registry of which apps
     * the player has been given. Nothing else records that: the story flag
     * behind the device says the president handed it over, and there is no
     * flag at all behind a gift app -- Route 207's Dowsing Machine, the
     * Solaceon daycare's checker and the Poketch Co terminals all call
     * RegisterPoketchApp, which writes here and nowhere else. Without this
     * every one of them was re-offered on the next join. */
    { SAVE_TABLE_ENTRY_POKETCH, HOLD_NONE },
    /* The day care, which is the block the boarders themselves live in: the
     * copy of each one the building took in, the steps it has walked them for
     * and the bill so far. Who owns a boarder is the server's (they stand in
     * its own day care container, and platrevamp_pc.c reports a deposit as the
     * move it is); this is the working copy behind that, and without it a
     * rejoin handed the day care back empty while the server still had two
     * monsters boarding in it. */
    { SAVE_TABLE_ENTRY_DAYCARE, HOLD_STEPS },
    /* Everything the world puts in a player's way that is not a wild table:
     * the two roamers and where each of them is standing, the honey trees and
     * how long each has left to shake, the day's Great Marsh and swarm rolls,
     * the trophy garden pair, the Poke Radar chain, and the repel still
     * counting down. Minted fresh every join, so a roamer the player had
     * chased across Sinnoh was somewhere else the moment they came back, and
     * a tree slathered before a break was never slathered at all. */
    { SAVE_TABLE_ENTRY_ENCOUNTERS, HOLD_STEPS },
    /* The adventure journal: ten dated pages of where the player went and
     * what they did there. The engine hands the field a pointer straight into
     * this block and writes through it all session, and the block was minted
     * fresh at every join, so nothing a session wrote survived it. Only
     * written once the story says the journal has been handed over -- until
     * then the engine hands out no page at all -- and only by the things it
     * records, which are events and not steps. */
    { SAVE_TABLE_ENTRY_JOURNAL, HOLD_NONE },
    /* The record book, and the one thing on this list a player reads without
     * opening it: the trainer card takes its score from here, and the counts
     * behind the villa's furniture and the ranking boards are the same rows.
     * Left out until now because a step writes it; the hold above is what
     * makes that affordable rather than what makes it wrong. */
    { SAVE_TABLE_ENTRY_GAME_RECORDS, HOLD_STEPS },
    /* The Battle Frontier: the current and best streak at each of the five
     * buildings, in both modes, with the print and symbol they earned. The
     * whole point of a frontier run is the streak, and starting from zero on
     * every join is the same as never having played one. */
    { SAVE_TABLE_ENTRY_FRONTIER, HOLD_NONE },
    /* The Underground, which is one block for everything earned down there:
     * the spheres and their sizes, the treasure, the goods in the bag and in
     * the storage PC, the traps the player owns and the ones already set on
     * the floor, the secret base with its furniture and boulders, where each
     * buried thing is, and the counters the records screen reads. None of it
     * was kept, so a wall dug out was dug out for nothing and the trap menu
     * could only ever be empty. Its own step counter runs once per tile walked
     * below ground (comm_player_manager.c), which is what the hold is for. */
    { SAVE_TABLE_ENTRY_UNDERGROUND, HOLD_STEPS },
    /* Everything the engine files under MISC. The hundred and twenty-eight
     * berry patches are the part of it a player watches -- what is planted in
     * each, how far it has grown, how damp the soil is and how good the crop
     * will be -- and a patch is only touched by planting, watering, picking or
     * a minute of growth passing, so this changes at a rate a player could
     * count and wants no hold. Riding with them are the rival's name, the
     * favourite Pokemon, the union room greeting and a gym puzzle's scratch;
     * the head of this file says why they cross together rather than carved
     * apart. */
    { SAVE_TABLE_ENTRY_MISC, HOLD_NONE },
    { PLATREVAMP_SAVE_BLOCK_OPTIONS, HOLD_NONE },
    { PLATREVAMP_SAVE_BLOCK_TRAINER_ID, HOLD_NONE },
};

#define BLOCK_COUNT ((int)(sizeof kBlocks / sizeof kBlocks[0]))

/* One frame may carry every block this file keeps AND the world clock, which
 * is not a block but rides the seat as one (game.h, MMO_SAVE_BLOCK_MAX), so the
 * room asked for here is one more than the count. Checked against the count
 * alone, the next block added compiled and dropped the clock from every seat
 * again, which is the bug 8b54c57d fixed. */
typedef char platrevamp_save_blocks_fit[
    (BLOCK_COUNT + 1 <= MMO_SAVE_BLOCK_MAX) ? 1 : -1];

static u8 s_shadow[BLOCK_COUNT][MMO_SAVE_BLOCK_BYTES];
static int s_len[BLOCK_COUNT];   /* this build's size for the block, once known */
static int s_wide[BLOCK_COUNT];  /* the block is past the wire's width; skipped */
static int s_owed[BLOCK_COUNT];  /* minted here; the server has yet to hear it */
static int s_hold[BLOCK_COUNT];  /* passes still to sit out after a report */
static int s_watching;
static unsigned s_applied;       /* the seat generation already written */
static int s_reported;

/* Whether the day care may find an egg. It may not, in a session.
 *
 * An egg is a monster made out of nothing, and every other monster this client
 * holds got here by the server agreeing to it: a capture and a scripted gift
 * are both reported and granted a row, and the party seat then hands the party
 * back as the server holds it. An egg has neither half. Nothing on the wire
 * says a record has BECOME an egg, so one conceived here would be wiped by the
 * next seat, and reporting it as an ordinary grant would put a hatched monster
 * in the player's hands where the egg was.
 *
 * The other direction is answered: an egg the server gave is seated with its
 * bit and its remaining cycles, the engine hatches it, and the outcome report
 * says so (platrevamp_encounter.c). It is making one that is still nobody's to do
 * here.
 *
 * So the pair board, and grow, and the bill runs, and the day care never finds
 * an egg -- said once and by name rather than left as a thing that mysteriously
 * does not happen. Without a session this is the vanilla port and the engine's
 * own roll stands.
 *
 * Called from the engine's Daycare_Update (patches/src/overlay005/daycare.c). */
int platrevamp_daycare_may_conceive(void)
{
    extern int platrevamp_session_configured(void);
    static int said;

    if (!platrevamp_session_configured())
        return 1;
    if (!said) {
        printf("platrevamp: the day care will not find an egg -- the wire has no"
               " way to say a monster has become one\n");
        said = 1;
    }
    return 0;
}

void platrevamp_save_blocks_reset(void)
{
    memset(s_shadow, 0, sizeof s_shadow);
    memset(s_len, 0, sizeof s_len);
    memset(s_wide, 0, sizeof s_wide);
    memset(s_owed, 0, sizeof s_owed);
    memset(s_hold, 0, sizeof s_hold);
    s_watching = 0;
    s_applied = 0;
    s_reported = 0;
}

/* ------------------------------------------------- the dex rides in two parts
 *
 * The Pokedex crosses as the engine's struct followed by the bits for the
 * species this game did not ship with (platrevamp_pokedex.c, which says at length
 * why they cannot be IN the struct: it is a save table entry, every block after
 * it in the save moves if it changes width, and the offline front door reads a
 * player's own Platinum save through those offsets).
 *
 * They ride as ONE block rather than two because they are one fact. Two blocks
 * could be seated a frame apart, and a dex that had recorded a catch in one
 * half and not the other is a dex nobody can reason about. The server stores a
 * blob and never had an opinion about its width.
 *
 * The staging buffer is what the rest of this file sees as "the block": it is
 * refreshed from the live dex every time the block is asked for, and written
 * back into it after a seat. */
#define DEX_STAGE_MAX 1024
static u8 s_dex_stage[DEX_STAGE_MAX];

/* The staging buffer is big enough for both halves, or this does not compile. */
typedef char platrevamp_dex_stage_fits[
    ((int)sizeof(Pokedex) + 4 * ((MMO_PORTED_SNIVY_ENGINE_ID - MMO_PORTED_EGG_ID + 8) / 8)
     <= DEX_STAGE_MAX) ? 1 : -1];

/* A block this build reads at a width the server does not hold it at. The dex
 * is the only one: a record written before the ported bits rode along is the
 * engine's struct on its own, and every id it can hold is one this build holds
 * too, so it is carried across with the ported half left clear rather than
 * refused. Refusing it would have re-minted an empty dex over the one every
 * existing player already had. */
static int block_upgrade(SaveData *save, int id, const u8 *from, int from_len,
                         int to_len)
{
    int body;

    if (id != SAVE_TABLE_ENTRY_POKEDEX)
        return 0;
    body = SaveTableEntry_BodySize(id);
    if (from_len != body || to_len != body + platrevamp_pokedex_side_bytes())
        return 0;

    memcpy(SaveData_SaveTable(save, id), from, (size_t)body);
    platrevamp_pokedex_side_clear();
    printf("platrevamp: the Pokedex the server holds is the engine's struct alone"
           " (%d bytes); carried across, the ported half starts empty\n",
           from_len);
    return 1;
}

/* A seat wrote the staging buffer; put it where it lives. */
static void block_pushback(SaveData *save, int id, const u8 *from, int len)
{
    int body;

    if (id != SAVE_TABLE_ENTRY_POKEDEX)
        return;
    body = SaveTableEntry_BodySize(id);
    if (len != body + platrevamp_pokedex_side_bytes())
        return;
    memcpy(SaveData_SaveTable(save, id), from, (size_t)body);
    platrevamp_pokedex_side_write(from + body);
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
    } else if (id == SAVE_TABLE_ENTRY_POKEDEX) {
        /* Both halves, staged together. Refreshed on every ask rather than
         * cached, because the engine writes the struct from screens all over
         * the game and this file has no funnel to hook. */
        int body = SaveTableEntry_BodySize(id);
        u8 *dex = SaveData_SaveTable(save, id);

        len = body + platrevamp_pokedex_side_bytes();
        if (dex == NULL || body <= 0 || len > DEX_STAGE_MAX) {
            at = NULL;
        } else {
            memcpy(s_dex_stage, dex, (size_t)body);
            platrevamp_pokedex_side_read(s_dex_stage + body);
            at = s_dex_stage;
        }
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
    at = block_body(save, kBlocks[i].id, &len);
    if (len <= 0)
        return NULL;
    if (len > MMO_SAVE_BLOCK_BYTES) {
        printf("platrevamp: save block %d is %d bytes, past the wire's %d —"
               " not kept\n", kBlocks[i].id, len, MMO_SAVE_BLOCK_BYTES);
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
        s_owed[i] = block_is_minted(kBlocks[i].id);
        for (k = 0; k < st->block_count; k++) {
            if (st->block[k].id != kBlocks[i].id)
                continue;
            /* A block the server holds at a different width is a record from
             * another build. Half a struct written over a live save is worse
             * than none, so it is refused and named. */
            if (st->block[k].len != len) {
                if (!block_upgrade(save, kBlocks[i].id, st->block[k].data,
                        st->block[k].len, len)) {
                    printf("platrevamp: save block %d seated at %d bytes, this"
                           " build holds %d, refused\n",
                           kBlocks[i].id, st->block[k].len, len);
                    break;
                }
                /* The block is where it lives now; re-read it so the shadow
                 * below is taken from what was actually written. */
                at = block_at(save, i, &len);
                if (at == NULL)
                    break;
                s_owed[i] = 0;
                seated++;
                break;
            }
            memcpy(at, st->block[k].data, (size_t)len);
            block_pushback(save, kBlocks[i].id, at, len);
            s_owed[i] = 0;
            if (kBlocks[i].id == PLATREVAMP_SAVE_BLOCK_OPTIONS)
                options_seated = 1;
            seated++;
            break;
        }
        memcpy(s_shadow[i], at, (size_t)len);
        s_hold[i] = 0;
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

    /* Likewise the rival, whose name is in the block this loop just wrote. */
    platrevamp_rival_name_default(save);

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

/* Every block this client keeps, whole, with no shadow and no hold.
 *
 * The report a save file crosses on wants all of them at once rather than what
 * has changed since the last frame, and it is reading a save nobody is playing,
 * so the diff machinery above has nothing to say about it. Same table, same
 * sizes, same refusal of a block wider than the wire: one list of blocks, not
 * two. The entries point into `save` and are valid for as long as it is.
 *
 * Returns how many were filled in. */
int platrevamp_save_blocks_all(SaveData *save, mmo_save_block *out, int cap)
{
    int n = 0;
    int i;

    if (save == NULL || out == NULL)
        return 0;
    for (i = 0; i < BLOCK_COUNT && n < cap; i++) {
        int len = 0;
        const u8 *at = block_at(save, i, &len);

        if (at == NULL)
            continue;
        out[n].id = kBlocks[i].id;
        out[n].len = len;
        out[n].data = at;
        n++;
    }
    return n;
}

/* Every hold, dropped.
 *
 * A hold is this client deciding not to report a block again for a few seconds
 * because a footstep writes it and another report is coming anyway. At the last
 * frame of a session none is coming, so the reasoning runs out: a wall dug out
 * or a berry watered in the fifteen seconds before the player leaves would go
 * with the process. Called on the way out and nowhere else -- while the session
 * runs, the hold is what keeps a walked tile off the wire thirty times a second.
 */
void platrevamp_save_blocks_release_holds(void)
{
    memset(s_hold, 0, sizeof s_hold);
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

    /* Every hold runs down on its own pass, not inside the loop below: that
     * one stops at the wire's cap, and a hold that stopped with it would be
     * held for longer the busier the report was. */
    for (i = 0; i < BLOCK_COUNT; i++) {
        if (s_hold[i] > 0)
            s_hold[i]--;
    }

    for (i = 0; i < BLOCK_COUNT && n < cap; i++) {
        int len = 0;
        const u8 *at;

        if (s_hold[i] > 0)
            continue;
        at = block_at(save, i, &len);
        if (at == NULL)
            continue;
        if (!s_owed[i] && memcmp(at, s_shadow[i], (size_t)len) == 0)
            continue;
        out[n].id = kBlocks[i].id;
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
        const u8 *at = block_body(fs->saveData, kBlocks[i].id, NULL);

        if (at == NULL || len <= 0)
            continue;
        memcpy(s_shadow[i], at, (size_t)len);
        s_owed[i] = 0;
        s_hold[i] = kBlocks[i].hold;
        s_reported++;
        printf("platrevamp: save block %d reported (%d bytes, %d this session)\n",
               kBlocks[i].id, len, s_reported);
    }
    s_queued_n = 0;
}
