/* platrevamp_script.c — the local script VM's state, and the server's record of it.
 *
 * The engine's own script VM runs the cutscenes now (SETTLED §57 reversed:
 * see DIVERGENCE.md, "who runs a cutscene"). That VM reads and writes the
 * game's `VarsFlags` save block for every gate a scene branches on — which
 * scene has played, which npc has moved, which item was taken — so the block
 * is the working copy and the server is the record of it.
 *
 * Two directions, one shape:
 *
 *   seat    s2c 0xCB arrives on join, before the map loads. Everything the
 *           server holds is written into `VarsFlags`, so the scene the engine
 *           builds is the one this character's progress earned.
 *   report  every frame after that, the block is compared against a shadow
 *           copy and whatever moved is sent as c2s 0xCB. Nothing waits on an
 *           answer: the write has already happened here.
 *
 * Why a shadow diff rather than a hook on `VarsFlags_SetFlag`. The engine
 * hands out raw pointers into this block — `VarsFlags_GetVarAddress`,
 * `FieldSystem_GetVarPointer`, `VarsFlags_GetFlagChunk` — and `ScrCmd_SetVar`
 * writes through one of them, so a funnel on the three named setters would
 * miss most var writes and every `memset` (map-local and daily clears are
 * both memsets). The block is 940 bytes; comparing it against a shadow catches
 * every writer, including ones added upstream after this file was written, and
 * needs no patch on an engine source at all.
 *
 * What this file does not carry. `VarsFlags` is the script VM's state, not the
 * whole save: badges live in `TrainerInfo`, money in `TrainerInfo`, the bag and
 * the party in their own blocks. Each of those already has its own wire op and
 * its own owner, and none of them is made local by this file.
 */

#include <stdio.h>
#include <string.h>

#include "field/field_system.h"
#include "field_overworld_state.h"
#include "savedata.h"
#include "save_player.h"
#include "struct_defs/player_data.h"
#include "trainer_info.h"
#include "vars_flags.h"

#include "../../../include/client.h"

/* The wire's id space must be the engine's. If a bump moves either constant
 * this stops compiling here rather than silently truncating a seat. */
typedef char platrevamp_script_flag_fit[
    (MMO_SCRIPT_FLAG_MAX == NUM_FLAGS) ? 1 : -1];
/* The badge rows and the respawn row sit in the same band (client.h). */
typedef char platrevamp_badge_rows_in_band[
    (MMO_SCRIPT_FLAG_BADGE_BASE >= PLATREVAMP_SYNTHETIC_FLAGS_START
     && MMO_SCRIPT_FLAG_BADGE_BASE + MMO_SCRIPT_BADGE_COUNT
        <= PORTED_TRAINER_DEFEATED_FLAGS_START
     && MMO_SCRIPT_VAR_RESPAWN >= PLATREVAMP_SYNTHETIC_FLAGS_START
     && MMO_SCRIPT_VAR_RESPAWN
        < PORTED_TRAINER_DEFEATED_FLAGS_START) ? 1 : -1];
typedef char platrevamp_script_var_fit[
    (MMO_SCRIPT_VAR_MAX == NUM_VARS) ? 1 : -1];
typedef char platrevamp_script_var_base_fit[
    (MMO_SCRIPT_VAR_BASE == VARS_START) ? 1 : -1];

/* And a synthetic id must stay in the band reserved for it. One that drifted
 * into the ported trainers' block would be diverted on the way in by
 * client.c's own id test, so the trainer it belongs to would never be seated
 * as beaten and the synthetic state would be set instead -- a swap nothing
 * would report. */
typedef char platrevamp_script_synthetic_fit[
    (MMO_SCRIPT_FLAG_RUNNING_SHOES >= PLATREVAMP_SYNTHETIC_FLAGS_START
     && MMO_SCRIPT_FLAG_RUNNING_SHOES
        < PORTED_TRAINER_DEFEATED_FLAGS_START) ? 1 : -1];

/* At most this many rows leave in one report. A report is not urgent — the
 * server is being told, not asked — and a burst that does not fit is carried
 * by leaving the shadow un-advanced for the rows that did not go, so the next
 * one finds them again. */
#define REPORT_FLAGS_MAX 192
#define REPORT_VARS_MAX  64

/* Frames between reports. Not every frame: the engine keeps live counters in
 * this block (the VS Seeker's charge and step count are two), so a per-frame
 * diff turns every step the player takes into a packet beside the step itself.
 * Half a second coalesces a whole scene's writes into one report and still
 * lands long before anything asks for them. A report is only ever a record. */
#define REPORT_INTERVAL 30

static u8 s_shadow_flags[NUM_FLAGS / 8];
static u16 s_shadow_vars[NUM_VARS];
static int s_watching;        /* the shadow is live and diffs are worth sending */
static unsigned s_applied;    /* the seat generation already written to the save */
static int s_reported;        /* rows sent this session, for the one-line summary */
static int s_countdown;       /* frames until the next diff */
/* Two things the engine keeps outside VarsFlags and this report carries as
 * synthetic rows (client.h): the badge bits in TrainerInfo, and the black-out
 * warp id in FieldOverworldState. Shadows, like the block's, seeded from the
 * seat so only what the play changes goes out. */
static unsigned s_shadow_badges;
static int s_shadow_respawn;

/* A flag the VM keeps but the server must not: MAP_LOCAL_FLAGS (1..64) is
 * scratch the engine memsets on every map change, and MAP_LOCAL_VARS
 * (VARS_START..+31) is the same for vars. Sending either would be a packet per
 * door for state that is dead by the time it lands. */
static int flag_is_map_local(int id)
{
    return id >= MAP_LOCAL_FLAGS_START && id <= MAP_LOCAL_FLAGS_END;
}

static int var_is_map_local(int id)
{
    return id >= MAP_LOCAL_VARS_START && id <= MAP_LOCAL_VARS_END;
}

/* Take the shadow to be the block as it stands, without reporting anything. */
static void shadow_sync(const VarsFlags *vf)
{
    memcpy(s_shadow_flags, vf->flags, sizeof s_shadow_flags);
    memcpy(s_shadow_vars, vf->vars, sizeof s_shadow_vars);
}

/* Take the shadow to be the rows that LEFT, once the packet is on the wire.
 *
 * The diff below cannot advance the shadow as it walks, because the send it
 * feeds can fail -- a report collected while the session is between maps finds
 * `ph != P_IN_GAME` and never reaches the socket. A shadow advanced on the way
 * past would then say the server had been told, and the write would never be
 * found again: a badge earned in the last frames of a map, or an item flag set
 * on the way out of a door, would be gone for good. So the rows are collected
 * against an untouched shadow and only what went out advances it, which is how
 * the save blocks sharing this packet have always worked
 * (platrevamp_save_blocks_commit). A row that is deliberately not sent -- the
 * map-local scratch -- advances in the loop instead, since it is never coming.
 *
 * The rows carry their own ids, so the synthetic ones sort themselves out: the
 * badge band and the respawn var are outside NUM_FLAGS and VARS_START. */
static void shadow_commit(const mmo_script_flag *flags, int nflags,
                          const mmo_script_var *vars, int nvars)
{
    int i;

    for (i = 0; i < nflags; i++) {
        int id = flags[i].id;

        if (id >= MMO_SCRIPT_FLAG_BADGE_BASE
            && id < MMO_SCRIPT_FLAG_BADGE_BASE + MMO_SCRIPT_BADGE_COUNT) {
            s_shadow_badges |= 1u << (id - MMO_SCRIPT_FLAG_BADGE_BASE);
        } else if (id >= 0 && id < NUM_FLAGS) {
            u8 bit = (u8)(1u << (id % 8));

            if (flags[i].on)
                s_shadow_flags[id / 8] |= bit;
            else
                s_shadow_flags[id / 8] &= (u8)~bit;
        }
    }
    for (i = 0; i < nvars; i++) {
        int id = vars[i].id;

        if (id == MMO_SCRIPT_VAR_RESPAWN)
            s_shadow_respawn = vars[i].value;
        else if (id >= VARS_START && id < VARS_START + NUM_VARS)
            s_shadow_vars[id - VARS_START] = vars[i].value;
    }
}

void platrevamp_script_state_reset(void)
{
    /* The save blocks this op also carries are reset with it: they share the
     * seat generation, so a half-reset pair would seat one and not the other. */
    extern void platrevamp_save_blocks_reset(void);

    platrevamp_save_blocks_reset();
    memset(s_shadow_flags, 0, sizeof s_shadow_flags);
    memset(s_shadow_vars, 0, sizeof s_shadow_vars);
    s_shadow_badges = 0;
    s_shadow_respawn = 0;
    s_watching = 0;
    s_applied = 0;
    s_reported = 0;
    s_countdown = 0;
}

/* Write the server's seat into the block. The seat is absolute — the server
 * sends everything it holds — so the block is cleared first and rebuilt from
 * it, rather than merged into, and a value the server does not have is a value
 * this character does not have.
 *
 * EXCEPT WHEN THE SERVER HOLDS NOTHING AT ALL. By the time a seat is applied,
 * `GameStartNewSave` has already run the engine's own scripts_init_new_game —
 * the script that SETS every hide flag a fresh story starts under. Wiping the
 * block for an empty seat erased exactly that state, and the diff could not
 * report what it erased because the shadow was synced to the wiped block: so a
 * new character kept a rival standing in the bedroom (his header object is
 * hidden by one of those flags until the scene spawns its walking copy) and the
 * rival's mother standing on the front door downstairs (hers is another), on
 * this join and every one after, because the server never learned the defaults.
 * An empty seat now keeps the block as the init script left it and zeroes only
 * the SHADOW, so the whole init state goes out as the first reports and the
 * record is complete from the character's first minute. A later join's seat is
 * absolute again, which is correct because it now contains these rows. */
static void seat_apply(VarsFlags *vf, const platrevamp_script_state *st)
{
    int id;

    if (st->flags_set == 0 && st->vars_set == 0) {
        memset(s_shadow_flags, 0, sizeof s_shadow_flags);
        memset(s_shadow_vars, 0, sizeof s_shadow_vars);
        printf("platrevamp: empty seat — keeping the new-game script state and"
               " reporting it\n");
        s_applied = st->seq;
        s_watching = 1;
        return;
    }

    memset(vf->flags, 0, sizeof vf->flags);
    memset(vf->vars, 0, sizeof vf->vars);

    for (id = 1; id < NUM_FLAGS; id++) {
        if (st->flag[id >> 3] & (1u << (id & 7)))
            VarsFlags_SetFlag(vf, (u16)id);
    }
    for (id = 0; id < NUM_VARS; id++)
        vf->vars[id] = st->var[id];

    printf("platrevamp: script state seated — %d flag(s), %d var(s)%s\n",
           st->flags_set, st->vars_set,
           st->out_of_range ? " (some ids past this build's tables)" : "");
    if (st->out_of_range)
        printf("platrevamp: %d seated id(s) are past NUM_FLAGS/NUM_VARS and were"
               " dropped\n", st->out_of_range);

    shadow_sync(vf);
    s_applied = st->seq;
    s_watching = 1;
}

/* One frame. `fs` is the field the frame already found; `c` the live session.
 * Applies a seat the first frame a save is reachable after it arrives, then —
 * once every REPORT_INTERVAL frames — reports whatever the VM has written
 * since the last report. */
void platrevamp_script_state_tick(void *fieldSystemVoid, platrevamp_client *c)
{
    FieldSystem *fs = fieldSystemVoid;
    const platrevamp_script_state *st;
    VarsFlags *vf;
    mmo_script_flag flags[REPORT_FLAGS_MAX];
    mmo_script_var vars[REPORT_VARS_MAX];
    mmo_save_block blocks[MMO_SAVE_BLOCK_MAX];
    int nflags = 0, nvars = 0, nblocks = 0;
    int i, bit;

    /* The save blocks this op also carries (platrevamp_save_blocks.c). They share
     * this tick because they share the packet: one clock, one frame. */
    extern int platrevamp_save_blocks_collect(void *fs, platrevamp_client *c,
                                           mmo_save_block *out, int cap);
    extern void platrevamp_save_blocks_commit(void *fs);

    if (c == NULL || fs == NULL || fs->saveData == NULL)
        return;
    vf = SaveData_GetVarsFlags(fs->saveData);
    if (vf == NULL)
        return;

    /* A seat is applied the first frame a save is reachable after it arrives.
     * It lands in the join burst, ahead of the field, so this cannot be done
     * where it is read; the generation counter is what makes "already applied"
     * a fact about the seat rather than about when this ran. */
    st = platrevamp_client_script_state(c);
    if (st != NULL && st->seated && st->seq != s_applied) {
        seat_apply(vf, st);
        /* State the engine keeps OUTSIDE this block, carried as synthetic
         * flag rows (client.h). The play path rolls a fresh save every join,
         * so what is not put back here was never given. */
        if (st->running_shoes) {
            PlayerData *pd = FieldOverworldState_GetPlayerData(
                SaveData_GetFieldOverworldState(fs->saveData));

            PlayerData_SetRunningShoes(pd, TRUE);
            printf("platrevamp: running shoes seated\n");
        }
        /* The badges are seated from the world state (platrevamp_boot.c
         * seat_badges); the seat's rows only tell the shadow what the server
         * already holds, so a seated badge is not reported straight back. */
        s_shadow_badges = st->badges;
        /* The respawn: a fresh save answers 1, the bed in Twinleaf, and
         * FieldOverworldState never crosses on its own. */
        s_shadow_respawn = st->respawn;
        if (st->respawn > 0) {
            FieldOverworldState_SetBlackOutWarpId(
                SaveData_GetFieldOverworldState(fs->saveData), (u16)st->respawn);
            printf("platrevamp: respawn seated (warp %d)\n", st->respawn);
        }
        return;
    }
    if (!s_watching)
        return;
    if (--s_countdown > 0)
        return;
    s_countdown = REPORT_INTERVAL;

    for (i = 0; i < (int)sizeof s_shadow_flags && nflags < REPORT_FLAGS_MAX; i++) {
        u8 diff = (u8)(vf->flags[i] ^ s_shadow_flags[i]);

        if (diff == 0)
            continue;
        for (bit = 0; bit < 8 && nflags < REPORT_FLAGS_MAX; bit++) {
            int id = i * 8 + bit;

            if ((diff & (1u << bit)) == 0)
                continue;
            if (id == 0 || flag_is_map_local(id)) {
                /* Never sent, so nothing waits on the wire for it. */
                s_shadow_flags[i] = (u8)((s_shadow_flags[i] & ~(1u << bit))
                                         | (vf->flags[i] & (1u << bit)));
                continue;
            }
            /* Queued. The shadow advances in shadow_commit, so a batch that
             * hits the cap -- or a send that fails -- leaves the rest to be
             * found again next frame. */
            flags[nflags].id = (u16)id;
            flags[nflags].on = (u8)((vf->flags[i] >> bit) & 1);
            nflags++;
        }
    }

    for (i = 0; i < NUM_VARS && nvars < REPORT_VARS_MAX; i++) {
        int id = VARS_START + i;

        if (vf->vars[i] == s_shadow_vars[i])
            continue;
        if (var_is_map_local(id)) {
            s_shadow_vars[i] = vf->vars[i];
            continue;
        }
        vars[nvars].id = (u16)id;
        vars[nvars].value = vf->vars[i];
        nvars++;
    }

    /* Badges: TrainerInfo bits a gym script sets. Nothing else carried them,
     * so a badge earned online was gone at the next login. Only a newly set
     * bit goes out; the engine never clears one. */
    {
        const TrainerInfo *info = SaveData_GetTrainerInfo(fs->saveData);
        unsigned now = 0;
        int b;

        for (b = 0; info != NULL && b < MMO_SCRIPT_BADGE_COUNT; b++) {
            if (TrainerInfo_HasBadge(info, b))
                now |= 1u << b;
        }
        for (b = 0; b < MMO_SCRIPT_BADGE_COUNT && nflags < REPORT_FLAGS_MAX; b++) {
            if (((now & ~s_shadow_badges) & (1u << b)) == 0)
                continue;
            flags[nflags].id = (u16)(MMO_SCRIPT_FLAG_BADGE_BASE + b);
            flags[nflags].on = 1;
            nflags++;
        }
    }
    /* The respawn: the engine sets it on entering a Pokemon Center
     * (GetMapBlackOutWarpId), and the server keeps it as the heal location. */
    {
        int respawn = FieldOverworldState_GetBlackOutWarpId(
            SaveData_GetFieldOverworldState(fs->saveData));

        if (respawn != s_shadow_respawn && nvars < REPORT_VARS_MAX) {
            vars[nvars].id = (u16)MMO_SCRIPT_VAR_RESPAWN;
            vars[nvars].value = (u16)respawn;
            nvars++;
        }
    }

    nblocks = platrevamp_save_blocks_collect(fs, c, blocks, MMO_SAVE_BLOCK_MAX);

    if (nflags == 0 && nvars == 0 && nblocks == 0)
        return;
    if (platrevamp_client_send_script_state(c, flags, nflags, vars, nvars,
                                         blocks, nblocks) != 0)
        return;
    shadow_commit(flags, nflags, vars, nvars);
    platrevamp_save_blocks_commit(fs);
    s_reported += nflags + nvars;
    /* Name the first of each, so a report that should not have happened can be
     * traced to an id without a second build. */
    {
        char fwhere[24] = "", vwhere[24] = "";

        if (nflags)
            snprintf(fwhere, sizeof fwhere, " (from %u)", flags[0].id);
        if (nvars)
            snprintf(vwhere, sizeof vwhere, " (from %u)", vars[0].id);
        printf("platrevamp: script wrote %d flag(s)%s and %d var(s)%s"
               " (%d this session)\n",
               nflags, fwhere, nvars, vwhere, s_reported);
    }
}

/* The last report of a session, on the way out.
 *
 * The ordinary tick above is paced: it reports once every REPORT_INTERVAL
 * frames, and it steps over a save block sitting out a hold. Both are right
 * while the session runs, and both assume another frame is coming. At a
 * deliberate exit none is, so the countdown is spent and the holds are dropped,
 * and what the last seconds wrote leaves with the session rather than with the
 * process.
 *
 * The frame still has to reach the socket. The caller hangs up straight after
 * this, and a disconnect frees the send queue, so it flushes in between --
 * platrevamp_client_flush().
 */
void platrevamp_script_state_flush(void *fieldSystemVoid, platrevamp_client *c)
{
    extern void platrevamp_save_blocks_release_holds(void);

    platrevamp_save_blocks_release_holds();
    s_countdown = 1; /* the tick's own pre-decrement then reaches zero */
    platrevamp_script_state_tick(fieldSystemVoid, c);
}
