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
#include "constants/items.h"
#include "encounter.h"
#include "field/field_system.h"
#include "field_battle_data_transfer.h"
#include "field_system.h"
#include "heap.h"
#include "map_header.h"
#include "overlay006/wild_encounters.h"
#include "party.h"
#include "pokemon.h"
#include "save_player.h"
#include "savedata.h"
#include "trainer_info.h"
#include "unk_02054884.h"

#include "../../../include/charcode.h"
#include "../../../include/species_port.h"
#include "../../../include/client.h"
#include "../../../include/idmap.h"

/* platrevamp_moves.c: a move past Shadow Force is one only a fill serves. */
extern int platrevamp_move_served(unsigned move);

extern void platrevamp_script_gave_pokemon_named(int species, int level, int hp,
                                              const void *nick_charcodes); /* platrevamp_boot.c */
extern u32 platrevamp_mon_personality(s64 id, int nature); /* platrevamp_link.c */

/* Set when the engine consumed an item (platrevamp_bag.c) — the party may have
 * been healed by it; cleared by whichever report next carries the party. */
static int s_party_touched;

/* Settled frames an outcome this side cannot name yet is held for. Naming one
 * costs a grant and the containers that answer it, which is a round trip; a
 * party still unnameable after that is one no grant can name either, and
 * holding the errand for ever would hide that instead of saying it. */
#define OUTCOME_HELD_MAX 600
/* A reconcile pass reads all 540 PC slots, so the ask that resolves the hold
 * is paced rather than repeated every settled frame. */
#define OUTCOME_ASK_EVERY 60
static int s_outcome_held;

static int s_scene;
static int s_saw_child;

/* Which server monster each seated engine slot is, so the outcome of a fight
 * can be written back onto the record it belongs to. Sparse server slots
 * (eggs, untranslatable species) are skipped at seat time, so engine slot i
 * is NOT server slot i and the id is the only honest key. */
static s64 s_slot_id[PLATREVAMP_PARTY_MAX];
static int s_slots;

/* The mirror the seated party was built from, and whether there has been a
 * seat at all. The pair answers which half holds the newer party: while these
 * match the mirror as it now stands, nothing has arrived from the server that
 * the engine has not been given, so the ENGINE is the live copy -- a fight's
 * damage, a potion, a level-up are all in it and in nothing else. The moment
 * the server sends a container these stop matching, and the mirror is the
 * newer half until the next settled frame reseats. */
static platrevamp_party s_seated_from;
static int s_seated;

int platrevamp_encounter_scene_up(void)
{
    return s_scene;
}

/* The met date, out of the record's unix seconds. Days are turned into a civil
 * date here rather than handed to the C library: `time()` inside this binary is
 * the DS network stack's and not libc's, and a date routine sat
 * next to it is not worth the doubt. This is the usual days-to-civil shift --
 * March-based year, so the leap day is the last day of it and no month table is
 * needed. Year is what the engine stores: 2000-based, one byte. */
static void met_date_of(s32 unix_seconds, u8 *year, u8 *month, u8 *day)
{
    long z = (long)(unix_seconds / 86400) + 719468;
    long era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned long doe = (unsigned long)(z - era * 146097);
    unsigned long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long y = (long)yoe + era * 400;
    unsigned long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned long mp = (5 * doy + 2) / 153;
    unsigned long d = doy - (153 * mp + 2) / 5 + 1;
    unsigned long mth = mp < 10 ? mp + 3 : mp - 9;

    if (mth <= 2)
        y++;
    y -= 2000;
    if (y < 0)
        y = 0;
    if (y > 255)
        y = 255;
    *year = (u8)y;
    *month = (u8)mth;
    *day = (u8)d;
}

/* Build one seated party monster from one server record.
 *
 * WHY NOT Pokemon_GiveMonFromScript, WHICH THIS USED TO CALL. That door is a
 * script's "here, have a Bidoof": it rolls a personality and rolls IVs
 * (Pokemon_InitWith with INIT_IVS_RANDOM), because a script has no monster in
 * mind. We do -- the record on the wire carries the nature, all six IVs and
 * all six EVs (game.c read_monster), and those three are the inputs the HP
 * stat is computed from at BOTH ends: the server's StatCalculator and the
 * engine's Pokemon_CalcLevelAndStats run the same arithmetic. Rolling them
 * meant the engine's MAX_HP belonged to a different monster of the same
 * species and level -- so the party strip's "43 / 51" had a denominator
 * nobody owned, the seat clamped the record's HP down to that wrong maximum,
 * and the outcome report wrote the clamped value back to the server. A
 * monster at full health lost HP every time the party was reseated.
 *
 * Everything else stays what GiveMonFromScript did: the same catch data off
 * the player's own TrainerInfo (which is what keeps a seated monster the
 * player's own and so obedient), the same Poke Ball, the same met terrain.
 * Its SaveData_UpdateCatchRecords is deliberately not repeated -- a reseat is
 * not a catch, and counting one on every server push was never right.
 *
 * WHERE AND WHEN IT WAS CAUGHT ARE THE RECORD'S, not this moment's. Retail's
 * catch path passes the map's label and the RTC's date, and both are right
 * there and both are wrong here: the map is the one the player is standing on
 * now, and the date is today. Since the party is rebuilt from the server at
 * every join, that made every Pokemon anyone had ever caught say it was met
 * today, in the Mystery Zone -- the location a zero met-location prints,
 * because retail has one for "nowhere this game knows". So the record carries
 * both across (client.h, platrevamp_party_mon), and a record that carries neither
 * still gets the honest zero rather than a place the monster was never in.
 *
 * The shiny bit is the one field of the record still not expressed. Gen 4 has
 * no shiny flag -- it is a function of the personality and the OT id -- and
 * here the personality is spoken for by the nature and the OT id has to stay
 * the player's. The link seat (platrevamp_link.c), whose monsters are nobody's,
 * spends the OT id on it instead. */
/* A record whose species this build's tables cannot hold is not seated, and
 * the refusal says so once per species per run and names the cure. Without
 * this the seat walked pl_personal, the icon table and the name bank with an
 * id past their end and the heap died -- the 2026-08-31 Windows crash, an
 * install with an empty mods folder meeting a Gen 5 party. Any client without
 * the imports fill meets the same monster in a trade or a link battle. */
int platrevamp_species_seat_live(int wire)
{
    static u8 said[(MMO_SPECIES_MAX + 8) / 8];

    if (mmo_species_port_live(mmo_species_port_engine_id(wire)))
        return 1;
    if (wire >= 0 && wire <= MMO_SPECIES_MAX
            && !(said[wire >> 3] & (u8)(1u << (wire & 7)))) {
        said[wire >> 3] |= (u8)(1u << (wire & 7));
        printf("platrevamp: species %d is past this build's tables (species to"
               " %d); not seated -- fill mods/imports and list it in `mods`\n",
               wire, mmo_species_port_max());
    }
    return 0;
}

int platrevamp_seat_build_mon(Pokemon *mon, SaveData *save,
                           const platrevamp_party_mon *m)
{
    int level = m->level;
    int met_location = 0;
    int s;

    if (level < 1)
        level = 1;
    if (level > 100)
        level = 100;

    if (!platrevamp_species_seat_live(m->species))
        return 0;

    Pokemon_Init(mon);
    /* Victini and Snivy are 650 and 651 inside the engine (species_port.h). */
    Pokemon_InitWith(mon, (u16)mmo_species_port_engine_id(m->species), level,
                     INIT_IVS_RANDOM, TRUE,
                     platrevamp_mon_personality(m->id, m->nature), OTID_NOT_SET,
                     0);
    /* The engine keeps a location LABEL, not a map: several headers share one
     * name, and the summary screen prints the label's string. A record with no
     * place keeps 0, which is the label retail itself shows as Mystery Zone. */
    if (m->caught_map_header >= 0)
        met_location = (int)MapHeader_GetMapLabelTextID(
            (enum MapHeaderID)m->caught_map_header);
    Pokemon_SetCatchData(mon, SaveData_GetTrainerInfo(save), ITEM_POKE_BALL,
                         met_location, TERRAIN_MAX, HEAP_ID_FIELD2);
    /* SetCatchData stamped the RTC's own date on the way through, which is
     * today for a monster caught in March. The record's timestamp is the one
     * that means something; a record without one keeps what it stamped. */
    if (m->caught_at > 0) {
        u8 y, mo, d;

        met_date_of(m->caught_at, &y, &mo, &d);
        Pokemon_SetValue(mon, MON_DATA_MET_YEAR, &y);
        Pokemon_SetValue(mon, MON_DATA_MET_MONTH, &mo);
        Pokemon_SetValue(mon, MON_DATA_MET_DAY, &d);
    }

    /* The record's own progress, not a fresh roll: the fight this party is
     * being built for adds experience ON TOP of what the server holds, and a
     * mon rebuilt at the bottom of its level forgot every fight before this
     * one. Same for the moveset a level-up chose and the HP the last fight
     * left. */
    if (m->xp > 0) {
        u32 exp = (u32)m->xp;
        Pokemon_SetValue(mon, MON_DATA_EXPERIENCE, &exp);
    }
    for (s = 0; s < 6; s++) {
        u32 iv = m->iv[s] > 31 ? 31 : m->iv[s];
        u32 ev = m->ev[s];

        Pokemon_SetValue(mon, MON_DATA_HP_IV + s, &iv);
        Pokemon_SetValue(mon, MON_DATA_HP_EV + s, &ev);
    }
    /* The contest half of the record, and the ribbons are the load-bearing
     * part of it: the party menu counts the ribbons a monster holds of the
     * chosen contest type and refuses any rank above that count, so a monster
     * seated without them can only ever enter Normal rank however many
     * contests it has won. The conditions and sheen are what the visual and
     * dance rounds score on. All twenty ribbon bits are written rather than
     * only the set ones -- Pokemon_Init above left them clear, so this says
     * the same thing either way, and it says it without depending on that. */
    for (s = 0; s < MMO_MON_CONDITIONS; s++) {
        u8 cond = m->cond[s];

        Pokemon_SetValue(mon, MON_DATA_COOL + s, &cond);
    }
    {
        u8 sheen = m->sheen;

        Pokemon_SetValue(mon, MON_DATA_SHEEN, &sheen);
    }
    for (s = 0; s < MMO_MON_CONDITIONS * MMO_MON_RIBBON_RANKS; s++) {
        u8 on = (u8)((m->ribbons_super >> s) & 1);

        Pokemon_SetValue(mon, MON_DATA_SUPER_COOL_RIBBON + s, &on);
    }
    /* A move past Shadow Force is one only a fill serves; without one the
     * slot stays empty rather than indexing past six archives. */
    for (s = 0; s < 4; s++) {
        if (m->move[s] != 0 && platrevamp_move_served(m->move[s])) {
            Pokemon_ResetMoveSlot(mon, m->move[s], (u8)s);
            if (m->move_pp[s] != 0) {
                u8 pp = m->move_pp[s];
                Pokemon_SetValue(mon, MON_DATA_MOVE1_PP + s, &pp);
            }
        }
    }
    /* The name its trainer typed. The record carried it all along (the
     * database showed DEDE); this seat just never wrote it, so every screen
     * fell back to the species name. AND_FLAG also sets hasNickname by
     * comparing against the species name, which is what the summary screen
     * shows the name from. */
    if (m->nickname[0] != '\0') {
        mmo_charcode nick[MON_NAME_LEN + 4];
        size_t k;

        for (k = 0; k < (size_t)(MON_NAME_LEN + 4); k++)
            nick[k] = MMO_CHAR_EOS;
        mmo_utf8_to_charcode(m->nickname, nick, MON_NAME_LEN + 1);
        Pokemon_SetValue(mon, MON_DATA_NICKNAME_AND_FLAG, nick);
    }

    /* Last, over the experience and the IVs and EVs above, because every one
     * of them moves a stat. Then the HP: the stat calculation writes a full
     * bar, and the record's own current HP is what the overworld starts from.
     * The clamp is a floor under a record the server and the engine somehow
     * disagree about, not the everyday path -- with the record's own IVs and
     * EVs seated above, the two maximums are the same number. */
    Pokemon_CalcLevelAndStats(mon);
    if (m->hp >= 0) {
        u32 maxhp = Pokemon_GetValue(mon, MON_DATA_MAX_HP, NULL);
        u16 hp = (u16)(m->hp > (int)maxhp ? (int)maxhp : m->hp);
        Pokemon_SetValue(mon, MON_DATA_HP, &hp);
    }
    return 1;
}

static int seat_engine_party(SaveData *save, const platrevamp_party *p)
{
    Party *party;
    Pokemon *mon;
    int i, n;

    if (save == NULL || p == NULL || !p->valid)
        return 0;
    {
        extern void platrevamp_pc_track_reset_container(int cont);
        platrevamp_pc_track_reset_container(PLATREVAMP_CONTAINER_PARTY);
    }
    party = SaveData_GetParty(save);
    Party_Init(party);
    mon = Pokemon_New(HEAP_ID_FIELD2);
    if (mon == NULL)
        return 0;
    n = 0;
    for (i = 0; i < p->count; i++) {
        const platrevamp_party_mon *m = &p->mon[i];

        if (m->species == 0 || m->egg)
            continue;
        if (!platrevamp_seat_build_mon(mon, save, m))
            continue;
        if (!Party_AddPokemon(party, mon))
            continue;
        if (n < PLATREVAMP_PARTY_MAX) {
            s_slot_id[n] = m->id;
            {
                extern void platrevamp_pc_track(u32 pid, s64 id, int cont, int slot);
                platrevamp_pc_track(Pokemon_GetValue(mon, MON_DATA_PERSONALITY, NULL),
                                 m->id, PLATREVAMP_CONTAINER_PARTY, n);
            }
        }
        n++;
    }
    Heap_Free(mon);
    s_slots = n > PLATREVAMP_PARTY_MAX ? PLATREVAMP_PARTY_MAX : n;
    /* What this seat was built from, so the window can tell which half of the
     * pair holds the newer party (platrevamp_party_seat_is_current). */
    s_seated_from = *p;
    s_seated = 1;
    return n;
}

/* Which engine party slot holds server monster `id`, or -1 for one the engine
 * is not holding. The seat skips eggs and species this client cannot draw, so
 * engine slot i is not server slot i (see s_slot_id above) and anything
 * pairing the two by index reads a neighbour's numbers: one egg in the first
 * slot shifted every card after it by one. */
int platrevamp_party_engine_slot(s64 id)
{
    int i;

    if (id == 0)
        return -1;
    for (i = 0; i < s_slots; i++)
        if (s_slot_id[i] == id)
            return i;
    return -1;
}

/* Whether the seated party was built from the mirror as it now stands -- that
 * is, whether the engine is the live copy of these monsters. See s_seated. */
int platrevamp_party_seat_is_current(const platrevamp_client *c)
{
    const platrevamp_party *p;

    if (!s_seated || c == NULL)
        return 0;
    p = platrevamp_client_party(c);
    if (p == NULL || !p->valid)
        return 0;
    return memcmp(&s_seated_from, p, sizeof s_seated_from) == 0;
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
 * which is what the first wild fights did.
 *
 * 1 when the party went out, or when there was never anything owed; 0 when
 * this side is holding a fight it cannot name yet, and the caller must keep
 * the errand rather than drop it. */
static int report_battle_outcome(FieldSystem *fs, platrevamp_client *c)
{
    mmo_battle_mon_outcome out[PLATREVAMP_PARTY_MAX];
    Party *party;
    Pokemon *mon;
    const char *why;
    int i, s, n = 0;

    if (fs == NULL || fs->saveData == NULL || c == NULL)
        return 1; /* nobody to tell: nothing is owed */
    party = SaveData_GetParty(fs->saveData);
    if (Party_GetCurrentCount(party) == 0)
        return 1; /* an empty party has no outcome to carry */
    /* No slot carries a server id, so nothing has seated this party yet — a
     * starter granted mid-scene and fought in the same scene is the case, and
     * the fight was thrown away here. The identity table knows a monster the
     * seat never covered, so ask it before giving up on the level-ups. */
    if (s_slots <= 0)
        platrevamp_party_rebind(fs);
    /* A slot the identity table still cannot name, named from the record
     * instead. The table is built by a seat and only by a seat, so a gift the
     * script handed over mid-scene is in no table until the field settles —
     * and the settle that would build one is also the settle that rebuilds the
     * party, which is the fight gone. The mirror is the same monsters in the
     * same order (the record IS what the script just gave), so the record
     * standing in a slot names it: only where the two agree on how many they
     * hold, only for a slot with no id, and only where the species matches. */
    {
        const platrevamp_party *p = platrevamp_client_party(c);
        int live = 0, k, j;

        if (p != NULL && p->valid) {
            for (k = 0; k < p->count; k++)
                if (p->mon[k].species != 0 && !p->mon[k].egg)
                    live++;
            for (k = 0, j = 0; k < p->count && j < s_slots; k++) {
                if (p->mon[k].species == 0 || p->mon[k].egg)
                    continue;
                if (live == s_slots && s_slot_id[j] == 0) {
                    Pokemon *held = Party_GetPokemonBySlotIndex(party, j);

                    if (held != NULL
                        && (u16)Pokemon_GetValue(held, MON_DATA_SPECIES, NULL)
                               == (u16)mmo_species_port_engine_id(p->mon[k].species))
                        s_slot_id[j] = p->mon[k].id;
                }
                j++;
            }
        }
    }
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
        /* What a contest or a poffin left behind. Read on every report, not
         * only after a contest: this side cannot tell which scene ran, and
         * sending the values the engine currently holds is right for both --
         * a fight leaves them exactly as they were seated. */
        for (s = 0; s < MMO_MON_CONDITIONS; s++)
            out[n].cond[s] = (u8)Pokemon_GetValue(mon, MON_DATA_COOL + s, NULL);
        out[n].sheen = (u8)Pokemon_GetValue(mon, MON_DATA_SHEEN, NULL);
        out[n].ribbons_super = 0;
        for (s = 0; s < MMO_MON_CONDITIONS * MMO_MON_RIBBON_RANKS; s++) {
            if (Pokemon_GetValue(mon, MON_DATA_SUPER_COOL_RIBBON + s, NULL))
                out[n].ribbons_super |= (u64)1 << s;
        }
        n++;
    }
    if (n == 0)
        return 0; /* held, not sent — the caller keeps the errand */
    /* An in-battle item marks the party touched too; this report covers it,
     * so the touched pass afterwards must not send the same rows again. */
    s_party_touched = 0;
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
    return 1;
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
    if (species != 0 && !mmo_species_port_live((int)species)) {
        species = 0;
        why = "species past this build's tables; fill mods/imports";
    }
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
    extern void platrevamp_pc_request_reconcile(void); /* platrevamp_pc.c */

    if (!s_party_touched || s_scene)
        return;
    if (fs == NULL || fs->task != NULL || !FieldSystem_IsRunningFieldMap(fs)
        || FieldSystem_HasChildProcess(fs))
        return;
    if (report_battle_outcome(fs, c)) {
        /* Discharged: sent, or there was nothing owed — an empty party and a
         * session that is not up both answer that way, and both must clear
         * the flag or every settled frame asks the same question again. */
        s_party_touched = 0;
        s_outcome_held = 0;
        return;
    }
    /* Held, not dropped. The errand IS the fight — the exp and the level-ups
     * — and clearing the flag on a pass that said nothing threw a rival
     * battle's level away with no line anywhere to say so. The reconcile's
     * grant pass is what names a monster the seat never covered, and it grants
     * one at the level the engine is holding, so ask for a pass and try again
     * on the next settled frame. */
    if (s_outcome_held % OUTCOME_ASK_EVERY == 0)
        platrevamp_pc_request_reconcile();
    if (++s_outcome_held >= OUTCOME_HELD_MAX) {
        printf("platrevamp: no party record this side can name after %d settled"
               " frames — the last fight's outcome is dropped\n",
               OUTCOME_HELD_MAX);
        s_party_touched = 0;
        s_outcome_held = 0;
    }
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
    const platrevamp_party *p;

    if (fs == NULL || fs->saveData == NULL || c == NULL || s_scene)
        return;
    /* Emitted container moves are still round-tripping; a reseat now would
     * pull the box screen's arrangement out from under the report of it. */
    if (platrevamp_pc_moves_in_flight())
        return;
    if (fs->task != NULL || !FieldSystem_IsRunningFieldMap(fs)
        || FieldSystem_HasChildProcess(fs)) {
        /* A child process over a running field is a battle or a menu, and
         * either can move the party: the exp and the level-ups a fight just
         * produced, a potion drunk in the bag, a slot reordered. From here
         * until a report carries it, the ENGINE holds the newer party and the
         * mirror is behind — remember that, so the seat below cannot undo it. */
        if (FieldSystem_IsRunningFieldMap(fs) && FieldSystem_HasChildProcess(fs))
            platrevamp_party_mark_touched();
        return;
    }
    /* The seat rebuilds every member from the mirror, so running it over a
     * fight the server has not been told about throws that fight away and the
     * report that follows echoes the record back at itself: a level-up shown
     * in the battle and gone by the overworld, and nothing of the party ever
     * durable. The report runs before this on the same frame, so an errand
     * still standing here is one that could not be carried — wait for it. */
    if (s_party_touched)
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
        if (s_seated && memcmp(&s_seated_from, p, sizeof s_seated_from) == 0
            && Party_GetCurrentCount(SaveData_GetParty(fs->saveData)) == want)
            return;
    }
    /* The seat records what it was built from, so there is nothing to note
     * here: a seat that fails leaves the pair as it was and this asks again
     * on the next settled frame. */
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
    /* A pass that could not name the party is not a fight that did not
     * happen: mark it and let the settled frames carry it, the same way a
     * scene's end does. */
    if (!report_battle_outcome(fs, c))
        platrevamp_party_mark_touched();
    if (c != NULL
        && platrevamp_client_battle_state(c) == PLATREVAMP_BATTLE_ACTIVE)
        platrevamp_client_battle_run(c);
}
