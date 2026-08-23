/* platrevamp_underground.c — the Underground, with this session as the group.
 *
 * The Underground is the engine's, and all of it is in this binary: the
 * 480x480 map, its terrain, the top-screen radar map, the mining walls, the
 * sphere sparkles, the traps, the secret bases and the twenty source files
 * under src/underground that drive them. What is NOT in this binary is the
 * thing every one of those files talks through. The Underground is a DS local
 * wireless feature end to end: `CommManUnderground_InitUnderground` starts the
 * radio, `CommPlayerMan` owns eight players' positions, and even a player's own
 * footsteps go out over the air and come back --
 * `sub_0205805C` -> `CommPlayer_Move` -> `sub_02035E84(netId)`, which reads
 * this frame's keypad out of the comm system's received ring
 * (src/comm_player_manager.c:731). Underground, a player walks by receiving a
 * packet from themselves.
 *
 * That round trip, and not the radio, is what the Underground is made of. A
 * console alone in the cavern still sends every one of those packets and still
 * receives them, because `CommSys_IsAlone()` is true and the ring loops back to
 * itself: opening the menu is `CommSys_SendMessage(27)`, pressing A on a wall is
 * `CommSys_SendDataFixedSize(28, &event)`, and digging, mining, trapping and
 * base-building are all another id in the same table. So this file is that
 * round trip, on a queue instead of a ring, and the Underground above it is the
 * engine's own -- see "The pipe" below.
 *
 * WHAT IS HERE. The descent and the climb (the hole animation, the fade, the
 * BGM handover, the map change onto MAP_HEADER_UNDERGROUND at the tile under
 * where you stood, and the same in reverse); the Explorer Kit, from the bag and
 * from the Y button, going both ways; the Underground's own resources -- the
 * menu, mining, spheres, traps, secret bases and the records -- brought up with
 * the map and taken down with it; the top-screen radar; the connection icon,
 * drawn off this client's own round-trip clock rather than a signal strength;
 * and the two traps that walk you somewhere you did not press.
 *
 * WHAT IS NOT, AND THE REASON. The pipe has one end. Another player's commands
 * are not relayed into this queue, so a trap they place, a base they build and
 * a conversation they start are theirs alone -- and the pieces of the
 * Underground that are only about other people (talking, gifts, the flag game,
 * being trapped by someone else) do nothing. What IS shared is the cavern and
 * the people in it: the server knows MAP_HEADER_UNDERGROUND as a map like any
 * other, so presence, movement and chat work down there for free and two
 * players see and follow each other. Relaying the commands is the same shape
 * platrevamp_link.c already gives a link battle, and is the next piece.
 *
 * Three other things the engine's own movement does that this one does not,
 * because they all hang off CommPlayer_Move and the local player is walked by
 * the overworld's input path instead: stepping ONTO a trap does not spring it
 * (touching one in front of you does), walking into a secret base entrance does
 * not open it, and the multi-tile slide a hurl trap gives you does not play.
 *
 * THE ANSWERS GIVEN TO THE ENGINE, all in patches beside this file:
 *
 *   the frame       field_system.c drives an underground player through
 *                   CommPlayer_Move, which reads a ring that is not up. The
 *                   keypad goes to the avatar directly instead, and everything
 *                   else on that branch -- the Underground's own input handler,
 *                   which is the menu, the A button and the touch screen --
 *                   is left alone.
 *   the pipe        communication_system.c's four senders, and the handful of
 *                   answers around them (who we are, whether we are alone,
 *                   whether a command is already queued).
 *   the name        communication_information.c's trainer info, which the
 *                   cavern's own text asks for by net id. There is no comm
 *                   block to hold a copy, so ours answers with the save's.
 *   the mirror      comm_player_manager.c stops driving the local player from
 *                   its comm slot, because this file keeps that slot as a copy
 *                   of where the avatar already is.
 *   the icon        network_icon.c's gate is widened, and its three asset names
 *                   corrected -- they are the cartridge's, and this port's own
 *                   ROM carries them lowercase.
 *   the way out     field_map_change.c's underground map change, so the menu's
 *                   own GO UP lands on the climb below.
 *   the map marker  the top screen will not put the local player on its map
 *                   unless CommSys_IsInitialized() (top_screen.c:269).
 *
 * The state machine below is the engine's own (field_map_change.c,
 * FieldTask_MapChangeToUnderground) with its first five states removed: the
 * "communications will be launched" prompt, the yes/no, and the full save.
 * All three exist because the retail descent joins a wireless group and a
 * cartridge saves before it does. This client's save is the server's record
 * and its group is the session, so the prompt would be asking about something
 * that is not going to happen.
 */

#include <nitro.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants/field/map.h"
#include "constants/field/map_load.h"
#include "constants/heap.h"
#include "constants/map_object.h"
#include "underground/manager.h"
#include "underground/secret_bases.h"
#include "underground/top_screen.h"

#include "field/field_system.h"
#include "brightness_controller.h"
#include "comm_player_manager.h"
#include "communication_system.h"
#include "field_bgm.h"
#include "field_map_change.h"
#include "field_overworld_state.h"
#include "field_system.h"
#include "field_task.h"
#include "field_transition.h"
#include "game_overlay.h"
#include "generated/map_headers.h"
#include "heap.h"
#include "item_use_functions.h"
#include "location.h"
#include "underground.h"
#include "vars_flags.h"
#include "network_icon.h"
#include "player_avatar.h"
#include "save_player.h"
#include "savedata.h"
#include "sound.h"
#include "sound_playback.h"
#include "start_menu.h"
#include "system.h"   /* gSystem: the frame counter retail seeds from */
#include "underground_map_transition.h"
#include "unk_02032798.h"
#include "unk_02099500.h"

/* The one overlay this file names. The engine's own declaration of it lives
 * beside its use in field_map_change.c:77; the symbol is the linker's. */
FS_EXTERN_OVERLAY(underground);

#define UNDERGROUND_HEAP HEAP_ID_FIELD2

enum {
    DESCEND_FADE_BGM = 0,
    DESCEND_HOLE_ANIM,
    DESCEND_FINISH_MAP,
    DESCEND_LOAD_MAP,
    DESCEND_START_MAP,
    DESCEND_ARRIVE_ANIM,
    DESCEND_END,
};

enum {
    CLIMB_DIM_TOP_SCREEN = 0,
    CLIMB_FADE_BGM,
    CLIMB_ASCEND_ANIM,
    CLIMB_FINISH_MAP,
    CLIMB_LOAD_MAP,
    CLIMB_START_MAP,
    CLIMB_HOLE_ANIM,
    CLIMB_END,
};

typedef struct {
    int state;
    int transitionState;
    BOOL animationDone;
    int header;
    int destX;
    int destZ;
} UndergroundTrip;

/* The field the port is running, so the frame tick can find the player without
 * being handed one. pc/src/pc_lab.c; platrevamp_boot.c names it the same way. */
extern FieldSystem *pc_lab_field_system(void);

/* The pipe and the resources it carries, defined at the foot of this file
 * beside the reasoning for them. Named here because the descent and the climb
 * are the two things that switch them on and off. */
static int resources_up(FieldSystem *fs);
static void resources_down(void);
static void mirror_local_player(FieldSystem *fs);
static void ug_pump(void);

/* Live between the moment the descent commits and the moment the climb
 * begins. Two engine answers hang off this, so it is set late (once the map
 * is actually the Underground) and cleared early (the first frame of the
 * climb), never around the transitions themselves. */
static int s_down;
static int s_running;

int platrevamp_underground_active(void)
{
    return s_down;
}

int platrevamp_underground_comm_up(void)
{
    return s_down;
}

int platrevamp_underground_walks_as_overworld(void)
{
    /* Not gated on s_down: the redirect has to hold for the whole time the
     * load type is UNDERGROUND, including the frames either side of the
     * transitions where s_down is deliberately not set yet. A field whose
     * load type is not UNDERGROUND never reaches this question. */
    return 1;
}

/* The engine's own surface-tile-to-cavern-tile mapping
 * (field_map_change.c, MapChangeUndergroundContext_New). It divides the
 * player's world position by the Sinnoh matrix cell size, so it only has an
 * answer for a tile on the outdoor matrix -- the engine asserts on anything
 * else, and this returns 0 and lets the caller say so. */
static int cavern_tile_for(const FieldSystem *fs, int *outX, int *outZ)
{
    int x = PlayerAvatar_GetXPos(fs->playerAvatar);
    int z = PlayerAvatar_GetZPos(fs->playerAvatar);
    int matrixX = x / MAP_TILES_COUNT_X - 1;
    int matrixZ = z / MAP_TILES_COUNT_Z - 6;
    int cellX, cellZ;

    if (matrixX < 0 || matrixZ < 0)
        return 0;

    cellX = (matrixX % 2 == 0) ? 8 : 23;
    cellZ = (matrixZ % 2 == 0) ? 8 : 23;

    matrixX = matrixX / 2 + SECRET_BASE_WIDTH / MAP_TILES_COUNT_X;
    matrixZ = matrixZ / 2 + SECRET_BASE_DEPTH * 2 / MAP_TILES_COUNT_Z + 1;

    *outX = matrixX * MAP_TILES_COUNT_X + cellX;
    *outZ = matrixZ * MAP_TILES_COUNT_Z + cellZ;
    return 1;
}

/* One of the four hole/ladder animations, run to completion. The engine keeps
 * the same two-state shape in a static helper it does not export. */
static int transition_done(FieldTask *task, UndergroundTrip *trip,
                           enum UGMapTransition which)
{
    FieldSystem *fs = FieldTask_GetFieldSystem(task);

    switch (trip->transitionState) {
    case 0:
        trip->animationDone = FALSE;
        UndergroundMapTransition_StartTransition(fs, which, &trip->animationDone);
        trip->transitionState++;
        break;
    case 1:
        if (trip->animationDone) {
            trip->transitionState = 0;
            return 1;
        }
        break;
    }
    return 0;
}

static BOOL descend_task(FieldTask *task)
{
    FieldSystem *fs = FieldTask_GetFieldSystem(task);
    UndergroundTrip *trip = FieldTask_GetEnv(task);

    switch (trip->state) {
    case DESCEND_FADE_BGM:
        Sound_FadeOutBGM(0, 30);
        trip->state++;
        break;

    case DESCEND_HOLE_ANIM:
        if (transition_done(task, trip, UG_MAP_TRANSITION_ENTER_START))
            trip->state++;
        break;

    case DESCEND_FINISH_MAP:
        FieldTransition_FinishMap(task);
        trip->state++;
        break;

    case DESCEND_LOAD_MAP:
        fs->mapLoadType = MAP_LOAD_TYPE_UNDERGROUND;
        Overlay_LoadByID(FS_OVERLAY_ID(underground), OVERLAY_LOAD_ASYNC);
        FieldTask_ChangeMapToLocation(task, MAP_HEADER_UNDERGROUND,
                                      WARP_ID_NONE, trip->destX, trip->destZ,
                                      DIR_SOUTH);
        trip->state++;
        break;

    case DESCEND_START_MAP:
        if (Sound_IsFadeActive())
            break;
        Sound_SetScene(SOUND_SCENE_NONE);
        FieldBGM_ClearOverride(fs);
        FieldTransition_StartMap(task);
        trip->state++;
        break;

    case DESCEND_ARRIVE_ANIM:
        if (transition_done(task, trip, UG_MAP_TRANSITION_ENTER_ARRIVE)) {
            /* From here the map IS the Underground, so the two engine answers
             * this file gives may start being given. The resources go up in the
             * same frame the engine's own descent brings them up
             * (field_map_change.c, CommManUnderground_EnterUnderground). */
            s_down = 1;
            resources_up(fs);
            fs->ugTopScreenCtx = UndergroundTopScreen_StartTask(fs);
            BrightnessController_StartTransition(30, 0, -16,
                                                 GX_BLEND_PLANEMASK_BG0
                                                 | GX_BLEND_PLANEMASK_BG3
                                                 | GX_BLEND_PLANEMASK_OBJ,
                                                 BRIGHTNESS_SUB_SCREEN);
            trip->state++;
        }
        break;

    case DESCEND_END:
        if (BrightnessController_IsTransitionComplete(BRIGHTNESS_SUB_SCREEN)) {
            SecretBases_SetEntranceGraphicsEnabled(TRUE);
            printf("platrevamp: underground — arrived at (%d,%d)\n",
                   trip->destX, trip->destZ);
            s_running = 0;
            Heap_Free(trip);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

static BOOL climb_task(FieldTask *task)
{
    FieldSystem *fs = FieldTask_GetFieldSystem(task);
    UndergroundTrip *trip = FieldTask_GetEnv(task);

    switch (trip->state) {
    case CLIMB_DIM_TOP_SCREEN:
        /* Cleared before the top screen is told to go, because the wait below
         * is on this answer as well as on the task: the engine's own exit
         * waits for `ugTopScreenCtx == NULL && !CommSys_IsInitialized()`. */
        SecretBases_SetEntranceGraphicsEnabled(FALSE);
        s_down = 0;
        UndergroundTopScreen_EndTask(fs->ugTopScreenCtx);
        BrightnessController_StartTransition(30, -16, 0,
                                             GX_BLEND_PLANEMASK_BG0,
                                             BRIGHTNESS_SUB_SCREEN);
        trip->state++;
        break;

    case CLIMB_FADE_BGM:
        if (!BrightnessController_IsTransitionComplete(BRIGHTNESS_SUB_SCREEN))
            break;
        if (fs->ugTopScreenCtx != NULL)
            break;
        /* Only now: the top screen reads the underground manager every frame it
         * is up, and freeing it underneath that task is what the NULL guard in
         * patches/src/underground/manager.c was written for. Retail defers this
         * the same way, on a three-frame timer while its radio winds down. */
        resources_down();
        Sound_FadeOutBGM(0, 30);
        trip->state++;
        break;

    case CLIMB_ASCEND_ANIM:
        if (transition_done(task, trip, UG_MAP_TRANSITION_EXIT_START))
            trip->state++;
        break;

    case CLIMB_FINISH_MAP:
        FieldTransition_FinishMap(task);
        trip->state++;
        break;

    case CLIMB_LOAD_MAP:
        fs->mapLoadType = MAP_LOAD_TYPE_OVERWORLD;
        Overlay_UnloadByID(FS_OVERLAY_ID(underground));
        FieldTask_ChangeMapToLocation(task, (enum MapHeaderID)trip->header,
                                      WARP_ID_NONE, trip->destX, trip->destZ,
                                      DIR_SOUTH);
        trip->state++;
        break;

    case CLIMB_START_MAP:
        if (Sound_IsFadeActive())
            break;
        Sound_SetScene(SOUND_SCENE_NONE);
        FieldBGM_ClearOverride(fs);
        FieldTransition_StartMap(task);
        trip->state++;
        break;

    case CLIMB_HOLE_ANIM:
        if (transition_done(task, trip, UG_MAP_TRANSITION_EXIT_ARRIVE))
            trip->state++;
        break;

    case CLIMB_END:
        printf("platrevamp: underground — back up on header %d at (%d,%d)\n",
               trip->header, trip->destX, trip->destZ);
        s_running = 0;
        Heap_Free(trip);
        return TRUE;
    }
    return FALSE;
}

/* Where a trip is started FROM. It is the only thing the four doors differ
 * in -- what owns the field task at the moment the trip begins:
 *
 *   TRIP_ALONE    nothing is running, so the trip creates its own task.
 *                 FieldSystem_CreateTask asserts on a task already up, so this
 *                 shape is refused while one is.
 *   TRIP_CALLED   a task is running and wants to be returned to
 *                 (FieldTask_InitCall). The debug menu, which stays alive
 *                 underneath and redraws when the trip is over.
 *   TRIP_JUMPED   the start menu is running and will JUMP its own task onto
 *                 the trip once its fade finishes (start_menu.c,
 *                 START_MENU_STATE_EXIT_WITH_NEW_TASK -> FieldTask_InitJump).
 *                 Nothing is started here: the trip is handed to the menu,
 *                 which frees itself and does not come back. This is the shape
 *                 the engine's own item-from-menu path uses, and the Explorer
 *                 Kit is used from a bag that is inside that menu.
 */
enum {
    TRIP_ALONE = 0,
    TRIP_CALLED,
    TRIP_JUMPED,
};

static int trip_may_start(FieldSystem *fs, int shape)
{
    if (fs == NULL || fs->playerAvatar == NULL || fs->location == NULL)
        return 0;
    if (s_running)
        return 0;
    /* TRIP_JUMPED is asked while the BAG is still the running application --
     * the item's use function is called out of the bag's exit, before the
     * engine's own FieldSystem_StartFieldMap puts the map back. So the field is
     * legitimately not running and there IS a child process, and asking about
     * either here refuses the kit every time (measured: the descent fell
     * through to retail's own wireless prompt). The menu's state machine waits
     * for FieldSystem_IsRunningFieldMap itself before it jumps
     * (START_MENU_STATE_NEW_TASK), so the trip still starts on a running map. */
    if (shape != TRIP_JUMPED
        && (!FieldSystem_IsRunningFieldMap(fs) || FieldSystem_HasChildProcess(fs)))
        return 0;
    if (shape == TRIP_ALONE && fs->task != NULL)
        return 0;
    return 1;
}

/* Everything a descent needs decided before anything is started, so a door
 * that cannot go says so without having moved the player, taken the heap or
 * set s_running. NULL means it cannot; the reason is printed once here rather
 * than guessed at three call sites. */
static UndergroundTrip *descend_prepare(FieldSystem *fs, int shape)
{
    UndergroundTrip *trip;
    Location *special;
    int destX = 0, destZ = 0;

    if (!trip_may_start(fs, shape) || s_down)
        return NULL;
    if (fs->mapLoadType != MAP_LOAD_TYPE_OVERWORLD)
        return NULL;
    if (!cavern_tile_for(fs, &destX, &destZ)) {
        printf("platrevamp: underground — no cavern tile under header %d;"
               " the Explorer Kit only opens on the outdoor matrix\n",
               fs->location != NULL ? (int)fs->location->mapHeaderID : -1);
        return NULL;
    }

    trip = Heap_Alloc(UNDERGROUND_HEAP, sizeof(UndergroundTrip));
    if (trip == NULL) {
        printf("platrevamp: underground would not allocate\n");
        return NULL;
    }
    memset(trip, 0, sizeof(*trip));
    trip->destX = destX;
    trip->destZ = destZ;

    /* Where to put us back. The engine keeps the surface tile in the save's
     * "special location" slot for exactly this, and the climb reads it from
     * the same place, so a session that ends underground still knows the way
     * out on the next boot. Written only once the trip is certain to run. */
    special = FieldOverworldState_GetSpecialLocation(
        SaveData_GetFieldOverworldState(fs->saveData));
    Location_Set(special, fs->location->mapHeaderID, WARP_ID_NONE,
                 PlayerAvatar_GetXPos(fs->playerAvatar),
                 PlayerAvatar_GetZPos(fs->playerAvatar), DIR_SOUTH);

    /* Roark is standing at the bottom of the hole otherwise. The cavern's map
     * has him hidden at (1,1) behind an init script that, on a first visit,
     * moves him next to wherever the player lands, and an on-frame script that
     * plays his Explorer Kit tutorial and walks him back off the map. This
     * client refuses the Underground's scripts (platrevamp_boot.c,
     * script_would_be_underground: every one of them reaches
     * ScrCmd_SetCommPlayerDir and the comm system behind it), so the half that
     * places him ran and the half that removes him never did -- a gym leader
     * stood beside the hole, and a second one appeared beside the player every
     * time the mining game rebuilt the map. Say the tutorial has been seen,
     * which for this client it can never not have been. Both the var and the
     * flag: the scripts read the first, the comm manager the second. */
    {
        VarsFlags *vf = SaveData_GetVarsFlags(fs->saveData);
        u16 *seen = VarsFlags_GetVarAddress(vf, VAR_HAS_SEEN_UNDERGROUND_ROARK_INTRO);

        if (seen != NULL && *seen == 0) {
            *seen = 1;
            VarsFlags_SetFlag(vf, FLAG_HAS_SEEN_UNDERGROUND_ROARK_INTRO);
            printf("platrevamp: underground — the Roark intro is marked seen;"
                   " its scene is one of the scripts this client refuses\n");
        }
    }

    s_running = 1;
    printf("platrevamp: underground — descending to (%d,%d)\n", destX, destZ);
    return trip;
}

static UndergroundTrip *climb_prepare(FieldSystem *fs, int shape)
{
    UndergroundTrip *trip;
    const Location *special;

    if (!trip_may_start(fs, shape) || !s_down)
        return NULL;
    if (fs->mapLoadType != MAP_LOAD_TYPE_UNDERGROUND)
        return NULL;

    special = FieldOverworldState_GetSpecialLocation(
        SaveData_GetFieldOverworldState(fs->saveData));
    if (special == NULL || special->mapHeaderID == MAP_HEADER_UNDERGROUND) {
        printf("platrevamp: underground — no surface tile to climb out to\n");
        return NULL;
    }

    trip = Heap_Alloc(UNDERGROUND_HEAP, sizeof(UndergroundTrip));
    if (trip == NULL) {
        printf("platrevamp: underground would not allocate\n");
        return NULL;
    }
    memset(trip, 0, sizeof(*trip));
    trip->header = (int)special->mapHeaderID;
    trip->destX = special->x;
    trip->destZ = special->z;

    s_running = 1;
    printf("platrevamp: underground — climbing out to header %d\n", trip->header);
    return trip;
}

int platrevamp_underground_enter(FieldSystem *fs, FieldTask *caller)
{
    UndergroundTrip *trip = descend_prepare(fs, caller != NULL ? TRIP_CALLED
                                                               : TRIP_ALONE);

    if (trip == NULL)
        return 0;
    MapObjectMan_PauseAllMovement(fs->mapObjMan);
    if (caller != NULL)
        FieldTask_InitCall(caller, descend_task, trip);
    else
        FieldSystem_CreateTask(fs, descend_task, trip);
    return 1;
}

int platrevamp_underground_leave(FieldSystem *fs, FieldTask *caller)
{
    UndergroundTrip *trip = climb_prepare(fs, caller != NULL ? TRIP_CALLED
                                                             : TRIP_ALONE);

    if (trip == NULL)
        return 0;
    if (caller != NULL)
        FieldTask_InitCall(caller, climb_task, trip);
    else
        FieldSystem_CreateTask(fs, climb_task, trip);
    return 1;
}

/* The Underground's own way out, which is the retail one: its menu's GO UP,
 * answered yes. The engine takes that to FieldTask_MapChangeFromUnderground,
 * whose first act is CommManUnderground_ExitUnderground -- a write through the
 * field communication manager the DS comm boot allocates and this port does
 * not. So the same door, on the climb this file already runs.
 *
 * The menu leaves the field paused for whatever it hands over to (menus.c,
 * UndergroundMenu_Free with leaveFieldSystemPaused), and the climb is a field
 * task rather than the comm task chain that would have resumed it. */
int platrevamp_underground_menu_exit(FieldSystem *fs)
{
    if (fs == NULL || !s_down)
        return 0;
    FieldSystem_ResumeProcessing();
    if (!platrevamp_underground_leave(fs, NULL)) {
        printf("platrevamp: underground — the menu asked to go up and the climb"
               " would not start\n");
        return 0;
    }
    return 1;
}

/* ---- The Explorer Kit -------------------------------------------------
 *
 * The item is the engine's own: ITEM_EXPLORER_KIT carries
 * ITEM_USE_FUNC_EXPLORER_KIT, and the three functions that id names are the
 * three below, reached through one patch on item_use_functions.c. What the
 * retail versions do is start FieldTask_MapChangeToUnderground on a
 * MapChangeUndergroundContext, and that state machine's first five states are
 * the wireless prompt, its yes/no and a full cartridge save -- the three this
 * client has no question to ask about (see the head of this file). So the kit
 * lands on the same descent the debug menu already drove, and, underground, on
 * the climb back out, which is the kit's second job here: the retail way up is
 * the Underground's own touch-screen menu, and until that menu is up the kit
 * that brought you down is the one that takes you back.
 */

/* CanUseExplorerKit. -1 = not ours, answer the engine's own way; otherwise the
 * enum value to return. Underground the engine would refuse on its own first
 * test (the cavern is not on the main matrix), which would make the way out
 * unreachable, so that is the one case answered here. */
int platrevamp_underground_item_check(void)
{
    if (s_down)
        return ITEM_USE_CAN_USE;
    return -1;
}

/* UseExplorerKitInField: the kit registered to Y and pressed in the overworld.
 * No task is running, so the trip creates its own. */
int platrevamp_underground_item_field(FieldSystem *fs)
{
    if (fs == NULL)
        return 0;
    if (s_down)
        return platrevamp_underground_leave(fs, NULL);
    return platrevamp_underground_enter(fs, NULL);
}

/* UseExplorerKitFromMenu: the kit used out of the bag, which is an application
 * inside the start menu's own field task. The menu jumps that task onto what
 * it is handed once its fade is done, so the trip is not started here -- it is
 * left in menu->taskData for start_menu.c to run. Written exactly as the
 * engine's own item-from-menu callers write it. */
int platrevamp_underground_item_menu(FieldSystem *fs, void *menuVoid)
{
    StartMenu *menu = menuVoid;
    UndergroundTrip *trip;
    FieldTaskFunc func;

    if (fs == NULL || menu == NULL)
        return 0;

    if (s_down) {
        trip = climb_prepare(fs, TRIP_JUMPED);
        func = climb_task;
    } else {
        trip = descend_prepare(fs, TRIP_JUMPED);
        func = descend_task;
    }
    if (trip == NULL)
        return 0;

    FieldSystem_StartFieldMap(fs);
    menu->callback = func;
    menu->taskData = trip;
    menu->state = START_MENU_STATE_NEW_TASK;
    fs->menuCursorPos = 0;
    return 1;
}

/* ---- The pipe ---------------------------------------------------------
 *
 * Everything the Underground does, it does by sending itself a packet.
 *
 * That is not a figure of speech. `UndergroundMan_OpenMenu` is
 * `CommSys_SendMessage(27)`; pressing A on a wall is
 * `CommSys_SendDataFixedSize(28, &event)`; digging a sphere, placing a trap,
 * opening a base, starting the mining game and every answer to any of them is
 * another command id in the same table (src/unk_02099500.c, 100-odd rows from
 * 22 up). A DS with nobody else in the cavern still sends all of them -- it is
 * its own group's server, `CommSys_IsAlone()` is true, and the ring loops the
 * bytes straight back into `CommCmd_Callback`. The wireless is not what makes
 * the Underground work. The *round trip* is, and on one console the round trip
 * is local.
 *
 * So this is the round trip, and it is the whole of what was missing. Six send
 * functions are intercepted before they reach a CommunicationSystem this port
 * never allocates (the patch on communication_system.c), the bytes are copied
 * into the queue below, and one frame later they are handed to the engine's own
 * `CommCmd_Callback` exactly as a received packet would be. Above the pipe
 * nothing is ours: the command table, the handlers, the menu, the mining game,
 * the traps, the bases and the ordering rules are the engine's, and this file
 * does not read a byte of what crosses.
 *
 * WHY A FRAME LATER, AND NOT IMMEDIATELY. A handler answers by sending, and on
 * the DS that answer lands in the next frame's read, not inside the call that
 * caused it. Draining a snapshot of the queue rather than draining until empty
 * keeps that: a chain advances one hop per frame, which is the rate every one
 * of these state machines was written against, and a handler that sends to
 * itself cannot spin.
 *
 * WHO WE ARE. Net id 0 and alone, which is the shape a single console has: we
 * are the group's server, so both directions -- a client's SendData and the
 * server's SendDataServer -- are delivered to us as coming from net id 0.
 *
 * WHAT IS NOT HERE YET. The pipe has one end. A second player's commands are
 * not relayed to this queue, so what another person does with a trap, a base
 * or a conversation is theirs alone; what IS shared is the cavern and the
 * people in it, which comes from the server's own map presence and not from
 * here (platrevamp_boot.c). Extending the queue to carry a peer's commands is the
 * same shape platrevamp_link.c already gives a link battle, and is the next piece.
 */

#define UG_QUEUE      64
#define UG_MSG_MAX    2048

/* The two heaps the Underground lives in, and why they are not retail's.
 *
 * Retail carves 0xF000 for the communication heap and HEAP_SIZE_UNDERGROUND
 * (0xE800) for the text one, both out of APPLICATION, and they fit because a
 * cartridge's field heaps are a cartridge's. This build has already spent
 * APPLICATION's spare on the crowd -- FIELD1 is 0x14000 bigger and FIELD2
 * 0x4000 (platrevamp_heap.c) -- so the pair no longer both fit, and the second one
 * failing is a cavern with no mining, no spheres and no menu.
 *
 * What they actually have to hold is measured rather than assumed, and printed
 * on every descent. Measured with the field up in Twinleaf, APPLICATION had
 * 0x12de4 free and the two together used about 0x7400 of it: the communication
 * heap 0x34e0 (the manager, the player manager, the five environments, the
 * command table) and the text heap 0x3f2c (five text printers -- the message
 * box graphics go to FIELD1, not here). Retail's own pair would have wanted
 * 0x1d800 and the second of them simply would not allocate, which is a cavern
 * with no mining, no spheres and no menu and no reason given.
 *
 * So they are sized to what they hold, with room over: the communication heap's
 * spare is where this queue's messages come from, and what is left of
 * APPLICATION is for whatever opens on top of the Underground (the bag, the
 * menus, the mining game). The print is what says when these stop being
 * right; each moves for one run with the variable beside it.
 *
 * THE TEXT HEAP IS RETAIL'S, and the first measurement of it was short. What
 * the five printers hold standing still (0x3f2c) is not what they hold with a
 * menu open: a vendor's list changes the item printer's bank with
 * MSG_LOADER_PRELOAD_ENTIRE_BANK, which reads a whole message bank in beside
 * them. GIVE TREASURES at the treasure buyer wanted more than the 0x20d4 a
 * 0x6000 heap had left and stopped the process on the way in; it fits in the
 * 0x40d4 an 0x8000 one leaves. Retail's HEAP_SIZE_UNDERGROUND is the size that
 * held every one of those banks on a cartridge, this build can afford it
 * (APPLICATION had 0x2ae04 free at the descent, measured on the descent that
 * hit this), and so the heap that does retail's job is given retail's size. */
#define UG_COMM_HEAP_DEFAULT 0x8000
#define UG_TEXT_HEAP_DEFAULT 0xE800
#define UG_COMM_HEAP_SIZE    ug_heap_size("PLATREVAMP_UG_COMM_HEAP", UG_COMM_HEAP_DEFAULT)
#define UG_TEXT_HEAP_SIZE    ug_heap_size("PLATREVAMP_UG_TEXT_HEAP", UG_TEXT_HEAP_DEFAULT)

static u32 ug_heap_size(const char *name, u32 fallback)
{
    const char *v = getenv(name);
    char *end;
    unsigned long n;

    if (v == NULL || v[0] == '\0')
        return fallback;
    n = strtoul(v, &end, 0);
    if (*end != '\0' || n < 0x1000 || n > 0x40000) {
        printf("platrevamp: %s=%s is not a heap size in [0x1000,0x40000];"
               " using %#x\n", name, v, (unsigned)fallback);
        return fallback;
    }
    return (u32)n;
}

typedef struct {
    int cmd;
    int len;
    u8 *data;
} UgMessage;

static UgMessage s_q[UG_QUEUE];
static int s_q_head;      /* next to deliver */
static int s_q_count;
static int s_q_dropped;
static int s_pipe;        /* the queue is live and the command table is up */

/* One message, copied. The engine hands a pointer into its own stack or into a
 * static it is about to reuse, so nothing may be kept by reference. */
static int ug_queue(int cmd, const void *data, int size)
{
    UgMessage *m;
    int slot;

    if (!s_pipe)
        return 0;
    if (size == 0 && data != NULL) {
        /* The fixed-size senders pass no length; the table is what knows it. */
        size = CommCmd_PacketSizeOf(cmd);
        if (size == PACKET_SIZE_VARIABLE)
            size = 0;
    }
    if (size < 0 || size > UG_MSG_MAX) {
        printf("platrevamp: underground — command %d is %d bytes, past this"
               " queue's %d\n", cmd, size, UG_MSG_MAX);
        return 0;
    }
    if (s_q_count >= UG_QUEUE) {
        if (s_q_dropped++ == 0)
            printf("platrevamp: underground — the command queue is full;"
                   " command %d dropped\n", cmd);
        return 0;
    }

    slot = (s_q_head + s_q_count) % UG_QUEUE;
    m = &s_q[slot];
    m->cmd = cmd;
    m->len = size;
    m->data = NULL;
    if (size > 0) {
        m->data = Heap_Alloc(HEAP_ID_COMMUNICATION, (u32)size);
        if (m->data == NULL) {
            printf("platrevamp: underground — no room to queue command %d\n", cmd);
            return 0;
        }
        if (data != NULL)
            memcpy(m->data, data, (size_t)size);
        else
            memset(m->data, 0, (size_t)size);
    }
    s_q_count++;
    return 1;
}

/* The six the patch on communication_system.c calls. Every one of them answers
 * TRUE the way the engine's own does when the ring took the bytes, because the
 * callers treat FALSE as "try again next frame" and would spin. */
int platrevamp_ug_comm_up(void)
{
    return s_pipe;
}

int platrevamp_ug_net_id(void)
{
    return s_pipe ? 0 : -1;
}

/* Who net id 0 is. The Underground puts the player's own name in its own text
 * -- the treasure buyer's greeting at (40,471) is the first line down there
 * that does -- and it asks the comm information block, which the DS comm boot
 * allocates and this client never runs. That answer was NULL, and the vendor
 * hands it straight to StringTemplate_SetPlayerName, which reads the name off
 * it: talking to a vendor was a segfault at address zero. The block's own
 * local slot is a copy of the save's trainer info, so the copy's absence is
 * answered with the original. */
TrainerInfo *platrevamp_ug_trainer_info(int netId)
{
    FieldSystem *fs;

    /* Only ours. Another player down here is the server's entity, not a comm
     * slot, and the pieces of the Underground that name one are the pieces
     * that do nothing yet. */
    if (!s_pipe || netId != platrevamp_ug_net_id())
        return NULL;

    fs = pc_lab_field_system();
    if (fs == NULL || fs->saveData == NULL)
        return NULL;

    return SaveData_GetTrainerInfo(fs->saveData);
}

int platrevamp_ug_send(int cmd, const void *data, int size)
{
    if (!s_pipe)
        return 0;
    return ug_queue(cmd, data, size);
}

/* ---- The two traps that move you -------------------------------------
 *
 * origin: engine | CommSys_ApplyMovementModifiers (communication_system.c),
 * transcribed. On a cartridge the Confuse and Reverse traps do not touch the
 * avatar at all: they set a state on the communication system, and the system
 * mangles the KEYS on their way out to the group, so the player is walked by a
 * keypad that is no longer the one they are pressing. There is no keypad going
 * out here, and the local player walks from the field's own input -- so the
 * same mangle is applied at the same place in the chain, one step further
 * along, in the field_system.c patch beside this file.
 *
 * The three setters the traps call are answered into `s_scramble` by the
 * patch on communication_system.c; everything below is the engine's own
 * arithmetic, including the sixteen-frame hold on a random direction. */
#define UG_MOVE_NORMAL   0
#define UG_MOVE_REVERSE  1
#define UG_MOVE_RANDOM   2

static int s_scramble;
static u16 s_scramble_key;
static s8 s_scramble_timer;
static MATHRandContext32 s_scramble_rand;

void platrevamp_underground_set_movement_state(int state)
{
    if (!s_pipe)
        return;
    if (s_scramble == UG_MOVE_NORMAL && state != UG_MOVE_NORMAL) {
        s_scramble_key = 0;
        s_scramble_timer = 0;
        CommSys_Seed(&s_scramble_rand);
    }
    s_scramble = state;
}

/* The keys the avatar is walked from this frame. Returns `keys` untouched when
 * no trap is on, which is every frame but the ones after stepping on one. */
u16 platrevamp_underground_scramble(u16 keys)
{
    u16 replaced = 0;

    if (!s_pipe || s_scramble == UG_MOVE_NORMAL)
        return keys;
    if (!(keys & (PAD_KEY_LEFT | PAD_KEY_RIGHT | PAD_KEY_UP | PAD_KEY_DOWN)))
        return keys;

    if (s_scramble == UG_MOVE_REVERSE) {
        if (keys & PAD_KEY_LEFT)
            replaced |= PAD_KEY_RIGHT;
        if (keys & PAD_KEY_RIGHT)
            replaced |= PAD_KEY_LEFT;
        if (keys & PAD_KEY_UP)
            replaced |= PAD_KEY_DOWN;
        if (keys & PAD_KEY_DOWN)
            replaced |= PAD_KEY_UP;
    } else if (s_scramble_key != 0) {
        replaced = s_scramble_key;
        s_scramble_timer--;
        if (s_scramble_timer < 0)
            s_scramble_key = 0;
    } else {
        switch (MATH_Rand32(&s_scramble_rand, 4)) {
        case 0:
            replaced = PAD_KEY_LEFT;
            break;
        case 1:
            replaced = PAD_KEY_RIGHT;
            break;
        case 2:
            replaced = PAD_KEY_UP;
            break;
        default:
            replaced = PAD_KEY_DOWN;
            break;
        }
        s_scramble_timer = (s8)MATH_Rand32(&s_scramble_rand, 16);
        s_scramble_key = replaced;
    }

    keys &= (u16)~(PAD_KEY_LEFT | PAD_KEY_RIGHT | PAD_KEY_UP | PAD_KEY_DOWN);
    return (u16)(keys | replaced);
}

/* Whether a command is already waiting to be delivered. The Underground asks
 * this before it re-sends a periodic answer -- the trap and mining radar
 * results go out every frame otherwise -- so answering "no" would fill the
 * queue with copies of the same reply. The engine asks it of its send ring;
 * here the queue IS the send ring. */
int platrevamp_ug_queued(int cmd)
{
    int i;

    if (!s_pipe)
        return 0;
    for (i = 0; i < s_q_count; i++) {
        if (s_q[(s_q_head + i) % UG_QUEUE].cmd == cmd)
            return 1;
    }
    return 0;
}

/* One frame's delivery. The count is taken first so that what a handler sends
 * waits for the next frame, which is where the DS would have put it. */
static void ug_pump(void)
{
    int n;

    if (!s_pipe)
        return;
    n = s_q_count;
    while (n-- > 0 && s_q_count > 0) {
        UgMessage m = s_q[s_q_head];

        s_q[s_q_head].data = NULL;
        s_q_head = (s_q_head + 1) % UG_QUEUE;
        s_q_count--;
        CommCmd_Callback(0, m.cmd, m.len, m.data);
        if (m.data != NULL)
            Heap_Free(m.data);
        /* A handler may have torn the Underground down under us (the exit
         * command does exactly that), so stop rather than deliver into a
         * command table that is no longer registered. */
        if (!s_pipe)
            return;
    }
}

static void ug_queue_clear(void)
{
    while (s_q_count > 0) {
        if (s_q[s_q_head].data != NULL)
            Heap_Free(s_q[s_q_head].data);
        s_q[s_q_head].data = NULL;
        s_q_head = (s_q_head + 1) % UG_QUEUE;
        s_q_count--;
    }
    s_q_head = 0;
    s_q_count = 0;
    s_q_dropped = 0;
}

/* Where the local player is, in the two slots the Underground asks. Every one
 * of its systems reads a position through CommPlayer rather than through the
 * avatar -- what is in front of you when you press A, whether a trap is under
 * you, which mining wall you touched -- and CommPlayer answers for your OWN net
 * id without consulting isActive, so the slot only has to be kept true. It is
 * mirrored rather than driven: the avatar is walked by the overworld input
 * path, and CommPlayer_MoveClient is refused for this net id in the patch
 * beside this file so the two cannot fight over the same map object. */
int platrevamp_comm_player_is_local_mirror(int netId)
{
    return s_pipe && netId == 0;
}

/* How many frames of the tile step the avatar is on are still to run. The
 * overworld walks the local player down here, so this is the only thing that
 * knows a step is in flight. */
static int s_move_hold;

/* A tile step began (platrevamp_boot.c, beside the step report). Sixteen frames a
 * tile walking and eight running, measured off this engine's own overworld --
 * a 272-frame hold on LEFT walks exactly seventeen tiles. That length is the
 * whole point: it has to outlast the step so a walk never reads as still, and
 * it has to end WITH the step, because the Underground's A press is refused
 * while this is nonzero (manager.c) and a hold that outlives the step
 * swallows the button. */
void platrevamp_underground_note_step(int running)
{
    s_move_hold = running ? 8 : 16;
}

static void mirror_local_player(FieldSystem *fs)
{
    CommPlayerManager *man = CommPlayerMan_Get();
    int x, z, dir, moving;

    if (man == NULL || fs == NULL || fs->playerAvatar == NULL)
        return;
    x = PlayerAvatar_GetXPos(fs->playerAvatar);
    z = PlayerAvatar_GetZPos(fs->playerAvatar);
    dir = PlayerAvatar_GetFacingDir(fs->playerAvatar);

    /* And whether the step is still in flight. The slot's movement timer is
     * not bookkeeping: it is the Underground's answer to "is this player
     * standing still", and every dwell down there is counted off it. Retail
     * keeps it in CommPlayer_Move, the one thing this file replaces, so it sat
     * at zero -- and a zero says "standing still" forever. The mining radar
     * counts 20 frames of that before it sweeps and stops after 28, so it
     * swept once, on the tile the descent landed on, and never again however
     * far you walked: no blip on the map, and nothing to press A on but the
     * wall you happened to be facing. Nonzero while the tile step runs is all
     * any of those readers ask (mining.c, Mining_SendNormalRadarResults;
     * traps.c does the same). */
    /* MapObject_IsMoving answered no for the whole of a walk here, so the step
     * is counted instead -- armed where the step is reported and run down a
     * frame at a time, which is the shape retail's own timer has (set to
     * sub_020581E0(moveSpeed), decremented per frame in CommPlayer_Move). */
    if (s_move_hold > 0)
        s_move_hold--;
    moving = s_move_hold;

    man->moveTimer[0] = (u8)moving;
    man->moveTimerServer[0] = (u8)moving;

    man->playerLocation[0].x = (u16)x;
    man->playerLocation[0].z = (u16)z;
    man->playerLocation[0].dir = (u8)dir;
    man->playerLocationServer[0].x = (u16)x;
    man->playerLocationServer[0].z = (u16)z;
    man->playerLocationServer[0].dir = (u8)dir;
    man->playerAvatar[0] = fs->playerAvatar;
}

/* The two heaps the retail descent creates, and the resources that live in
 * them. Retail carves both inside CommManUnderground_InitUnderground, on the
 * way through the wireless boot; the sizes are its own
 * (comm_manager.c: 0xF000, and HEAP_SIZE_UNDERGROUND). Both come out of
 * APPLICATION, which is the budget platrevamp_heap.c already reports.
 *
 * CommFieldCmd_Init is the command table for ids 22 and up -- the whole
 * Underground protocol -- and it allocates its manager from COMMUNICATION, so
 * the heap has to exist before it. */
/* How many mining spots the save still holds. An empty slot is three zero
 * bytes (underground.c, Underground_TryAddMiningSpot). */
static int saved_mining_spots(FieldSystem *fs)
{
    Underground *ug = SaveData_GetUnderground(fs->saveData);
    int i, n = 0;

    for (i = 0; i < MAX_MINING_SPOTS; i++) {
        if (Underground_GetMiningSpotXCoordAtIndex(ug, i) != 0
            || Underground_GetMiningSpotZCoordAtIndex(ug, i) != 0)
            n++;
    }
    return n;
}

/* What the cavern buries, and how much of it.
 *
 * The spawn itself is retail's, untouched: MiningEnv_Init clears the saved
 * spots, seeds MATH_Rand16 from the save, spawns a set of mining spots near
 * every buried sphere and then runs Mining_SpawnMiningSpotsAndTraps a number
 * of times, each picking one random centre and scattering six to eleven spots
 * and a trap or two around it. Retail asks for that once on the new game that
 * runs Underground_Init, and after that only when a day has passed
 * (Underground_HandleDailyEvents, off the map load's clock comparison).
 *
 * THE ONE THING THIS CLIENT CHANGES is how many times that runs, because
 * retail sized it for one cartridge and a cavern this size is shared here.
 * Half again for the player who is down there, and another half for every
 * other player on the map. The engine's own ceiling still applies -- there are
 * 250 spot slots and the spawner stops when they are full.
 *
 * origin: engine | MiningEnv_Init's spawnIterations; see ORIGINS.md */
int platrevamp_underground_spawn_iterations(int retail)
{
    extern int platrevamp_live_peer_count(void);
    int players = platrevamp_live_peer_count() + 1;
    int n;

    if (retail < 1)
        return retail;
    n = retail * (players + 2) / 2;
    printf("platrevamp: underground — burying for %d player(s): %d rounds where"
           " retail runs %d\n", players, n, retail);
    return n;
}

/* The save arrives from the server with the Underground block never
 * initialised: no seed, nothing buried, and nothing asking for anything to be.
 * Retail initialises that block in exactly one place -- Underground_Init, on a
 * new game -- so this does the same thing at the one moment our save is in a
 * state a cartridge's never is. Everything after it is retail's own rule
 * again: a day passes, the daily events set the flag, and the next descent
 * buries a new set. A zero seed is the tell, because Underground_Init always
 * writes a clock-derived one. */
static void seed_underground_save(FieldSystem *fs)
{
    Underground *ug = SaveData_GetUnderground(fs->saveData);

    if (Underground_GetRandomSeed(ug) != 0)
        return;

    Underground_Init(ug);
    printf("platrevamp: underground — the save's cavern was never initialised;"
           " it is a new one now (seed %#x)\n",
           (unsigned)Underground_GetRandomSeed(ug));
}

static int resources_up(FieldSystem *fs)
{
    u32 spare;

    if (s_pipe)
        return 1;

    /* What APPLICATION has left with the field up, which is the budget both
     * heaps below are spent from and the number that decides their sizes. It is
     * printed on the way in as well as on a failure, because a descent that
     * would not allocate is otherwise a cavern with nothing in it and no reason
     * given. platrevamp_heap.c carries the rest of the arithmetic. */
    spare = HeapExp_FndGetTotalFreeSize(HEAP_ID_APPLICATION);
    if (!Heap_CreateAtEnd(HEAP_ID_APPLICATION, HEAP_ID_COMMUNICATION,
                          UG_COMM_HEAP_SIZE)) {
        printf("platrevamp: underground — no room for the communication heap"
               " (%#x wanted, APPLICATION had %#x)\n",
               (unsigned)UG_COMM_HEAP_SIZE, (unsigned)spare);
        return 0;
    }
    if (!Heap_Create(HEAP_ID_APPLICATION, HEAP_ID_UNDERGROUND,
                     UG_TEXT_HEAP_SIZE)) {
        printf("platrevamp: underground — no room for the underground heap"
               " (%#x wanted, APPLICATION had %#x)\n",
               (unsigned)UG_TEXT_HEAP_SIZE, (unsigned)spare);
        Heap_Destroy(HEAP_ID_COMMUNICATION);
        return 0;
    }

    seed_underground_save(fs);
    ug_queue_clear();
    s_scramble = UG_MOVE_NORMAL;
    s_scramble_key = 0;
    s_scramble_timer = 0;
    /* Set before the table is registered: UndergroundMan_InitAllResources
     * sends on its way up, and a send that is not queued is a state machine
     * that never starts. */
    s_pipe = 1;
    CommFieldCmd_Init(fs);
    UndergroundMan_InitAllResources(fs);

    printf("platrevamp: underground — %d mining spot(s) buried\n",
           saved_mining_spots(fs));
    mirror_local_player(fs);
    CommPlayerMan_ResumeFieldSystem();
    printf("platrevamp: underground — resources up (mining, spheres, traps,"
           " bases, records, menu); APPLICATION had %#x, comm heap %#x free,"
           " text heap %#x free\n",
           (unsigned)spare,
           (unsigned)HeapExp_FndGetTotalFreeSize(HEAP_ID_COMMUNICATION),
           (unsigned)HeapExp_FndGetTotalFreeSize(HEAP_ID_UNDERGROUND));
    return 1;
}

static void resources_down(void)
{
    if (!s_pipe)
        return;
    s_pipe = 0;
    UndergroundMan_FreeAllResources();
    ug_queue_clear();
    Heap_Destroy(HEAP_ID_UNDERGROUND);
    Heap_Destroy(HEAP_ID_COMMUNICATION);
    printf("platrevamp: underground — resources down\n");
}

/* ---- Arriving without a descent ---------------------------------------
 *
 * A session that ends underground is put back underground when it joins: the
 * server's record of where a character stands is the cavern tile, and the join
 * seats it like any other map. That arrival is not a trip -- no hole animation
 * ran, no resources came up, and the field's load type is the overworld's --
 * so the cavern would draw without its renderers, its scripts would reach a
 * comm player manager that does not exist, and the top screen would be blank.
 *
 * This is the other half of the descent, for that case. It runs on the first
 * settled frame the map turns out to BE the Underground, and does what the
 * descent's last two states do, in the same order.
 *
 * The one thing it cannot recover is the way out: the surface tile lives in the
 * save's special location, which a fresh boot has not got. The server is what
 * keeps that now -- a session that disconnects underground has its record put
 * back on the tile it descended from -- so this is a repair for the case that
 * survives a crash, and the climb says so rather than guessing a tile.
 */
static void adopt_underground(FieldSystem *fs)
{
    if (s_down || s_running || fs == NULL || fs->location == NULL)
        return;
    if ((int)fs->location->mapHeaderID != MAP_HEADER_UNDERGROUND)
        return;
    if (fs->playerAvatar == NULL || fs->task != NULL)
        return;
    if (!FieldSystem_IsRunningFieldMap(fs) || FieldSystem_HasChildProcess(fs))
        return;

    printf("platrevamp: underground — seated in the cavern without a descent;"
           " bringing it up\n");
    fs->mapLoadType = MAP_LOAD_TYPE_UNDERGROUND;
    /* The overlay is not loaded here the way the descent loads it: by the time
     * a seated arrival is settled the map is already drawing out of it, and
     * asking again is an engine assertion (CanOverlayBeLoaded) for no gain. */
    s_down = 1;
    if (!resources_up(fs)) {
        /* Without them the top screen has nothing to read and the cavern's own
         * frame has nothing to run, so the map is left as a place to stand in
         * and walk out of rather than half-built. */
        printf("platrevamp: underground — adopted without its resources;"
               " the cavern is walkable and nothing else\n");
        return;
    }
    if (fs->ugTopScreenCtx == NULL)
        fs->ugTopScreenCtx = UndergroundTopScreen_StartTask(fs);
    BrightnessController_StartTransition(30, 0, -16,
                                         GX_BLEND_PLANEMASK_BG0
                                         | GX_BLEND_PLANEMASK_BG3
                                         | GX_BLEND_PLANEMASK_OBJ,
                                         BRIGHTNESS_SUB_SCREEN);
    SecretBases_SetEntranceGraphicsEnabled(TRUE);
}

/* ---- The connection icon ----------------------------------------------
 *
 * The DS draws a four-frame wireless meter in the top-right of the main screen
 * for the whole time a group is up, and the Underground is the screen a player
 * actually watches it on -- it is the only place in this game where another
 * person's presence is the feature. The engine's own icon is kept: it is the
 * right sprite in the right place with the right palette, and only two things
 * about it are the radio's rather than the link's. One is the gate
 * (WirelessDriver_Initialized, widened in the patch beside this file). The
 * other is the number: retail feeds it WM_GetLinkLevel, and what this client
 * has instead is a round trip it measures itself over the KeepAlive the server
 * echoes (client.c, ping_tick).
 *
 * The engine's own call is `NetworkIcon_SetStrength(WM_LINK_LEVEL_3 - level)`,
 * so the argument counts DOWN from a perfect link: 0 is every bar, 3 is none.
 * The thresholds below are this client's, and they are about what a player can
 * feel rather than about any wireless figure -- a peer's step arrives one round
 * trip after they take it, so 60 ms is a person walking beside you and 250 ms is
 * a person you are watching a recording of.
 */
#define UG_PING_GOOD_MS 60
#define UG_PING_FAIR_MS 120
#define UG_PING_POOR_MS 250

static int s_icon_up;
static int s_icon_bars = -1;

int platrevamp_network_icon_wanted(void)
{
    return s_icon_up;
}

static int icon_bars_for(int latency_ms)
{
    if (latency_ms < 0)
        return 3;                       /* asked, nothing back yet */
    if (latency_ms <= UG_PING_GOOD_MS)
        return 0;
    if (latency_ms <= UG_PING_FAIR_MS)
        return 1;
    if (latency_ms <= UG_PING_POOR_MS)
        return 2;
    return 3;
}

/* Called every frame from platrevamp_mod_frame with the client's own latency.
 * Owns the icon's whole life: it is created the frame the cavern is stood in
 * and destroyed the frame the climb begins, so nothing draws it on a map where
 * the engine would not have. */
void platrevamp_underground_tick(int latency_ms)
{
    int bars;

    adopt_underground(pc_lab_field_system());

    if (!s_down) {
        if (s_icon_up) {
            s_icon_up = 0;
            s_icon_bars = -1;
            NetworkIcon_Destroy();
        }
        return;
    }

    {
        /* The cavern's own frame. Retail runs these two out of the field
         * communication manager's task -- the half of it that is not the
         * wireless connection machine (underground/comm_manager.c,
         * CheckForConnectionsTask and MainTaskServer both open with them).
         *
         *   UndergroundMan_Process   the sphere sparkle timer, and the trap and
         *                            mining radar answers
         *   sub_02059524             resumes the field once, the moment the
         *                            Underground says it should be -- and that
         *                            resume is what sends command 62, which
         *                            comes back through the pipe as
         *                            "net id 0 may move", without which not one
         *                            interaction is accepted
         *
         * The queue is drained BEFORE them, so what they send this frame waits
         * for the next one, which is the round trip a DS would have had. */
        FieldSystem *fs = pc_lab_field_system();

        if (s_pipe) {
            mirror_local_player(fs);
            ug_pump();
            /* Neither of these guards its own manager, and both are the
             * Underground's -- so a descent whose resources would not allocate
             * walks a cavern with nothing in it rather than crashing on the
             * first frame. */
            UndergroundMan_Process();
            sub_02059524();

        }
    }

    if (!s_icon_up) {
        /* Wanted before Init, because Init asks. */
        s_icon_up = 1;
        s_icon_bars = -1;
        NetworkIcon_Init();
        printf("platrevamp: underground — connection icon up\n");
    }

    bars = icon_bars_for(latency_ms);

    /* Set every frame, not only when it moves. The icon is not ours alone: the
     * mining game destroys it on its way in and calls NetworkIcon_Init again on
     * its way out (mining.c, MINING_STATE_FREE and MINING_STATE_FADE_IN_END),
     * and a fresh icon starts at no bars. Remembering that we had already said
     * "three bars" left that new one showing a dead link for the rest of the
     * trip. The memo below is only about the line in the log. */
    NetworkIcon_SetStrength(bars);
    if (bars != s_icon_bars) {
        s_icon_bars = bars;
        printf("platrevamp: underground — link %d ms, %d/4 bars\n",
               latency_ms, 4 - bars);
    }
}

/* The field is going, and we are still down there: a disconnect, a warp the
 * server drove, the title. Called from the TOP of TeardownFieldSystem, while
 * the FieldSystem is still whole, because everything below reads it --
 * UndergroundMan holds its saveData and its bgConfig, two SysTasks read them
 * every frame, and the icon's heap is destroyed at the foot of that same
 * function. */
void platrevamp_underground_field_leaving(void)
{
    if (s_down || s_running || s_pipe || s_icon_up)
        printf("platrevamp: underground — the field is leaving with us in it\n");
    s_down = 0;
    s_running = 0;
    resources_down();
    if (s_icon_up) {
        s_icon_up = 0;
        s_icon_bars = -1;
        NetworkIcon_Destroy();
    }
}

/* The late half of the same, kept because it is what platrevamp_boot.c calls when
 * the field heaps go and because it costs nothing to say so twice. By the time
 * this runs the FieldSystem has been freed, so it may only drop flags -- the
 * hook above is the one that frees. */
void platrevamp_underground_forget(void)
{
    if (s_down || s_running || s_pipe)
        printf("platrevamp: underground — state dropped with the field heaps\n");
    s_down = 0;
    s_running = 0;
    s_pipe = 0;
    s_icon_up = 0;
    s_icon_bars = -1;
}
