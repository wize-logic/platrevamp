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

#include "../../../include/client.h"
#include "../../../include/idmap.h"

static int s_scene;
static int s_saw_child;

int platrevamp_encounter_scene_up(void)
{
    return s_scene;
}

static int seat_engine_party(SaveData *save, const platrevamp_party *p)
{
    Party *party;
    int i, n;

    if (save == NULL || p == NULL || !p->valid)
        return 0;
    party = SaveData_GetParty(save);
    Party_Init(party);
    n = 0;
    for (i = 0; i < p->count; i++) {
        u16 species = p->mon[i].species;
        int level = p->mon[i].level;

        if (species == 0 || p->mon[i].egg)
            continue;
        if (level < 1)
            level = 1;
        if (level > 100)
            level = 100;
        if (!Pokemon_GiveMonFromScript(HEAP_ID_FIELD2, save, species, (u8)level,
                                       0, 0, TERRAIN_MAX))
            continue;
        n++;
    }
    return n;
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
    s_scene = 0;
    s_saw_child = 0;
    printf("platrevamp: platinum battle ended\n");
    if (c != NULL
        && platrevamp_client_battle_state(c) == PLATREVAMP_BATTLE_ACTIVE)
        platrevamp_client_battle_run(c);
}
