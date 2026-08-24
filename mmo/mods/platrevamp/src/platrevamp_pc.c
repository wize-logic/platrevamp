/*
 * platrevamp_pc.c -- the engine's PC boxes as a display of the server's, and the
 * box screen's rearrangements as the wire moves the server already answers.
 *
 * The server holds the storage (s2c PokemonContainer, mirrored in
 * platrevamp_client_storage) and applies moves (c2s PokemonMovePacket, one
 * pick-up-and-put-down per pair, swaps included). Until this file, nothing
 * seated the engine's PCBoxes from that mirror and nothing reported what the
 * box screen did — a deposit lived only in the session and a rejoin
 * resurrected the party as the server last knew it.
 *
 * Identity is the seat's own: every monster this client seats (party or PC)
 * is registered here by the personality value the engine rolled for it, so
 * after any screen closes the whole layout can be re-derived — each known
 * PID is looked up wherever it now sits, the difference against the last
 * known layout becomes move pairs, and the pairs are emitted with the
 * server's displacement rule simulated so a swap is one move, not two that
 * undo each other. The server answers with both containers, the mirrors
 * refresh, and the next seat rebuilds this table.
 *
 * What the box screen can do that this cannot say: RELEASE. A monster the
 * scan cannot see is never reported as one — the first acting version guessed
 * that and let go of a Shinx its player still had. A pass that loses anyone
 * says so, sends nothing, and puts the server's own layout back on screen, so
 * the worst a wrong belief costs is a rearrangement that snaps back.
 */

#include <stdio.h>
#include <string.h>

#include "constants/heap.h"
#include "field/field_system.h"
#include "field_system.h"
#include "heap.h"
#include "party.h"
#include "pc_boxes.h"
#include "pokemon.h"
#include "savedata.h"
#include "savedata/save_table.h"

#include "../../../include/charcode.h"
#include "../../../include/client.h"

#define PC_ENGINE_SLOTS (MAX_PC_BOXES * MAX_MONS_PER_BOX) /* 18 * 30 = 540 */
#define TRACK_MAX (PLATREVAMP_PARTY_MAX + PC_ENGINE_SLOTS)

typedef struct {
    u32 pid;
    s64 id;
    u8  cont;   /* PLATREVAMP_CONTAINER_* */
    s16 slot;
} pc_track;

static pc_track s_track[TRACK_MAX];
static int s_track_n;
/* Where phase one found each tracked monster, parallel to s_track. */
#define CONT_LOST 0xFF /* the scan did not find it in either container */
static u8  s_now_cont[TRACK_MAX];
static s16 s_now_slot[TRACK_MAX];
/* Phase two's working copy of what the server holds. Kept apart from s_track
 * so a pass that cannot be finished leaves the known layout untouched. */
static u8  s_model_cont[TRACK_MAX];
static s16 s_model_slot[TRACK_MAX];
/* The last PC seat could not put every record the server sent into a box, so
 * the engine is not the whole layout and a move derived from it would name a
 * slot whose real occupant this side cannot see. */
static int s_layout_partial;
static int s_hold;       /* frames to sit still while emitted moves round-trip */
static int s_saw_child;  /* a menu (any child process) was up this settle cycle */
static int s_asked;      /* someone (a battle's end) asked for a reconcile pass */
/* A digest of the storage mirror the current PC seat came from. Not a struct
 * copy: platrevamp_storage holds a POINTER to its records, so copying the struct
 * compares the live array with itself and never reseats. */
static struct {
    int count, total;
    s64 sum_id;
    long sum_state;
} s_last;
static int s_last_valid;

/* Grants sent whose answering containers have not landed: their PIDs, so the
 * next reconcile does not grant the same capture twice. Cleared by the seats
 * that rebuild the table. */
static u32 s_granted_pid[PLATREVAMP_PARTY_MAX + 8];
static int s_granted_n;

static int already_granted(u32 pid)
{
    int i;

    for (i = 0; i < s_granted_n; i++)
        if (s_granted_pid[i] == pid)
            return 1;
    return 0;
}

static void note_granted(u32 pid)
{
    if (already_granted(pid))
        return;
    if (s_granted_n < (int)(sizeof s_granted_pid / sizeof s_granted_pid[0]))
        s_granted_pid[s_granted_n++] = pid;
}

/*
 * A scripted gift is already spoken for. The sweep at the end of the reconcile
 * grants anyone standing in a container it does not recognise, which is the
 * only report a capture gets -- but a gift reports itself the moment the
 * script hands it over (platrevamp_boot.c, platrevamp_script_gave_pokemon), because
 * a battle is seated from the party the SERVER holds and a starter that waited
 * for the settle could not fight with what it had just been given.
 *
 * Both, and nothing between them, is two grants for one monster: the sweep
 * runs before either seat (platrevamp_boot.c), so the party still holds the
 * engine's own copy and its PID is in no table yet. That is the player leaving
 * the lake with two starters. The gift's PID goes in the same ledger the sweep
 * keeps, and the seat that follows clears it.
 *
 * The monster is the last party slot: Pokemon_GiveMonFromScript adds through
 * Party_AddPokemon, which appends, and it is only called here after that
 * returned success.
 */
void platrevamp_pc_note_script_grant(FieldSystem *fs)
{
    Party *party;
    Pokemon *mon;
    int n;

    if (fs == NULL || fs->saveData == NULL)
        return;
    party = SaveData_GetParty(fs->saveData);
    n = Party_GetCurrentCount(party);
    if (n <= 0)
        return;
    mon = Party_GetPokemonBySlotIndex(party, n - 1);
    if (mon == NULL)
        return;
    note_granted(Pokemon_GetValue(mon, MON_DATA_PERSONALITY, NULL));
}

void platrevamp_pc_request_reconcile(void)
{
    s_asked = 1;
}

void platrevamp_pc_track_reset_container(int cont)
{
    int i, n = 0;

    for (i = 0; i < s_track_n; i++)
        if (s_track[i].cont != (u8)cont)
            s_track[n++] = s_track[i];
    s_track_n = n;
    s_granted_n = 0; /* the answering containers have rebuilt this side */
}

void platrevamp_pc_track(u32 pid, s64 id, int cont, int slot)
{
    if (s_track_n >= TRACK_MAX)
        return;
    s_track[s_track_n].pid = pid;
    s_track[s_track_n].id = id;
    s_track[s_track_n].cont = (u8)cont;
    s_track[s_track_n].slot = (s16)slot;
    s_track_n++;
}

int platrevamp_pc_moves_in_flight(void)
{
    return s_hold > 0;
}

int platrevamp_pc_id_for_pid(u32 pid, s64 *out)
{
    int i;

    for (i = 0; i < s_track_n; i++) {
        if (s_track[i].pid == pid) {
            *out = s_track[i].id;
            return 1;
        }
    }
    return 0;
}

/* Build one engine Pokemon from a mirror record. The same fidelity the party
 * seat has: exp, moveset, PP, HP, nickname. */
static void build_mon(Pokemon *mon, const platrevamp_party_mon *m)
{
    int s;
    int level = m->level < 1 ? 1 : m->level > 100 ? 100 : m->level;

    Pokemon_Init(mon);
    Pokemon_InitWith(mon, m->species, level, 32, FALSE, 0, 0, 0);
    if (m->xp > 0) {
        u32 exp = (u32)m->xp;
        Pokemon_SetValue(mon, MON_DATA_EXPERIENCE, &exp);
        Pokemon_CalcLevelAndStats(mon);
    }
    for (s = 0; s < 4; s++) {
        if (m->move[s] != 0) {
            Pokemon_ResetMoveSlot(mon, m->move[s], (u8)s);
            if (m->move_pp[s] != 0) {
                u8 pp = m->move_pp[s];
                Pokemon_SetValue(mon, MON_DATA_MOVE1_PP + s, &pp);
            }
        }
    }
    if (m->hp >= 0) {
        u32 maxhp = Pokemon_GetValue(mon, MON_DATA_MAX_HP, NULL);
        u16 hp = (u16)(m->hp > (int)maxhp ? (int)maxhp : m->hp);
        Pokemon_SetValue(mon, MON_DATA_HP, &hp);
    }
    if (m->nickname[0] != '\0') {
        mmo_charcode nick[MON_NAME_LEN + 4];
        size_t k;

        for (k = 0; k < (size_t)(MON_NAME_LEN + 4); k++)
            nick[k] = MMO_CHAR_EOS;
        mmo_utf8_to_charcode(m->nickname, nick, MON_NAME_LEN + 1);
        Pokemon_SetValue(mon, MON_DATA_NICKNAME_AND_FLAG, nick);
    }
}

/* Seat the engine PC from the storage mirror. Absolute, like every seat. */
static void seat_pc(FieldSystem *fs, const platrevamp_storage *st)
{
    PCBoxes *pc = SaveData_GetPCBoxes(fs->saveData);
    Pokemon *mon;
    int i, n = 0, beyond = 0, unseated = 0;

    PCBoxes_Init(pc);
    platrevamp_pc_track_reset_container(PLATREVAMP_CONTAINER_PC);
    mon = Pokemon_New(HEAP_ID_FIELD1);
    if (mon == NULL) {
        s_layout_partial = 1;
        return;
    }
    for (i = 0; i < st->count; i++) {
        const platrevamp_party_mon *m = &st->mon[i];

        if (m->species == 0)
            continue;
        /* The server's PC is 660 slots and the engine's eighteen boxes are
         * 540. A record past the end is simply not drawable — and it is not
         * addressable either, so no pair this file emits can reach it and the
         * layout it can reason about is still whole. */
        if (m->slot < 0 || m->slot >= PC_ENGINE_SLOTS) {
            beyond++;
            continue;
        }
        build_mon(mon, m);
        if (!PCBoxes_TryStoreBoxMonAt(pc, (u32)(m->slot / MAX_MONS_PER_BOX),
                                      (u32)(m->slot % MAX_MONS_PER_BOX),
                                      Pokemon_GetBoxPokemon(mon))) {
            unseated++;
            continue;
        }
        platrevamp_pc_track(Pokemon_GetValue(mon, MON_DATA_PERSONALITY, NULL),
                         m->id, PLATREVAMP_CONTAINER_PC, m->slot);
        n++;
    }
    Heap_Free(mon);
    /* Only a record that belonged in a box and did not get one leaves this
     * side unable to say where things are: the destination of a move could
     * then be occupied on the server and empty here, and the swap would
     * displace a monster nobody can see. */
    s_layout_partial = unseated != 0;
    printf("platrevamp: pc seated %d mon(s)%s%s\n", n,
           beyond ? " (some slots past the engine's boxes)" : "",
           unseated ? " (some could not be seated)" : "");
}

void platrevamp_pc_field_sync(FieldSystem *fs, const platrevamp_client *c)
{
    const platrevamp_storage *st;

    if (fs == NULL || fs->saveData == NULL || c == NULL || s_hold > 0)
        return;
    if (fs->task != NULL || !FieldSystem_IsRunningFieldMap(fs)
        || FieldSystem_HasChildProcess(fs))
        return;
    st = platrevamp_client_storage(c);
    if (st == NULL || !st->valid)
        return;
    {
        s64 sum_id = 0;
        long sum_state = 0;
        int i;

        for (i = 0; i < st->count && st->mon != NULL; i++) {
            sum_id += st->mon[i].id * (i + 1);
            sum_state += st->mon[i].slot * 7 + st->mon[i].xp + st->mon[i].hp;
        }
        if (s_last_valid && s_last.count == st->count
            && s_last.total == st->total && s_last.sum_id == sum_id
            && s_last.sum_state == sum_state)
            return;
        s_last.count = st->count;
        s_last.total = st->total;
        s_last.sum_id = sum_id;
        s_last.sum_state = sum_state;
        s_last_valid = 1;
    }
    seat_pc(fs, st);
}

/* Where a tracked PID sits now, or -1. */
static int find_now(FieldSystem *fs, u32 pid, int *out_cont, int *out_slot)
{
    Party *party = SaveData_GetParty(fs->saveData);
    PCBoxes *pc = SaveData_GetPCBoxes(fs->saveData);
    int i, n = Party_GetCurrentCount(party);

    for (i = 0; i < n; i++) {
        Pokemon *mon = Party_GetPokemonBySlotIndex(party, i);

        if (mon != NULL
            && Pokemon_GetValue(mon, MON_DATA_PERSONALITY, NULL) == pid) {
            *out_cont = PLATREVAMP_CONTAINER_PARTY;
            *out_slot = i;
            return 1;
        }
    }
    for (i = 0; i < PC_ENGINE_SLOTS; i++) {
        BoxPokemon *bm = PCBoxes_GetBoxMonAt(pc, (u32)(i / MAX_MONS_PER_BOX),
                                             (u32)(i % MAX_MONS_PER_BOX));
        u32 exists;

        if (bm == NULL)
            continue;
        exists = BoxPokemon_GetValue(bm, MON_DATA_SPECIES_EXISTS, NULL);
        if (!exists)
            continue;
        if (BoxPokemon_GetValue(bm, MON_DATA_PERSONALITY, NULL) == pid) {
            *out_cont = PLATREVAMP_CONTAINER_PC;
            *out_slot = i;
            return 1;
        }
    }
    return 0;
}

/* Everything the engine is actually holding, printed when a pass stands down.
 * A belief that a monster left the containers is only ever worth a message,
 * so the message has to carry enough to say which of the two sides is wrong. */
static void print_layout(FieldSystem *fs)
{
    Party *party = SaveData_GetParty(fs->saveData);
    PCBoxes *pc = SaveData_GetPCBoxes(fs->saveData);
    int i, n = Party_GetCurrentCount(party);

    for (i = 0; i < n; i++) {
        Pokemon *mon = Party_GetPokemonBySlotIndex(party, i);

        if (mon == NULL)
            continue;
        printf("platrevamp:   engine party:%d pid %08x species %d\n", i,
               (unsigned)Pokemon_GetValue(mon, MON_DATA_PERSONALITY, NULL),
               (int)Pokemon_GetValue(mon, MON_DATA_SPECIES, NULL));
    }
    for (i = 0; i < PC_ENGINE_SLOTS; i++) {
        BoxPokemon *bm = PCBoxes_GetBoxMonAt(pc, (u32)(i / MAX_MONS_PER_BOX),
                                             (u32)(i % MAX_MONS_PER_BOX));

        if (bm == NULL || !BoxPokemon_GetValue(bm, MON_DATA_SPECIES_EXISTS, NULL))
            continue;
        printf("platrevamp:   engine pc:%d pid %08x species %d\n", i,
               (unsigned)BoxPokemon_GetValue(bm, MON_DATA_PERSONALITY, NULL),
               (int)BoxPokemon_GetValue(bm, MON_DATA_SPECIES, NULL));
    }
    for (i = 0; i < s_track_n; i++)
        printf("platrevamp:   tracked id %lld pid %08x at %s:%d\n",
               (long long)s_track[i].id, (unsigned)s_track[i].pid,
               s_track[i].cont == PLATREVAMP_CONTAINER_PARTY ? "party" : "pc",
               s_track[i].slot);
}

extern void platrevamp_party_rebind(FieldSystem *fs); /* platrevamp_encounter.c */

/* After any menu closes, re-derive the layout and report what moved. */
void platrevamp_pc_reconcile_tick(FieldSystem *fs, platrevamp_client *c)
{
    int i, j, sent = 0, lost = 0, over = 0;
    int cont, slot;

    if (fs == NULL || fs->saveData == NULL || c == NULL)
        return;
    if (s_hold > 0)
        s_hold--;
    if (FieldSystem_HasChildProcess(fs)) {
        s_saw_child = 1;
        return;
    }
    if (!s_saw_child && !s_asked)
        return;
    if (fs->task != NULL || !FieldSystem_IsRunningFieldMap(fs))
        return;
    s_saw_child = 0;
    s_asked = 0;

    /* Phase one: read the whole layout before a word of it goes out. The
     * acting version emitted as it scanned and rewrote its own table as it
     * went, so one wrong belief cascaded into a burst of invented pairs — a
     * release nobody made among them — and the burst wedged the server's
     * flusher until a restart (PLAYTESTS, 2026-08-20). Nothing is said until
     * every tracked monster has been placed. */
    for (i = 0; i < s_track_n; i++) {
        if (find_now(fs, s_track[i].pid, &cont, &slot)) {
            s_now_cont[i] = (u8)cont;
            s_now_slot[i] = (s16)slot;
            continue;
        }
        s_now_cont[i] = CONT_LOST;
        lost++;
    }

    if (lost || s_layout_partial) {
        /* NOT a release. A monster this scan cannot see is a belief with
         * nothing behind it, and acting on that guess is what let go of a
         * Shinx its player still had. Say which one and what the engine is
         * really holding, send nothing, and ask for a reseat: the server's
         * layout goes back on screen and a rearrangement snapping back is the
         * whole cost of being wrong. */
        for (i = 0; i < s_track_n; i++)
            if (s_now_cont[i] == CONT_LOST)
                printf("platrevamp: box sync lost monster id %lld, last seen at"
                       " %s:%d\n", (long long)s_track[i].id,
                       s_track[i].cont == PLATREVAMP_CONTAINER_PARTY ? "party"
                                                                  : "pc",
                       s_track[i].slot);
        printf("platrevamp: box sync stands down (%d lost%s), reseating from the"
               " server\n", lost,
               s_layout_partial ? ", last seat incomplete" : "");
        print_layout(fs);
        s_last_valid = 0;
    } else {
        /* Phase two: the difference as the server's own gesture. Each pair
         * puts one monster on its place and sends whoever was there back to
         * the slot the mover came from, which is the swap the screen drew
         * rather than two moves that undo each other. A monster already
         * placed is never the one displaced — no two of them want one slot —
         * so one pass over the table settles every one. */
        mmo_pokemon_move batch[MMO_POKEMON_MOVE_MAX];
        s64 batch_id[MMO_POKEMON_MOVE_MAX];
        int n = 0;

        for (i = 0; i < s_track_n; i++) {
            s_model_cont[i] = s_track[i].cont;
            s_model_slot[i] = s_track[i].slot;
        }
        for (i = 0; i < s_track_n; i++) {
            int fc, fslot;

            if (s_model_cont[i] == s_now_cont[i]
                && s_model_slot[i] == s_now_slot[i])
                continue;
            if (n == MMO_POKEMON_MOVE_MAX) {
                over = 1;
                break;
            }
            fc = s_model_cont[i];
            fslot = s_model_slot[i];
            for (j = i + 1; j < s_track_n; j++) {
                if (s_model_cont[j] == s_now_cont[i]
                    && s_model_slot[j] == s_now_slot[i]) {
                    s_model_cont[j] = (u8)fc;
                    s_model_slot[j] = (s16)fslot;
                    break;
                }
            }
            s_model_cont[i] = s_now_cont[i];
            s_model_slot[i] = s_now_slot[i];
            batch[n].from_container = (u8)fc;
            batch[n].from_slot = (s16)fslot;
            batch[n].to_container = s_now_cont[i];
            batch[n].to_slot = s_now_slot[i];
            batch_id[n] = s_track[i].id;
            n++;
        }
        if (over) {
            /* One packet is the whole gesture or none of it: a half-sent
             * shuffle leaves the screen showing an arrangement the server
             * never agreed to. */
            printf("platrevamp: box sync stands down, more than %d pairs to"
                   " send; reseating from the server\n",
                   MMO_POKEMON_MOVE_MAX);
            s_last_valid = 0;
        } else if (n > 0) {
            if (platrevamp_client_move_pokemon_batch(c, batch, n) != 0) {
                printf("platrevamp: box sync could not send %d pair(s),"
                       " reseating from the server\n", n);
                s_last_valid = 0;
            } else {
                /* The model is the layout only now that the server has been
                 * told it. */
                for (i = 0; i < s_track_n; i++) {
                    s_track[i].cont = s_model_cont[i];
                    s_track[i].slot = s_model_slot[i];
                }
                for (i = 0; i < n; i++)
                    printf("platrevamp: moved monster id %lld %s:%d -> %s:%d\n",
                           (long long)batch_id[i],
                           batch[i].from_container == PLATREVAMP_CONTAINER_PARTY
                               ? "party" : "pc",
                           batch[i].from_slot,
                           batch[i].to_container == PLATREVAMP_CONTAINER_PARTY
                               ? "party" : "pc",
                           batch[i].to_slot);
                sent = n;
            }
        }
    }
    /* Anything standing in a container this table does not know is a monster
     * the server has no record of — a capture, party or forced to a box. It
     * is granted where it sits, with the ledger keeping a grant from firing
     * twice before the answering containers rebuild the table. */
    {
        extern void platrevamp_script_grant_report(int species, int level, int hp,
                                                int container, int slot,
                                                const void *nick_charcodes);
        Party *party = SaveData_GetParty(fs->saveData);
        PCBoxes *pc = SaveData_GetPCBoxes(fs->saveData);
        int n = Party_GetCurrentCount(party);
        int granted = 0;

        for (i = 0; i < n + PC_ENGINE_SLOTS; i++) {
            int in_party = i < n;
            int slot_now = in_party ? i : i - n;
            charcode_t nick[MON_NAME_LEN + 4];
            u32 pid, species, level, hp;
            s64 dummy;
            BoxPokemon *bm;
            Pokemon *pmon = NULL;

            if (in_party) {
                pmon = Party_GetPokemonBySlotIndex(party, slot_now);
                if (pmon == NULL)
                    continue;
                bm = Pokemon_GetBoxPokemon(pmon);
            } else {
                bm = PCBoxes_GetBoxMonAt(pc, (u32)(slot_now / MAX_MONS_PER_BOX),
                                         (u32)(slot_now % MAX_MONS_PER_BOX));
                if (bm == NULL || !BoxPokemon_GetValue(bm, MON_DATA_SPECIES_EXISTS, NULL))
                    continue;
            }
            pid = BoxPokemon_GetValue(bm, MON_DATA_PERSONALITY, NULL);
            if (platrevamp_pc_id_for_pid(pid, &dummy))
                continue;
            if (already_granted(pid))
                continue;
            species = BoxPokemon_GetValue(bm, MON_DATA_SPECIES, NULL);
            level = BoxPokemon_GetLevel(bm);
            hp = pmon != NULL ? Pokemon_GetValue(pmon, MON_DATA_HP, NULL) : 0;
            BoxPokemon_GetValue(bm, MON_DATA_NICKNAME, nick);
            platrevamp_script_grant_report((int)species, (int)level,
                                        pmon != NULL ? (int)hp : -1,
                                        in_party ? PLATREVAMP_CONTAINER_PARTY
                                                 : PLATREVAMP_CONTAINER_PC,
                                        slot_now, nick);
            note_granted(pid);
            granted++;
        }
        if (granted)
            sent++;
    }

    /* Only a send earns the hold: a pass that stood down wants the reseat it
     * just asked for to happen on the next tick, not three seconds later. */
    if (sent)
        s_hold = 180; /* let the answering containers land before any reseat */
    if (sent || lost || over)
        platrevamp_party_rebind(fs);
}
