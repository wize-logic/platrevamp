/* platrevamp_contest.c — starting a Super Contest without walking to Hearthome.
 *
 * The contest is the engine's and it is whole. `Contest_Init` builds the
 * four contestants, `FieldTask_InitRunContestTask` picks the field task
 * (contest.c:154) and the task runs the rounds out of overlays 17 and 22,
 * which this build compiles like every other overlay. A Sinnoh Super Contest
 * is three of them in a row -- the visual round, the dance round and the
 * acting round -- and the acting round is the whole of a Gen 3 contest, which
 * is why the "ordinary contest" a tester asks for is that round on its own.
 * Both are the same engine code under a different competition type
 * (constants/contests.h), so implementing one implemented the other.
 *
 * AND THE RETAIL WAY IN ALREADY WORKS. The Contest Hall lobby's own bytecode
 * asks the rank, asks the type, registers the Pokemon and calls the same
 * three script commands this file calls directly (res/field/scripts/
 * scripts_contests.s, Contests_StartContest), and this client's engine runs
 * that bytecode itself now. Nothing in an OFFICIAL or PRACTICE contest wants
 * the DS radio: `Contest_StartCommSync` and `Contest_IsSyncState` both return
 * immediately when `isLinkContest` is false. So this file is not a
 * reimplementation of the door. It is the debug menu's way past it, for a
 * character who has no badge, no ribbon and no reason to be in Hearthome yet.
 *
 * CONTEST_MODE_LINK is the one mode not offered. A link contest is four real
 * players over CommTiming, and this client's answer to "four real players"
 * is its own server, not the DS stack -- the same wire platrevamp_link.c already
 * carries a duel over. That is the next piece, and it is deliberately not
 * faked here: a link contest run against three engine-generated rivals would
 * look like it worked and be a lie about what the server is doing.
 *
 * WHAT THE CONTEST WRITES, AND WHO KEEPS IT. `Contest_EndContest` records the
 * placement in the save's contest records, puts a ribbon on the Pokemon that
 * won, and sets FLAG_CONTEST_MASTER_* on a Master-rank win. All three are kept
 * now, each by the wire that already suits it:
 *
 *   the flag     the script VM's own block, reported by platrevamp_script.c's
 *                shadow diff within half a second like any other progress
 *   the ribbon   a field of the monster record, seated by platrevamp_encounter.c
 *                and reported on the outcome op -- and not decoration: the
 *                party menu counts a monster's ribbons of the chosen type and
 *                refuses any rank above that count, so before this every
 *                character restarted at Normal rank however many they won
 *   the records  a whole save block, seated and diffed by
 *                platrevamp_save_blocks.c beside the fashion case and the poffins
 */

#include <stdio.h>
#include <string.h>

#include "constants/contests.h"
#include "constants/heap.h"
#include "constants/string.h"

#include "struct_defs/contest_player_mon_dto.h"

#include "field/field_system.h"
#include "chatot_cry.h"
#include "contest.h"
#include "field_system.h"
#include "field_task.h"
#include "heap.h"
#include "map_header.h"
#include "party.h"
#include "pokedex.h"
#include "pokemon.h"
#include "save_player.h"
#include "savedata.h"
#include "string_gf.h"
#include "system_flags.h"
#include "trainer_info.h"
#include "unk_020298BC.h"
#include "vars_flags.h"

#define CONTEST_HEAP HEAP_ID_FIELD2

typedef struct {
    Contest *contest;
    String *trainerName;
    u32 mapID;
} ContestRun;

enum {
    CONTEST_RUN_START = 0,
    CONTEST_RUN_FINISH,
};

int platrevamp_contest_party_count(FieldSystem *fs)
{
    Party *party;

    if (fs == NULL || fs->saveData == NULL)
        return 0;
    party = SaveData_GetParty(fs->saveData);
    if (party == NULL)
        return 0;
    return Party_GetCurrentCount(party);
}

/* Contest_Init copies this into a String of eight characters and String_Copy
 * asserts rather than truncates, so the name is bounded here rather than
 * taken from TrainerInfo_NameNewString -- whose own seven-glyph fallback
 * asserts on a save field with no terminator (platrevamp_union.c found that
 * one). A server name longer than a cartridge's is cut to a cartridge's. */
static String *bounded_trainer_name(const TrainerInfo *info)
{
    String *name = String_Init(TRAINER_NAME_LEN + 1, CONTEST_HEAP);

    if (name == NULL)
        return NULL;
    if (info != NULL && !TrainerInfo_HasNoName(info))
        String_CopyNumChars(name, TrainerInfo_Name(info), TRAINER_NAME_LEN);
    return name;
}

static BOOL contest_task(FieldTask *task)
{
    FieldSystem *fs = FieldTask_GetFieldSystem(task);
    ContestRun *run = FieldTask_GetEnv(task);

    switch (task->state) {
    case CONTEST_RUN_START:
        /* Pushes the engine's own contest task in front of this one; this
         * state machine resumes on the frame it returns. */
        task->state = CONTEST_RUN_FINISH;
        FieldTask_InitRunContestTask(task, run->contest);
        break;

    case CONTEST_RUN_FINISH:
        /* The script's own EndContest, in the same order: record it, then
         * free it (scrcmd_contests.c, ScrCmd_EndContest). */
        Contest_EndContest(run->contest, fs->saveData, run->mapID,
                           fs->journalEntry);
        Contest_Free(run->contest);
        if (run->trainerName != NULL)
            String_Free(run->trainerName);
        printf("platrevamp: contest finished\n");
        Heap_Free(run);
        return TRUE;
    }
    return FALSE;
}

/* `caller` is the field task this is being started FROM, or NULL. A task may
 * not be created while one is running (FieldSystem_CreateTask asserts on it),
 * so a caller that is a task gets the contest pushed in front of it and
 * resumes when the contest is over. */
int platrevamp_contest_start(FieldSystem *fs, FieldTask *caller, int rank,
                          int type, int competition, int slot)
{
    PlayerMonContestDTO dto;
    ContestRun *run;
    TrainerInfo *info;
    Party *party;
    Pokemon *mon;

    if (fs == NULL || fs->saveData == NULL || fs->location == NULL)
        return 0;
    if (!FieldSystem_IsRunningFieldMap(fs) || FieldSystem_HasChildProcess(fs))
        return 0;
    if (caller == NULL && fs->task != NULL)
        return 0;

    party = SaveData_GetParty(fs->saveData);
    if (party == NULL || slot < 0 || slot >= Party_GetCurrentCount(party)) {
        printf("platrevamp: contest — party slot %d is empty\n", slot + 1);
        return 0;
    }
    mon = Party_GetPokemonBySlotIndex(party, slot);
    if (mon == NULL)
        return 0;

    info = SaveData_GetTrainerInfo(fs->saveData);
    run = Heap_Alloc(CONTEST_HEAP, sizeof(ContestRun));
    if (run == NULL) {
        printf("platrevamp: contest would not allocate\n");
        return 0;
    }
    memset(run, 0, sizeof(*run));
    run->trainerName = bounded_trainer_name(info);
    if (run->trainerName == NULL) {
        Heap_Free(run);
        return 0;
    }
    run->mapID = MapHeader_GetMapLabelTextID(fs->location->mapHeaderID);

    memset(&dto, 0, sizeof dto);
    dto.contestType = (u8)type;
    dto.contestRank = (u8)rank;
    dto.competitionType = (u8)competition;
    dto.isGameCompleted =
        (u8)SystemFlag_CheckGameCompleted(SaveData_GetVarsFlags(fs->saveData));
    dto.isNatDexObtained =
        (u8)Pokedex_IsNationalDexObtained(SaveData_GetPokedex(fs->saveData));
    dto.monPartySlot = (u8)slot;
    dto.mon = mon;
    dto.trainerName = run->trainerName;
    dto.trainerInfo = info;
    dto.imageClips = SaveData_GetImageClips(fs->saveData);
    dto.options = SaveData_GetOptions(fs->saveData);
    dto.saveData = fs->saveData;
    dto.chatotCry = SaveData_GetChatotCry(fs->saveData);

    run->contest = Contest_Init(&dto);
    if (run->contest == NULL) {
        String_Free(run->trainerName);
        Heap_Free(run);
        printf("platrevamp: contest would not initialise\n");
        return 0;
    }

    if (caller != NULL)
        FieldTask_InitCall(caller, contest_task, run);
    else
        FieldSystem_CreateTask(fs, contest_task, run);
    printf("platrevamp: contest starting — rank %d, type %d, competition %d,"
           " slot %d\n", rank, type, competition, slot + 1);
    return 1;
}
