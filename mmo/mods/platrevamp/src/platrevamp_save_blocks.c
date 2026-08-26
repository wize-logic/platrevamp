/* platrevamp_save_blocks.c — the save blocks nobody was keeping.
 *
 * `mmo/src/save_policy.c` sorts every one of the engine's save blocks into
 * three classes, and it has said for a long time that the SERVER class is
 * "seated from the server and never persisted". For most blocks that is true:
 * the party, the bag, the flags and the tile each have their own wire op and
 * their own owner. For four of them it was a promise nothing kept. They were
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
#include "savedata.h"

#include "../../../include/client.h"

/* The blocks this file keeps. Order is the report's order and nothing depends
 * on it. Adding one here is the whole change: the wire, the store and the seat
 * are all keyed by the engine's own SaveTableEntryID. */
static const int kBlocks[] = {
    SAVE_TABLE_ENTRY_IMAGE_CLIPS,
    SAVE_TABLE_ENTRY_POFFINS,
    SAVE_TABLE_ENTRY_SEAL_CASE,
    SAVE_TABLE_ENTRY_LINK_CONTEST_RECORDS,
};

#define BLOCK_COUNT ((int)(sizeof kBlocks / sizeof kBlocks[0]))

/* One frame may carry every block this file keeps; the wire's own cap is what
 * would stop it, so say here that it does not. */
typedef char platrevamp_save_blocks_fit[
    (BLOCK_COUNT <= MMO_SAVE_BLOCK_MAX) ? 1 : -1];

static u8 s_shadow[BLOCK_COUNT][MMO_SAVE_BLOCK_BYTES];
static int s_len[BLOCK_COUNT];   /* this build's size for the block, once known */
static int s_wide[BLOCK_COUNT];  /* the block is past the wire's width; skipped */
static int s_watching;
static unsigned s_applied;       /* the seat generation already written */
static int s_reported;

void platrevamp_save_blocks_reset(void)
{
    memset(s_shadow, 0, sizeof s_shadow);
    memset(s_len, 0, sizeof s_len);
    memset(s_wide, 0, sizeof s_wide);
    s_watching = 0;
    s_applied = 0;
    s_reported = 0;
}

/* This build's size for a block, and the pointer to it. Returns NULL for a
 * block the save has no room for or one wider than the wire carries — the
 * second is said once and then remembered, because it would otherwise be said
 * on every frame for the whole session. */
static u8 *block_at(SaveData *save, int i, int *out_len)
{
    void *at;
    int len;

    if (s_wide[i])
        return NULL;
    len = SaveTableEntry_BodySize(kBlocks[i]);
    if (len <= 0)
        return NULL;
    if (len > MMO_SAVE_BLOCK_BYTES) {
        printf("platrevamp: save block %d is %d bytes, past the wire's %d —"
               " not kept\n", kBlocks[i], len, MMO_SAVE_BLOCK_BYTES);
        s_wide[i] = 1;
        return NULL;
    }
    at = SaveData_SaveTable(save, kBlocks[i]);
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
    int i, k;

    for (i = 0; i < BLOCK_COUNT; i++) {
        int len = 0;
        u8 *at = block_at(save, i, &len);

        if (at == NULL)
            continue;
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
            seated++;
            break;
        }
        memcpy(s_shadow[i], at, (size_t)len);
    }

    if (st->blocks_dropped)
        printf("platrevamp: %d seated save block(s) past this client's caps were"
               " dropped\n", st->blocks_dropped);
    if (seated || st->block_count)
        printf("platrevamp: %d save block(s) seated of %d sent\n",
               seated, st->block_count);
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
        if (memcmp(at, s_shadow[i], (size_t)len) == 0)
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
        const u8 *at = SaveData_SaveTable(fs->saveData, kBlocks[i]);

        if (at == NULL || len <= 0)
            continue;
        memcpy(s_shadow[i], at, (size_t)len);
        s_reported++;
        printf("platrevamp: save block %d reported (%d bytes, %d this session)\n",
               kBlocks[i], len, s_reported);
    }
    s_queued_n = 0;
}
