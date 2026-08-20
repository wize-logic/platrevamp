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
#include "savedata.h"
#include "vars_flags.h"

#include "../../../include/client.h"

/* The wire's id space must be the engine's. If a bump moves either constant
 * this stops compiling here rather than silently truncating a seat. */
typedef char platrevamp_script_flag_fit[
    (MMO_SCRIPT_FLAG_MAX == NUM_FLAGS) ? 1 : -1];
typedef char platrevamp_script_var_fit[
    (MMO_SCRIPT_VAR_MAX == NUM_VARS) ? 1 : -1];
typedef char platrevamp_script_var_base_fit[
    (MMO_SCRIPT_VAR_BASE == VARS_START) ? 1 : -1];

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

void platrevamp_script_state_reset(void)
{
    memset(s_shadow_flags, 0, sizeof s_shadow_flags);
    memset(s_shadow_vars, 0, sizeof s_shadow_vars);
    s_watching = 0;
    s_applied = 0;
    s_reported = 0;
    s_countdown = 0;
}

/* Write the server's seat into the block. The seat is absolute — the server
 * sends everything it holds — so the block is cleared first and rebuilt from
 * it, rather than merged into, and a value the server does not have is a value
 * this character does not have. */
static void seat_apply(VarsFlags *vf, const platrevamp_script_state *st)
{
    int id;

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
    int nflags = 0, nvars = 0;
    int i, bit;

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
            /* Advance the shadow only for a row that goes out, so a batch that
             * hits the cap leaves the rest to be found again next frame. */
            s_shadow_flags[i] = (u8)((s_shadow_flags[i] & ~(1u << bit))
                                     | (vf->flags[i] & (1u << bit)));
            if (id == 0 || flag_is_map_local(id))
                continue;
            flags[nflags].id = (u16)id;
            flags[nflags].on = (u8)((vf->flags[i] >> bit) & 1);
            nflags++;
        }
    }

    for (i = 0; i < NUM_VARS && nvars < REPORT_VARS_MAX; i++) {
        int id = VARS_START + i;

        if (vf->vars[i] == s_shadow_vars[i])
            continue;
        s_shadow_vars[i] = vf->vars[i];
        if (var_is_map_local(id))
            continue;
        vars[nvars].id = (u16)id;
        vars[nvars].value = vf->vars[i];
        nvars++;
    }

    if (nflags == 0 && nvars == 0)
        return;
    if (platrevamp_client_send_script_state(c, flags, nflags, vars, nvars) != 0)
        return;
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
