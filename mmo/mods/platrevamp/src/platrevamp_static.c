/*
 * platrevamp_static.c -- a scripted wild fight's person, taken off the map once
 * the fight is won.
 *
 * HeartGold stages twenty-one wild fights by script -- Sudowoodo on Route 36,
 * the two Snorlax, the Red Gyarados, the three birds, the beasts, Mewtwo, the
 * Hoenn trio -- each on a person whose script leads up to a WildBattle and
 * sets the person's own flag once it is won. Here a battle is dealt by the
 * server and never staged by the client: the fold ends the person's scene on
 * the fight's doorstep (tools/portscript.py), the press goes to the server as
 * every press on a ported person does, the server starts the fight and keeps
 * its own record of the site (StaticEncounterService), and this is the
 * client's half of the same bargain: the person the player faced when the
 * held fight began is remembered, and when that fight ends won or with the
 * Pokemon caught, the person's flag -- one of the static band the porter
 * numbered (vars_flags.h.patch, PLATREVAMP_PORTED_STATIC_FLAGS_START) -- is set
 * and the object deleted, which is what the cartridge's own RemoveObject does.
 * The flag rides the sparse flag report like every other, so the site stays
 * gone on the next visit; a lost or fled fight leaves the person standing.
 *
 * THIS GAME'S OWN SITES TAKE THE SAME BARGAIN AT A DIFFERENT SEAM. Sinnoh's
 * seventeen -- the lake trio, the creation trio, Heatran, Regigigas, Darkrai,
 * Arceus, the three Regis, the Valley Windworks Drifloon, the Old Chateau's
 * Rotom, the Hallowed Tower's Spiritomb and Shaymin in the Flower Paradise --
 * are not ported and are not folded: their scenes are the engine's own
 * bytecode, running on the engine's own VM, and they reach the fight through
 * one of four script commands (StartWildBattle, StartLegendaryBattle,
 * StartGiratinaOriginBattle, StartFatefulEncounter). So the cut is AT THAT
 * COMMAND rather than at the press: the scene plays whole, the command asks
 * the server for the fight instead of computing one, and the fight the server
 * deals is started on the script's own field task through the command's own
 * engine door -- so Giratina's Origin Forme and the fateful mark are still the
 * engine's to build, and everything after the fight (CheckWonBattle,
 * CheckDidNotCapture, the RemoveObject, the flag) is the cartridge's own code
 * running unchanged. Nothing here has to know which people are sites: the
 * command IS the mark, and the server names the species and the level off its
 * own copy of the same scripts.
 *
 * Without a session -- the lab, an offline boot -- the ask is refused and the
 * engine stages its own fight, so a station still fights what it always did.
 */

#include <stdio.h>

#include "constants/battle.h"
#include "encounter.h"
#include "field/field_system.h"
#include "field_script_context.h"
#include "field_system.h"
#include "map_object.h"
#include "player_avatar.h"
#include "savedata.h"
#include "script_manager.h"
#include "vars_flags.h"

/* The site faced when the last held fight began: its band flag and its local
 * id, or -1 while no static site is in a fight. */
static int s_site_flag = -1;
static int s_site_localid = -1;

/* A fight one of this game's own scripts staged and the server is dealing.
 * IDLE until the command asks, ASKED while the answer is in the post, READY
 * once it has landed and is waiting for the script to take it, and LATE once
 * the wait ran out and the scene staged its own: an answer that arrives after
 * that is still this scene's, and is taken as such rather than fought again. */
enum {
    SCRIPT_SITE_IDLE = 0,
    SCRIPT_SITE_ASKED,
    SCRIPT_SITE_READY,
    SCRIPT_SITE_LATE,
};

/* Frames the paused script waits for the server. Measured against the running
 * server, the fight lands within a frame or two of the ask, so this is almost
 * all headroom for a slow link -- and it is also the pause a site the server
 * cannot resolve costs, which is why it is three seconds rather than ten.
 *
 * Every one of this game's seventeen sites resolves now. Two of them are not
 * reached by pressing anybody -- the Hall of Origin's Arceus runs off a coord
 * event the player walks onto, and the Distortion World's Giratina stands in a
 * room with no event table at all -- and the ask below still presses the faced
 * tile, so both used to sit out the whole wait and then stage their own
 * uncatchable fight. The server carries those two on the MAP rather than on a
 * person, so a press that resolves to nobody deals the map's own site. */
#define SCRIPT_SITE_FRAMES 180

/* How long after the scene gave up an answer is still recognised as the
 * scene's. It is told apart from a wild fight by naming the scene's own species
 * and level, which the server read off the same script; the bound is only so
 * that a site the server never answers for cannot leave the next site's answer
 * wearing the wrong name a session later. */
#define SCRIPT_LATE_FRAMES 3600

/* pc/src/pc_video.c's VBlank counter: the one clock a paused scene and a
 * late answer share. */
extern unsigned long long pc_irq_frames(void);

static int s_script_state;
static int s_script_frames;
static int s_script_foe;
static int s_script_lv;
/* The fight the scene staged itself after the wait, and when. */
static int s_late_foe;
static int s_late_lv;
static unsigned long long s_late_frame;
/* Live only while the script's fight is up: the engine's own result mask for
 * it, which is where the outcome comes from when this file did not build the
 * transfer the wild path reads. */
static const int *s_script_result;

static int in_static_band(u32 flag)
{
    return flag >= PLATREVAMP_PORTED_STATIC_FLAGS_START
        && flag < PLATREVAMP_PORTED_STATIC_FLAGS_START + PLATREVAMP_PORTED_STATIC_FLAGS_MAX;
}

/* The object on the tile in front of the player, if any. */
static MapObject *faced_object(FieldSystem *fs)
{
    MapObject *obj = NULL;
    MapObject *self;
    int idx = 0, x, z;

    if (fs == NULL || fs->mapObjMan == NULL || fs->playerAvatar == NULL)
        return NULL;
    self = PlayerAvatar_GetMapObject(fs->playerAvatar);
    x = PlayerAvatar_GetXPos(fs->playerAvatar);
    z = PlayerAvatar_GetZPos(fs->playerAvatar);
    switch (PlayerAvatar_GetFacingDir(fs->playerAvatar)) {
    case 0: z--; break;
    case 1: z++; break;
    case 2: x--; break;
    case 3: x++; break;
    default: break;
    }
    while (MapObjectMan_FindObjectWithStatus(fs->mapObjMan, &obj, &idx,
                                             MAP_OBJ_STATUS_0) == TRUE) {
        if (obj == self)
            continue;
        if (MapObject_GetX(obj) == x && MapObject_GetZ(obj) == z)
            return obj;
    }
    return NULL;
}

/* The A press on a ported map, asked before the engine runs the person's own
 * scene: a person whose flag is in the static band is a fight the server
 * deals, so the press crosses (the engine's scene, the folded lead-up, still
 * plays; the fight arrives held and starts once the field is free). Answers
 * whether a press went out. */
int platrevamp_static_press_try(FieldSystem *fs)
{
    extern int platrevamp_static_press_send(void); /* platrevamp_boot.c */
    MapObject *obj = faced_object(fs);
    u32 flag;

    if (obj == NULL)
        return 0;
    flag = MapObject_GetFlag(obj);
    if (!in_static_band(flag))
        return 0;
    if (!platrevamp_static_press_send())
        return 0;
    printf("platrevamp: static site: the press at flag %u (object %u) goes to the "
           "server\n", flag, MapObject_GetLocalID(obj));
    return 1;
}

/* A held fight is starting: remember the static site the player faces, if
 * that is what they are facing. */
void platrevamp_static_battle_started(FieldSystem *fs)
{
    MapObject *obj = faced_object(fs);
    u32 flag;

    s_site_flag = -1;
    s_site_localid = -1;
    if (obj == NULL)
        return;
    flag = MapObject_GetFlag(obj);
    if (!in_static_band(flag))
        return;
    s_site_flag = (int)flag;
    s_site_localid = (int)MapObject_GetLocalID(obj);
    printf("platrevamp: static site: the fight at flag %u (object %d) begins\n",
           flag, s_site_localid);
}

/* The server is told a site's fight was won here. Its own instance of a wild
 * fight only ever hears RUN at the end of one -- the fight is fought on this
 * engine -- so the win goes before that RUN and the server hides the site for
 * this character. */
static void tell_the_server_it_was_won(void)
{
    extern int platrevamp_static_won_send(void); /* platrevamp_boot.c */

    platrevamp_static_won_send();
}

/* The held fight ended with the engine's result mask. Won, or the Pokemon
 * caught, takes the person off the map for good; anything else leaves them. */
void platrevamp_static_battle_ended(FieldSystem *fs, u32 result)
{
    MapObject *obj;
    int flag = s_site_flag, localid = s_site_localid;
    int scripted = s_script_result != NULL;

    s_site_flag = -1;
    s_site_localid = -1;
    s_script_result = NULL;
    /* One of this game's own sites. The scene that staged it is still running
     * and does its own hiding -- the RemoveObject and the flag are the next
     * commands after the fight -- so the only thing owed here is the word to
     * the server. */
    if (scripted) {
        if (result == BATTLE_RESULT_WIN || result == BATTLE_RESULT_CAPTURED_MON) {
            tell_the_server_it_was_won();
            printf("platrevamp: static site: the script's fight is %s\n",
                   result == BATTLE_RESULT_WIN ? "won" : "a catch");
        } else {
            printf("platrevamp: static site: the script's fight ended %u; the "
                   "Pokemon stays\n", result);
        }
        return;
    }
    if (flag < 0 || fs == NULL)
        return;
    if (result != BATTLE_RESULT_WIN && result != BATTLE_RESULT_CAPTURED_MON) {
        printf("platrevamp: static site: the fight at flag %d ended %u; the "
               "Pokemon stays\n", flag, result);
        return;
    }
    obj = (fs->mapObjMan != NULL && localid >= 0)
        ? MapObjMan_LocalMapObjByIndex(fs->mapObjMan, localid) : NULL;
    if (obj != NULL && (int)MapObject_GetFlag(obj) == flag) {
        MapObject_SetFlagAndDeleteObject(obj);
    } else if (fs->saveData != NULL) {
        VarsFlags_SetFlag(SaveData_GetVarsFlags(fs->saveData), (u16)flag);
    }
    tell_the_server_it_was_won();
    printf("platrevamp: static site: the fight at flag %d is %s; the Pokemon is "
           "gone\n", flag, result == BATTLE_RESULT_WIN ? "won" : "a catch");
}

/*
 * ------------------------------------------------------------------
 * This game's own sites: the four script commands that stage a fight.
 * ------------------------------------------------------------------
 */

/* The command was reached. Ask the server to deal the fight, by pressing the
 * tile the player is facing -- which is the site, because that press is what
 * started this scene. The server resolves the person or the sign standing
 * there -- or, where the scene is nobody's, the map itself -- and reads the
 * species and the level off its own copy of this script, so nothing this side
 * names can widen the fight.
 *
 * Answers 0 when there is nobody to ask, and then the engine stages its own
 * fight exactly as the cartridge does. */
static int platrevamp_static_script_ask(void)
{
    extern int platrevamp_static_press_send(void); /* platrevamp_boot.c */

    /* A new site's ask supersedes a late one still waiting on its answer. */
    if (s_script_state == SCRIPT_SITE_ASKED || s_script_state == SCRIPT_SITE_READY)
        return 0;
    if (!platrevamp_static_press_send())
        return 0;
    s_script_state = SCRIPT_SITE_ASKED;
    s_script_frames = 0;
    s_script_foe = 0;
    s_script_lv = 0;
    printf("platrevamp: static site: the script's fight is the server's to deal\n");
    return 1;
}

/* platrevamp_boot.c, on the server's battle-open: a script waiting for one takes
 * it here rather than from the field, because the script's own field task is
 * what has to start it. Returns 1 when taken.
 *
 * Also 1 or 2 for an answer that arrives after the scene gave up waiting and
 * staged its own fight of the same species and level. Until now that answer
 * fell through to the wild path, which held it for the field to settle and
 * then fought it: the same legendary twice in a row, and the server's instance
 * of the first left open. Now the scene answers for it. While the scene's
 * fight is still up (1) its end reports the outcome and runs the server's
 * instance closed, the way it does for a fight taken in time; once the scene
 * is over (2) nothing will, and the caller runs it at once. */
int platrevamp_static_take_battle(int foe_species, int foe_level)
{
    if (s_script_state == SCRIPT_SITE_LATE) {
        if (pc_irq_frames() - s_late_frame > (unsigned long long)SCRIPT_LATE_FRAMES) {
            s_script_state = SCRIPT_SITE_IDLE;
            return 0;
        }
        if (foe_species != s_late_foe || foe_level != s_late_lv)
            return 0;
        s_script_state = SCRIPT_SITE_IDLE;
        printf("platrevamp: static site: the server's fight (species %d at level"
               " %d) arrived after the scene staged its own; %s\n",
               foe_species, foe_level,
               s_script_result != NULL ? "the scene answers for it"
                                       : "the scene is over, so it is run");
        return s_script_result != NULL ? 1 : 2;
    }
    if (s_script_state != SCRIPT_SITE_ASKED)
        return 0;
    s_script_foe = foe_species;
    s_script_lv = foe_level;
    s_script_state = SCRIPT_SITE_READY;
    printf("platrevamp: static site: the server's fight is species %d at level %d;"
           " the scene starts it\n", foe_species, foe_level);
    return 1;
}

/* The paused script, once a frame: 1 with the server's fight in hand, 0 still
 * waiting, -1 given up and the engine's own fight is the answer. */
static int platrevamp_static_script_ready(int *species, int *level)
{
    if (s_script_state == SCRIPT_SITE_READY) {
        if (species != NULL)
            *species = s_script_foe;
        if (level != NULL)
            *level = s_script_lv;
        return 1;
    }
    if (s_script_state != SCRIPT_SITE_ASKED)
        return -1;
    if (++s_script_frames <= SCRIPT_SITE_FRAMES)
        return 0;
    /* Not back to IDLE, or an answer that is only slow would be fought twice;
     * LATE, which a new site's ask supersedes, so one site the server could not
     * resolve leaves no ask stuck open for every site after it. */
    s_script_state = SCRIPT_SITE_LATE;
    s_script_frames = 0;
    s_late_frame = pc_irq_frames();
    printf("platrevamp: static site: no fight from the server in %d frames; the "
           "scene stages its own\n", SCRIPT_SITE_FRAMES);
    return -1;
}

/* The script is starting the fight now, on its own task, whether the server
 * dealt it or the wait ran out and the scene named it. `result` is the
 * engine's result mask for it, which is the only place this fight's outcome is
 * written -- the wild path's transfer belongs to the engine here, not to this
 * build. `species` and `level` are what the fight is, and after a wait that
 * ran out they are what a late answer is matched against. */
static void platrevamp_static_script_took(int *result, int species, int level)
{
    extern void platrevamp_encounter_mark_started(void); /* platrevamp_encounter.c */

    if (s_script_state == SCRIPT_SITE_LATE) {
        s_late_foe = species;
        s_late_lv = level;
    } else {
        s_script_state = SCRIPT_SITE_IDLE;
    }
    s_script_frames = 0;
    s_site_flag = -1;
    s_site_localid = -1;
    s_script_result = result;
    platrevamp_encounter_mark_started();
}

/* The running script fight's result mask, or BATTLE_IN_PROGRESS when there is
 * no such fight. Read while the battle is up, because the script manager that
 * holds the mask goes away with the scene. */
int platrevamp_static_script_result(void)
{
    return s_script_result != NULL ? *s_script_result : BATTLE_IN_PROGRESS;
}

/* The four commands themselves. Each is the smallest thing scrcmd.c can hold,
 * a declaration and a call, and this is what they call.
 *
 * The kind is which door the fight goes through once the server has named it:
 * the legendary music, Giratina's Origin Forme, the fateful mark a legitimacy
 * check reads are all the engine's to build, so each command keeps its own.
 * Everything either side of the command is this cartridge's own bytecode,
 * unchanged: the cry, the message, the CheckWonBattle after it, the
 * RemoveObject and the flag that hide the site.
 *
 * The fight starts on ctx->task, the way the engine's own line does, because a
 * scene's task is the only place a script can be suspended and resumed. */
enum {
    STATIC_KIND_WILD = 0,
    STATIC_KIND_LEGENDARY,
    STATIC_KIND_GIRATINA_ORIGIN,
    STATIC_KIND_FATEFUL,
};

static void script_battle_start(ScriptContext *ctx, u16 species, u8 level, int *resultMaskPtr)
{
    switch (ctx->data[0]) {
    case STATIC_KIND_GIRATINA_ORIGIN:
        Encounter_NewVsGiratinaOrigin(ctx->task, species, level, resultMaskPtr, TRUE);
        break;
    case STATIC_KIND_FATEFUL:
        Encounter_NewFatefulVsSpeciesAtLevel(ctx->task, species, level, resultMaskPtr, TRUE);
        break;
    case STATIC_KIND_LEGENDARY:
        Encounter_NewVsSpeciesAtLevel(ctx->task, species, level, resultMaskPtr, TRUE);
        break;
    default:
        Encounter_NewVsSpeciesAtLevel(ctx->task, species, level, resultMaskPtr, FALSE);
        break;
    }
}

static BOOL script_battle_poll(ScriptContext *ctx)
{
    int species = (int)ctx->data[1];
    int level = (int)ctx->data[2];
    int *battleResultMaskPtr = FieldSystem_GetScriptMemberPtr(ctx->fieldSystem, SCRIPT_MANAGER_BATTLE_RESULT);
    int got = platrevamp_static_script_ready(&species, &level);

    if (got == 0) {
        return FALSE;
    }
    if (got < 0) {
        /* Nothing came. The species and level the script itself names are what
         * this cartridge would have fought, so fight that rather than leave a
         * player standing in front of a legendary for ever. */
        species = (int)ctx->data[1];
        level = (int)ctx->data[2];
    }
    /* Either way this is the scene's fight, and it is tracked as one: the
     * outcome comes off the mask, the word goes to the server, and an answer
     * that lands after the wait ran out is matched to it rather than fought a
     * second time. */
    platrevamp_static_script_took(battleResultMaskPtr, species, level);

    script_battle_start(ctx, (u16)species, (u8)level, battleResultMaskPtr);
    return TRUE;
}

/* TRUE when the server was asked, so the command waits for it. */
static BOOL script_battle_take(ScriptContext *ctx, u16 species, u8 level, int kind)
{
    if (!platrevamp_static_script_ask()) {
        return FALSE;
    }

    ctx->data[0] = (u32)kind;
    ctx->data[1] = species;
    ctx->data[2] = level;
    ScriptContext_Pause(ctx, script_battle_poll);
    return TRUE;
}

BOOL platrevamp_static_battle_take_wild(ScriptContext *ctx, u16 species, u8 level)
{
    return script_battle_take(ctx, species, level, STATIC_KIND_WILD);
}

BOOL platrevamp_static_battle_take_legendary(ScriptContext *ctx, u16 species, u8 level)
{
    return script_battle_take(ctx, species, level, STATIC_KIND_LEGENDARY);
}

BOOL platrevamp_static_battle_take_giratina_origin(ScriptContext *ctx, u16 species, u8 level)
{
    return script_battle_take(ctx, species, level, STATIC_KIND_GIRATINA_ORIGIN);
}

BOOL platrevamp_static_battle_take_fateful(ScriptContext *ctx, u16 species, u8 level)
{
    return script_battle_take(ctx, species, level, STATIC_KIND_FATEFUL);
}
