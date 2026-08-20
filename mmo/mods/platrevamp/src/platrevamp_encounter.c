/*
 * platrevamp_encounter.c -- start the engine's own battle overlay from a
 * server-opened fight.
 *
 * The server still decides that a battle began. This file builds the
 * FieldBattleDTO the overworld already uses (player party from the
 * seated save, opponent from CreateWildMon_Scripted) and hands it to
 * Encounter_NewVsWild, which is the same door a grass tile takes. The
 * local Platinum battle system then computes and presents.
 */

#include <stdio.h>
#include <string.h>

#include "constants/battle.h"
#include "constants/heap.h"
#include "encounter.h"
#include "field/field_system.h"
#include "field_battle_data_transfer.h"
#include "field_system.h"
#include "overlay006/wild_encounters.h"
#include "party.h"
#include "pokemon.h"
#include "savedata.h"
#include "unk_02054884.h"

#include "../../../include/charcode.h"
#include "../../../include/client.h"
#include "../../../include/idmap.h"

extern void platrevamp_script_gave_pokemon_named(int species, int level, int hp,
                                              const void *nick_charcodes); /* platrevamp_boot.c */

/* Set when the engine consumed an item (platrevamp_bag.c) — the party may have
 * been healed by it; cleared by whichever report next carries the party. */
static int s_party_touched;

static int s_scene;
static int s_saw_child;

/* Which server monster each seated engine slot is, so the outcome of a fight
 * can be written back onto the record it belongs to. Sparse server slots
 * (eggs, untranslatable species) are skipped at seat time, so engine slot i
 * is NOT server slot i and the id is the only honest key. */
static s64 s_slot_id[PLATREVAMP_PARTY_MAX];
static int s_slots;

int platrevamp_encounter_scene_up(void)
{
    return s_scene;
}

static int seat_engine_party(SaveData *save, const platrevamp_party *p)
{
    Party *party;
    Pokemon *mon;
    int i, s, n;

    if (save == NULL || p == NULL || !p->valid)
        return 0;
    {
        extern void platrevamp_pc_track_reset_container(int cont);
        platrevamp_pc_track_reset_container(PLATREVAMP_CONTAINER_PARTY);
    }
    party = SaveData_GetParty(save);
    Party_Init(party);
    n = 0;
    for (i = 0; i < p->count; i++) {
        const platrevamp_party_mon *m = &p->mon[i];
        u16 species = m->species;
        int level = m->level;

        if (species == 0 || m->egg)
            continue;
        if (level < 1)
            level = 1;
        if (level > 100)
            level = 100;
        if (!Pokemon_GiveMonFromScript(HEAP_ID_FIELD2, save, species, (u8)level,
                                       0, 0, TERRAIN_MAX))
            continue;
        mon = Party_GetPokemonBySlotIndex(party, n);
        if (mon != NULL) {
            /* The record's own progress, not a fresh roll: the fight this
             * party is being built for adds experience ON TOP of what the
             * server holds, and a mon rebuilt at the bottom of its level
             * forgot every fight before this one. Same for the moveset a
             * level-up chose and the HP the last fight left. */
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
            /* The name its trainer typed. The record carried it all along
             * (the database showed DEDE); this seat just never wrote it, so
             * every screen fell back to the species name. AND_FLAG also sets
             * hasNickname by comparing against the species name, which is
             * what the summary screen shows the name from. */
            if (m->nickname[0] != '\0') {
                mmo_charcode nick[MON_NAME_LEN + 4];
                size_t k;

                for (k = 0; k < (size_t)(MON_NAME_LEN + 4); k++)
                    nick[k] = MMO_CHAR_EOS;
                mmo_utf8_to_charcode(m->nickname, nick, MON_NAME_LEN + 1);
                Pokemon_SetValue(mon, MON_DATA_NICKNAME_AND_FLAG, nick);
            }
        }
        if (n < PLATREVAMP_PARTY_MAX) {
            s_slot_id[n] = m->id;
            if (mon != NULL) {
                extern void platrevamp_pc_track(u32 pid, s64 id, int cont, int slot);
                platrevamp_pc_track(Pokemon_GetValue(mon, MON_DATA_PERSONALITY, NULL),
                                 m->id, PLATREVAMP_CONTAINER_PARTY, n);
            }
        }
        n++;
    }
    s_slots = n > PLATREVAMP_PARTY_MAX ? PLATREVAMP_PARTY_MAX : n;
    return n;
}

/* After the box screen shuffled the containers, re-derive which server
 * monster each party slot holds, so the outcome report keeps writing onto
 * the right records. The PID table in platrevamp_pc.c is the identity. */
void platrevamp_party_rebind(FieldSystem *fs)
{
    extern int platrevamp_pc_id_for_pid(u32 pid, s64 *out);
    Party *party;
    int i, n;

    if (fs == NULL || fs->saveData == NULL)
        return;
    party = SaveData_GetParty(fs->saveData);
    n = Party_GetCurrentCount(party);
    if (n > PLATREVAMP_PARTY_MAX)
        n = PLATREVAMP_PARTY_MAX;
    for (i = 0; i < n; i++) {
        Pokemon *mon = Party_GetPokemonBySlotIndex(party, i);
        s64 id;

        if (mon != NULL
            && platrevamp_pc_id_for_pid(
                   Pokemon_GetValue(mon, MON_DATA_PERSONALITY, NULL), &id))
            s_slot_id[i] = id;
        else
            s_slot_id[i] = 0;
    }
    s_slots = n;
}

/* Read what the fight left each seated monster as, and tell the server. The
 * engine computed the battle, so the engine's party is the truth of it; the
 * server's part is to record it onto the same monsters (keyed by the ids
 * kept at seat time) or the exp and the level-ups die with this session —
 * which is what the first wild fights did. */
static void report_battle_outcome(FieldSystem *fs, platrevamp_client *c)
{
    mmo_battle_mon_outcome out[PLATREVAMP_PARTY_MAX];
    Party *party;
    Pokemon *mon;
    const char *why;
    int i, s, n = 0;

    if (fs == NULL || fs->saveData == NULL || c == NULL || s_slots <= 0)
        return;
    /* An in-battle item marks the party touched too; this report covers it,
     * so the touched pass afterwards must not send the same rows again. */
    s_party_touched = 0;
    party = SaveData_GetParty(fs->saveData);
    for (i = 0; i < s_slots; i++) {
        if (s_slot_id[i] == 0)
            continue; /* a slot whose record the rebind could not name */
        mon = Party_GetPokemonBySlotIndex(party, i);
        if (mon == NULL)
            continue;
        out[n].id = s_slot_id[i];
        out[n].level = (u8)Pokemon_GetValue(mon, MON_DATA_LEVEL, NULL);
        out[n].exp = (s32)Pokemon_GetValue(mon, MON_DATA_EXPERIENCE, NULL);
        out[n].hp = (s16)Pokemon_GetValue(mon, MON_DATA_HP, NULL);
        for (s = 0; s < 4; s++) {
            u16 ds_move = (u16)Pokemon_GetValue(mon, MON_DATA_MOVE1 + s, NULL);

            why = NULL;
            out[n].move[s] = ds_move ? mmo_id_move_to_server(ds_move, &why) : 0;
            out[n].pp[s] = (u8)Pokemon_GetValue(mon, MON_DATA_MOVE1_PP + s, NULL);
        }
        n++;
    }
    if (n == 0)
        return;
    if (platrevamp_client_send_battle_outcome(c, out, n) == 0) {
        for (i = 0; i < n; i++)
            printf("platrevamp: battle outcome mon %d: lv %d exp %d hp %d\n",
                   i, out[i].level, out[i].exp, out[i].hp);
    }
    /* Captures — party or forced to a box — are found by the container
     * reconcile in platrevamp_pc.c: any monster the identity table does not
     * know is granted where it sits. One path for both, so a full-party
     * catch is not silently engine-only. */
    {
        extern void platrevamp_pc_request_reconcile(void);
        platrevamp_pc_request_reconcile();
    }
}

int platrevamp_encounter_start(FieldSystem *fs, const platrevamp_client *c,
                            int foe_species, int foe_level)
{
    const platrevamp_party *party;
    FieldBattleDTO *dto;
    const char *why = NULL;
    u16 species;
    int level;

    if (fs == NULL || fs->saveData == NULL || c == NULL)
        return -1;
    if (fs->task != NULL || !FieldSystem_IsRunningFieldMap(fs)
        || FieldSystem_HasChildProcess(fs))
        return -1;
    if (s_scene)
        return -1;

    party = platrevamp_client_party(c);
    if (seat_engine_party(fs->saveData, party) < 1) {
        printf("platrevamp: platinum battle needs a party the engine can draw\n");
        return -1;
    }

    species = mmo_id_species_from_server((u16)foe_species, &why);
    if (species == 0) {
        printf("platrevamp: platinum battle cannot draw foe species %d%s%s\n",
               foe_species, why ? ": " : "", why ? why : "");
        return -1;
    }
    level = foe_level;
    if (level < 1)
        level = 1;
    if (level > 100)
        level = 100;

    dto = FieldBattleDTO_New(HEAP_ID_FIELD2, BATTLE_TYPE_WILD_MON);
    if (dto == NULL)
        return -1;
    FieldBattleDTO_Init(dto, fs);
    CreateWildMon_Scripted(fs, species, (u8)level, dto);
    Encounter_NewVsWild(fs, dto);
    if (fs->task == NULL) {
        printf("platrevamp: platinum battle would not start\n");
        return -1;
    }
    s_scene = 1;
    s_saw_child = 0;
    printf("platrevamp: platinum battle vs species %u level %d\n", species, level);
    return 0;
}

/* An item used outside battle healed the engine's field party — state the
 * server has no other way to hear, because the outcome report only runs after
 * battles and the next battle REBUILDS its party from the server's mirror:
 * the playtest drank a potion, fought, and the fight started at 2 HP as if
 * the potion never was. The bag gate marks this; the next settled frame
 * reports the field party over the same op a battle's end uses. */
void platrevamp_party_mark_touched(void)
{
    s_party_touched = 1;
}

void platrevamp_party_report_if_touched(FieldSystem *fs, platrevamp_client *c)
{
    if (!s_party_touched || s_scene)
        return;
    if (fs == NULL || fs->task != NULL || !FieldSystem_IsRunningFieldMap(fs)
        || FieldSystem_HasChildProcess(fs))
        return;
    s_party_touched = 0;
    report_battle_outcome(fs, c);
}

/* Keep the field save party a copy of the server's. The party menu, the bag's
 * use-on-a-monster flow and the summary screens all read SaveData_GetParty,
 * and until today nothing seated it outside a battle: the menu indexed slot 0
 * of an empty party and died on a NULL ball sprite the first time a person
 * opened it. Reseated whenever the mirror changes and the field is settled —
 * never under an open menu (child process), whose screens hold pointers into
 * the party they were opened over. */
void platrevamp_party_field_sync(FieldSystem *fs, const platrevamp_client *c)
{
    extern int platrevamp_pc_moves_in_flight(void);
    static platrevamp_party last;
    const platrevamp_party *p;

    if (fs == NULL || fs->saveData == NULL || c == NULL || s_scene)
        return;
    /* Emitted container moves are still round-tripping; a reseat now would
     * pull the box screen's arrangement out from under the report of it. */
    if (platrevamp_pc_moves_in_flight())
        return;
    if (fs->task != NULL || !FieldSystem_IsRunningFieldMap(fs)
        || FieldSystem_HasChildProcess(fs))
        return;
    p = platrevamp_client_party(c);
    if (p == NULL || !p->valid)
        return;
    /* The count check catches a save rebuilt under an unchanged mirror:
     * GameStartNewSave re-inits the party on every join, and a rejoin whose
     * mirror bytes matched the last session's would otherwise never reseat. */
    {
        int want = 0, i;

        for (i = 0; i < p->count; i++)
            if (p->mon[i].species != 0 && !p->mon[i].egg)
                want++;
        if (memcmp(&last, p, sizeof last) == 0
            && Party_GetCurrentCount(SaveData_GetParty(fs->saveData)) == want)
            return;
    }
    last = *p;
    printf("platrevamp: field party seated (%d mon(s))\n",
           seat_engine_party(fs->saveData, p));
}

void platrevamp_encounter_poll(FieldSystem *fs, platrevamp_client *c)
{
    if (!s_scene)
        return;
    if (fs != NULL && FieldSystem_HasChildProcess(fs)) {
        s_saw_child = 1;
        return;
    }
    if (!s_saw_child)
        return;
    /* The child closing is not the results landing: the encounter task copies
     * the battle party back into the save (FieldBattleDTO_UpdateFieldSystem)
     * on its step AFTER the child returns, and reading at child-gone reported
     * the pre-battle party every time — three fights, three identical
     * outcomes, no exp anywhere. The task still running is the copy still
     * pending, so the report waits for it to finish. */
    if (fs != NULL && fs->task != NULL)
        return;
    s_scene = 0;
    s_saw_child = 0;
    printf("platrevamp: platinum battle ended\n");
    report_battle_outcome(fs, c);
    if (c != NULL
        && platrevamp_client_battle_state(c) == PLATREVAMP_BATTLE_ACTIVE)
        platrevamp_client_battle_run(c);
}
