/* platrevamp_offline.c — carrying a session out to the offline row.
 *
 * A session's party, bag, money, badges, flags and tile are the server's. They
 * are seated into the engine's RAM save on the way in, so the whole of what
 * the player has IS already in a SaveData -- what a session has never had is a
 * file, because platrevamp_save.c drops PC_SAVE before the backup chip is first
 * asked for and the port then has nowhere to write.
 *
 * So the export is not a converter. It is the engine's own save, run once, out
 * to a file name the front door handed us: SaveData_Save writes the RAM save
 * into the backup chip exactly as an in-game save does, and pc_card_backup_sync
 * puts the chip on disk. The launcher adopts what lands there as the offline
 * save (launch_plan.c, mmo_launch_export_adopt) and PLAY OFFLINE plays it.
 *
 * WHAT A SAVE FROM THE FIELD NEEDS FIRST is not obvious and was not guessed:
 * FieldSystem_Save syncs the live map objects into the save and copies the
 * avatar's position into the saved location, and a save with no saved map
 * objects has no player object to load -- the port's own lab says so, and says
 * it was measured by splicing that one page from a played save into a lab save
 * (pc/src/pc_lab.c). The same three questions it asks about the field being
 * settled are asked here, for the same reason: FieldSystem_SaveObjects
 * recomputes every object's height through the terrain collision manager, so a
 * save taken while a map change is in flight reaches that with no terrain.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "field/field_system.h"

#include "constants/species.h"

#include "field_overworld_state.h"
#include "field_system.h"
#include "journal.h"
#include "location.h"
#include "party.h"
#include "play_time.h"
#include "player_avatar.h"
#include "pokedex.h"
#include "pokemon.h"
#include "save_player.h"
#include "savedata.h"
#include "system_vars.h"
#include "trainer_info.h"
#include "system_flags.h"
#include "applications/poketch/poketch_system.h"
#include "overlay005/field_poketch.h"

#include "../../../include/client.h"
#include "../../../include/offline_chain.h"
#include "../../../include/platform.h"

/* The port's one supported accessor for the live field system; NULL when no
 * map is loaded. */
extern FieldSystem *pc_lab_field_system(void);

/* pc/src/pc_card_rom.c: put the backup image on disk now rather than after the
 * write burst settles. Not in a header -- the port declares it in its own
 * translation unit and the exit path calls it the same way. */
extern void pc_card_backup_sync(void);

/* platrevamp_boot.c: below ground the tile is a cavern the server never hears
 * about, generated on this client. A save taken there would resume into it
 * with no server behind it. */
extern int platrevamp_underground_active(void);

/* platrevamp_boot.c: the one absolute writer of the engine's money. A SetMoney
 * outside it is refused, which is what keeps the server the owner of a
 * session's wallet. */
extern void platrevamp_seat_trainer_money(TrainerInfo *info, s32 money);

/* platrevamp_import.c: the server's one sentence about a blob this client sent,
 * in the player's words. The offline copy is the third blob up that channel
 * and is answered the same way. */
extern void platrevamp_import_print_answer(const platrevamp_import_answer *a);

/* Where the front door wants the image. Empty for a fused binary started by
 * hand, which has no launcher to adopt one. */
static const char *export_target(void)
{
    const char *at = getenv("PLATREVAMP_EXPORT");

    return (at != NULL && at[0] != '\0') ? at : NULL;
}

/* "The field is standing still and nothing is on top of it", the port's lab's
 * own three questions. An idle task pointer alone is not enough: an
 * application on top of the field map leaves fs->task NULL the whole time it
 * runs, and HasChildProcess is the one that sees it. */
static int field_settled(FieldSystem *fs)
{
    return fs != NULL
        && fs->task == NULL
        && FieldSystem_IsRunningFieldMap(fs)
        && !FieldSystem_HasChildProcess(fs)
        /* The two the save reads straight out below. A running field map has
         * both, but this is the last thing a session does and a null here
         * would end it with a fault instead of a file. */
        && fs->location != NULL
        && fs->playerAvatar != NULL;
}

/*
 * THE JOURNAL, AND WHY AN EXPORT WITHOUT THIS HANGS THE GAME IT WROTE.
 *
 * `FieldTask_LoadSavedGameMap` -- the task CONTINUE runs -- asks
 * `Journal_CheckOpenOnContinue` before it loads anything, and opens the
 * journal application when the player has a journal whose newest page is two
 * or more days old. A page that was never written reads as year 0 month 0,
 * which is every day old, so the app opens on a page with nothing in it and
 * never closes: the task sits in its state 4 for ever, the avatar is never
 * built, and the picture is a blank notepad. Measured 2026-09-04, headless,
 * on the first image this exported: 3000 frames of one identical PNG, task
 * function FieldTask_LoadSavedGameMap, `IsRunningFieldMap` 0, avatar NULL.
 *
 * A session gets there because it never runs that task. The engine stamps the
 * page from `sub_02053494` on every map load, and a seated field skips the
 * whole path, so the journal a session hands over is the blank one. This is
 * the engine's own line, run once for the map being left -- the same shape of
 * repair as the map objects above, and for the same reason: a save from a
 * field has to be the save the field would have made.
 */
static void stamp_journal(SaveData *save, int mapHeaderID)
{
    JournalEntry *page;
    void *title;

    page = Journal_GetSavedPage(SaveData_GetJournal(save),
                                SystemFlag_HandleJournalAcquired(
                                    SaveData_GetVarsFlags(save),
                                    HANDLE_FLAG_CHECK));
    if (page == NULL)
        return; /* no journal in this story yet; nothing opens on continue */
    title = JournalEntry_CreateTitle((u16)mapHeaderID, HEAP_ID_FIELD2);
    if (title == NULL)
        return;
    JournalEntry_SaveData(page, title, JOURNAL_TITLE); /* frees `title` */
}

/*
 * THE OTHER PROMISE A SEATED STORY MAKES AND A SESSION NEVER KEEPS.
 *
 * The same task, one state later, asks
 * `SystemFlag_CheckCommunicationClubAccessible`. That flag is not a permission
 * -- nothing else in the game reads it -- it is a one-shot instruction saying
 * "resume at the saved special location rather than where the save says", and
 * the engine clears it the moment it obeys it. Whoever sets it writes the
 * location in the same breath (`BattleTower_SetCommunicationClubAccessible`
 * does both lines together).
 *
 * A session's story is seated rather than played, and a cleared story sets the
 * flag (`clear_game.c`), so the flag arrives with a special location that is
 * still all zeroes. Continue then replaces the player's location with it and
 * looks up warp 0 of map header 0, which does not exist: a null return
 * dereferenced in `FieldMapChange_SetNewLocation`. Measured 2026-09-04 --
 * signal 11 at that instruction, from `FieldTask_LoadSavedGameMap`.
 *
 * So the export takes the instruction back. Writing the special location to
 * where the player stands would work too and was rejected: it says the same
 * thing twice, and the copy would lose the facing direction the line above
 * just wrote (the engine's own setter passes 0 for it).
 */
static void drop_pending_special_location(SaveData *save)
{
    VarsFlags *varsFlags = SaveData_GetVarsFlags(save);

    if (SystemFlag_CheckCommunicationClubAccessible(varsFlags))
        SystemFlag_ClearCommunicationClubAccessible(varsFlags);
}

/*
 * THE START MENU'S PARTY AND POKEDEX ROWS, WHICH A SEATED STORY NEVER EARNED.
 *
 * Offline the engine's own start menu is the only way to the party and the
 * Pokedex, and it hides those two rows until the story has handed them over:
 * `SystemVars_GetPlayerStarter` is SPECIES_NONE until the lake scene and
 * `Pokedex_IsObtained` is false until Rowan's lab (start_menu.c). Online
 * neither is asked -- the window's bar carries both screens -- so a character
 * whose Pokemon came any other way than the lake (a gift, a trade, the
 * developer's /party) reaches the offline row with a party and a menu that
 * cannot show it. Measured 2026-09-09 on a headless export: BAG, the card,
 * SAVE, OPTIONS, EXIT, and a Bidoof nobody could open.
 *
 * A cartridge never writes this state: a party without a starter does not
 * happen there. So the export says what the story would have said, and no
 * more than that -- the lead is the starter when there is a lead and no
 * starter yet, and the dex is obtained when there is a party to fill it. A
 * save with no Pokemon is left exactly as it is, because that one IS a state
 * the cartridge writes, and NEW GAME's menu is right for it.
 */
static void unlock_menu_rows(SaveData *save)
{
    Party *party = SaveData_GetParty(save);
    VarsFlags *varsFlags = SaveData_GetVarsFlags(save);
    Pokedex *dex = SaveData_GetPokedex(save);
    Pokemon *lead;

    if (party == NULL || Party_GetCurrentCount(party) <= 0)
        return;
    if (varsFlags != NULL
        && SystemVars_GetPlayerStarter(varsFlags) == SPECIES_NONE) {
        lead = Party_GetPokemonBySlotIndex(party, 0);
        if (lead != NULL) {
            u16 species = (u16)Pokemon_GetValue(lead, MON_DATA_SPECIES, NULL);

            if (species != SPECIES_NONE) {
                SystemVars_SetPlayerStarter(varsFlags, species);
                printf("platrevamp: the offline copy names species %d as the"
                       " starter, so the menu shows the party\n", species);
            }
        }
    }
    if (dex != NULL && !Pokedex_IsObtained(dex)) {
        Pokedex_ObtainPokedex(dex);
        printf("platrevamp: the offline copy has the Pokedex, so the menu shows"
               " it\n");
    }
}

/* Not zero when the file is there and holds something. The chip is written
 * through a temporary and renamed, so a name that exists holds a whole image;
 * this is the check that the write happened at all. */
static int file_written(const char *path)
{
    long n = -1;
    FILE *f = fopen(path, "rb");

    if (f == NULL)
        return 0;
    if (fseek(f, 0, SEEK_END) == 0)
        n = ftell(f);
    fclose(f);
    return n > 0;
}

/*
 * Write the seated image out and say beside it that the player asked for it.
 * 0 on success; -1 with a line saying which step refused, because a session
 * that is about to end on this is not the place for a silent no. The caller
 * has already made sure the field is standing still.
 *
 * `character` names whose session this was, for the record the launcher writes.
 * It may be NULL or empty; the marker simply carries no name then.
 */
static int export_now(const char *character)
{
    const char *at = export_target();
    char mark[512];
    FieldSystem *fs;
    FILE *f;
    int result;

    if (at == NULL) {
        printf("platrevamp: this game was not started with anywhere to save an"
               " offline copy\n");
        return -1;
    }
    if (platrevamp_underground_active()) {
        printf("platrevamp: not saving an offline copy from the Underground --"
               " the cavern is this client's own and has no surface tile\n");
        return -1;
    }
    fs = pc_lab_field_system();
    if (fs == NULL)
        return -1;

    /* The engine's own before-a-save work, in the engine's own order. */
    FieldSystem_SaveObjects(fs);
    FieldSystem_SendPoketchEvent(fs, POKETCH_EVENT_SAVE, 0);
    fs->location->x = PlayerAvatar_GetXPos(fs->playerAvatar);
    fs->location->z = PlayerAvatar_GetZPos(fs->playerAvatar);
    fs->location->warpId = WARP_ID_NONE;
    fs->location->faceDirection = PlayerAvatar_GetFacingDir(fs->playerAvatar);
    stamp_journal(fs->saveData, (int)fs->location->mapHeaderID);
    drop_pending_special_location(fs->saveData);
    unlock_menu_rows(fs->saveData);

    /*
     * THE WALLET THIS IMAGE KEEPS IS THE OFFLINE GAME'S, NOT THIS SESSION'S.
     *
     * A session's money is the server's, and the two homes keep separate ones:
     * the import door drops a save's wallet so an edited file cannot spend on
     * anybody else's game, and this is the same door the other way round. Left
     * alone, every "continue offline" would pour the online wallet into the
     * offline game and leave it with no economy of its own.
     *
     * The front door works out which number that is and passes it here
     * (launch_plan.c, offline_wallet); it says nothing when it cannot tell, and
     * then this leaves the image with what it has. Put back straight after the
     * write, because the session may go on: the save is a picture of the
     * character, not the end of it.
     */
    {
        const char *wallet = getenv("PLATREVAMP_EXPORT_MONEY");
        TrainerInfo *info = SaveData_GetTrainerInfo(fs->saveData);
        u32 live = 0;
        int swapped = 0;

        if (wallet != NULL && wallet[0] != '\0' && info != NULL) {
            live = TrainerInfo_Money(info);
            platrevamp_seat_trainer_money(info, (s32)strtol(wallet, NULL, 10));
            swapped = 1;
        }
        result = SaveData_Save(fs->saveData);
        if (swapped)
            platrevamp_seat_trainer_money(info, (s32)live);
    }
    if (result != SAVE_RESULT_OK) {
        printf("platrevamp: the offline copy could not be written (save result"
               " %d)\n", result);
        return -1;
    }
    /* The port defers the file write until the burst settles, and this run is
     * about to end: ask for it now so the answer below is about a file. */
    pc_card_backup_sync();
    if (!file_written(at)) {
        printf("platrevamp: the offline copy did not reach %s\n", at);
        return -1;
    }

    /*
     * THE MARKER IS SEPARATE FROM THE IMAGE, and that is the point of it. A
     * script inside the session that saves writes the same file (the Contest
     * Hall and the Battle Tower both do), so the image alone says nothing
     * about what the player wanted. Only this row writes the marker, and the
     * launcher adopts nothing without one.
     */
    snprintf(mark, sizeof mark, "%s.ok", at);
    f = fopen(mark, "wb");
    if (f == NULL) {
        printf("platrevamp: the offline copy could not be marked at %s\n", mark);
        return -1;
    }
    if (character != NULL && character[0] != '\0')
        fprintf(f, "character %s\n", character);
    /*
     * What this session's clock read at the moment the image was written. The
     * front door compares it against the offline save's own to say which side
     * is newer before either overwrites the other, and only this side can read
     * it: the launcher has no Gen 4 save parser and is not getting one.
     */
    {
        PlayTime *pt = SaveData_GetPlayTime(fs->saveData);

        if (pt != NULL)
            fprintf(f, "play-time %d\n",
                    (int)PlayTime_GetHours(pt) * 3600
                        + (int)PlayTime_GetMinutes(pt) * 60
                        + (int)PlayTime_GetSeconds(pt));
    }
    if (fclose(f) != 0) {
        printf("platrevamp: the offline copy could not be marked at %s\n", mark);
        return -1;
    }
    printf("platrevamp: saved for offline play: %s\n", at);
    return 0;
}

/*
 * THE PRESS IS HELD, NOT REFUSED. A map change, a dialog or an application on
 * top of the field leaves the field unsettled for a second or two at a time,
 * and a save taken there reaches the terrain collision manager with no terrain
 * loaded -- so the export cannot simply run when it is asked. Refusing instead
 * reads as a broken button: the guest says why in its log and the player, who
 * cannot see it, watches nothing happen. So the ask is remembered and taken
 * the first frame the field is standing still, the same way the window's other
 * screens are; a wait that goes nowhere is given up on out loud rather than
 * held for ever, and the player may simply press again.
 */
#define EXPORT_HOLD_SECONDS 5

/* How long the session waits for the server to say what it did with the copy
 * before leaving anyway. The copy on disk is the player's whether or not the
 * server kept one, so this is only so the log says which. */
#define EXPORT_ANSWER_SECONDS 3

static int s_want;
static long s_want_at;
static char s_want_who[32];
static int s_sent;
static long s_sent_at;

/* The image the export just wrote, whole. NULL with a line when it will not
 * read; the file is the port's own write and is not touched. */
static u8 *read_image(const char *path, size_t *n)
{
    FILE *f = fopen(path, "rb");
    long size;
    u8 *buf;

    *n = 0;
    if (f == NULL)
        return NULL;
    if (fseek(f, 0, SEEK_END) != 0 || (size = ftell(f)) <= 0 ||
        (unsigned long)size > MMO_EXPORT_IMAGE_MAX_BYTES ||
        fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return NULL;
    }
    buf = (u8 *)malloc((size_t)size);
    if (buf == NULL) {
        fclose(f);
        return NULL;
    }
    if (fread(buf, 1, (size_t)size, f) != (size_t)size) {
        fclose(f);
        free(buf);
        return NULL;
    }
    fclose(f);
    *n = (size_t)size;
    return buf;
}

/*
 * THE SERVER KEEPS A COPY, AND IT IS THIS GAME THAT SENDS IT.
 *
 * The play that follows an export can only be checked from a point the
 * server trusts, and until now the server had none: it never wrote the image,
 * this game did. So the image goes up the save-report channel as it was
 * written, before the session ends, and the server boots it in its own
 * verifier, reads it with the same reader an import uses, and keeps it only
 * where what it read is the character it had just handed over. A copy that
 * is not sent, or not kept, costs the player nothing but the chance to have
 * the mark lifted off what they catch offline -- which is where every import
 * starts anyway. The file on disk is theirs either way.
 */
static int upload_export(platrevamp_client *c, const char *at)
{
    mmo_wbuf blob;
    u8 *image;
    size_t n;
    int rc;

    if (c == NULL || platrevamp_client_status(c) != PLATREVAMP_IN_GAME)
        return -1;
    image = read_image(at, &n);
    if (image == NULL) {
        printf("platrevamp: the offline copy could not be read back to send;"
               " it is saved here either way\n");
        return -1;
    }
    mmo_wbuf_init(&blob);
    rc = mmo_export_image_encode(&blob, image, n);
    free(image);
    if (rc == 0)
        rc = platrevamp_client_send_offline_export(c, blob.data, blob.len);
    mmo_wbuf_free(&blob);
    if (rc == 0)
        printf("platrevamp: sent the offline copy (%zu bytes) for the server to"
               " keep\n", n);
    else
        printf("platrevamp: the offline copy could not be sent; it is saved here"
               " either way\n");
    return rc;
}

void platrevamp_offline_export_request(const char *character)
{
    s_want = 1;
    s_want_at = mmo_plat_seconds();
    s_want_who[0] = '\0';
    if (character != NULL)
        snprintf(s_want_who, sizeof s_want_who, "%s", character);
    printf("platrevamp: asked to carry this session on offline\n");
}

/*
 * One frame of the export. Answers 1 the frame the session should end on a
 * written copy: after the server has said what it did with the image, or
 * after a bounded wait for it to say anything. The wait is frames rather than
 * a loop here because the answer arrives on the same pump as everything
 * else, one frame at a time.
 */
int platrevamp_offline_export_tick(platrevamp_client *c)
{
    if (s_sent) {
        const platrevamp_import_answer *a = platrevamp_client_import_answer(c);

        if (a != NULL && a->status != MMO_IMPORT_STATUS_NONE) {
            platrevamp_import_print_answer(a);
            s_sent = 0;
            return 1;
        }
        if (mmo_plat_seconds() - s_sent_at <= EXPORT_ANSWER_SECONDS)
            return 0;
        printf("platrevamp: no word from the server about the offline copy; it"
               " is saved here either way\n");
        s_sent = 0;
        return 1;
    }
    if (!s_want)
        return 0;
    if (!field_settled(pc_lab_field_system())) {
        if (mmo_plat_seconds() - s_want_at <= EXPORT_HOLD_SECONDS)
            return 0;
        printf("platrevamp: the offline copy waited %d seconds for the field and"
               " was let go of; press it again\n", EXPORT_HOLD_SECONDS);
        s_want = 0;
        return 0;
    }
    s_want = 0;
    if (export_now(s_want_who[0] != '\0' ? s_want_who : NULL) != 0)
        return 0;
    if (upload_export(c, export_target()) != 0)
        return 1;
    s_sent = 1;
    s_sent_at = mmo_plat_seconds();
    return 0;
}
