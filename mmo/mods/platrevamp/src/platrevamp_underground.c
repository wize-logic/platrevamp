/* platrevamp_underground.c — going down without the radio.
 *
 * The Underground is the engine's, and all of it is in this binary: the
 * 480x480 map, its terrain, the top-screen radar map, the mining walls, the
 * sphere sparkles, the traps, the secret bases and the twenty source files
 * under src/underground that drive them. What is NOT in this binary is the
 * thing every one of those files talks through. The Underground is a DS local
 * wireless feature end to end: `CommManUnderground_InitUnderground` starts the
 * radio, `CommPlayerMan` owns eight players' positions, and the LOCAL player's
 * own footsteps go out over the air and come back --
 * `sub_0205805C` -> `CommPlayer_Move` -> `sub_02035E84(netId)`, which reads
 * this frame's keypad out of the comm system's received ring
 * (src/comm_player_manager.c:731). Underground, a player walks by receiving a
 * packet from themselves.
 *
 * None of that stack is up in this port (platrevamp_link.c, "WHAT THE ENGINE
 * WANTS"), and standing it up is a piece of work in its own right. So this
 * file is the first half of the Underground and says so:
 *
 *   WHAT WORKS. The descent and the climb back out -- the hole animation, the
 *   screen fade, the BGM handover, the map change onto MAP_HEADER_UNDERGROUND
 *   at the tile under wherever you were standing, the underground field-effect
 *   renderers, the top-screen map with your own marker on it, and the same in
 *   reverse back to the exact tile you left. You can walk the whole cavern.
 *
 *   WHAT DOES NOT, YET. Everything the comm layer carries: other players,
 *   mining spots, spheres, traps, secret bases, the Underground menu and the
 *   goods vendors. Those come with the pipe, and the pipe is the next piece.
 *   Nothing here pretends otherwise -- no resource of theirs is initialised,
 *   so nothing of theirs can be half-drawn or dereference a comm struct that
 *   was never allocated.
 *
 * TWO ANSWERS ARE GIVEN TO THE ENGINE, both in patches beside this file and
 * both narrow:
 *
 *   the frame       field_system.c drives an underground player through
 *                   CommPlayer_Move. With no ring to read, that frame moves
 *                   nobody. `platrevamp_underground_walks_as_overworld` sends the
 *                   underground frame down the OVERWORLD input path instead,
 *                   which is a redirect the engine's own switch already does
 *                   for one map (MAP_HEADER_BATTLE_TOWER, field_system.c:247).
 *                   The load type itself stays UNDERGROUND, so the terrain,
 *                   the renderers and the map change all stay the Underground's.
 *
 *   the map marker  the top screen will not put the local player on its map
 *                   unless CommSys_IsInitialized() (top_screen.c:269).
 *                   `platrevamp_underground_comm_up` says yes for exactly the
 *                   stretch we are down there, and stops saying it the moment
 *                   the climb starts -- the exit waits on that same answer
 *                   turning false (field_map_change.c:1266).
 *
 * The state machine below is the engine's own (field_map_change.c,
 * FieldTask_MapChangeToUnderground) with its first five states removed: the
 * "communications will be launched" prompt, the yes/no, and the full save.
 * All three exist because the retail descent joins a wireless group and a
 * cartridge saves before it does. This client's save is the server's record
 * and its group is the session, so the prompt would be asking about something
 * that is not going to happen.
 */

#include <stdio.h>
#include <string.h>

#include "constants/field/map.h"
#include "constants/field/map_load.h"
#include "constants/heap.h"
#include "constants/map_object.h"
#include "underground/secret_bases.h"
#include "underground/top_screen.h"

#include "field/field_system.h"
#include "brightness_controller.h"
#include "field_bgm.h"
#include "field_map_change.h"
#include "field_overworld_state.h"
#include "field_system.h"
#include "field_task.h"
#include "field_transition.h"
#include "game_overlay.h"
#include "generated/map_headers.h"
#include "heap.h"
#include "location.h"
#include "player_avatar.h"
#include "save_player.h"
#include "savedata.h"
#include "sound.h"
#include "sound_playback.h"
#include "underground_map_transition.h"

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
             * this file gives may start being given. */
            s_down = 1;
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

/* `caller` is the field task the trip is being started FROM, or NULL for a
 * caller that is not itself a task. It matters twice: a task may not be
 * created while one is running (FieldSystem_CreateTask asserts on it), and a
 * caller that is a task wants the trip pushed in front of it so it resumes
 * when the trip is over. */
static int trip_may_start(FieldSystem *fs, FieldTask *caller)
{
    if (fs == NULL || fs->playerAvatar == NULL)
        return 0;
    if (s_running)
        return 0;
    if (!FieldSystem_IsRunningFieldMap(fs) || FieldSystem_HasChildProcess(fs))
        return 0;
    if (caller == NULL && fs->task != NULL)
        return 0;
    return 1;
}

static void trip_start(FieldSystem *fs, FieldTask *caller, FieldTaskFunc func,
                       UndergroundTrip *trip)
{
    if (caller != NULL)
        FieldTask_InitCall(caller, func, trip);
    else
        FieldSystem_CreateTask(fs, func, trip);
}

int platrevamp_underground_enter(FieldSystem *fs, FieldTask *caller)
{
    UndergroundTrip *trip;
    Location *special;
    int destX = 0, destZ = 0;

    if (!trip_may_start(fs, caller) || s_down)
        return 0;
    if (fs->mapLoadType != MAP_LOAD_TYPE_OVERWORLD)
        return 0;
    if (!cavern_tile_for(fs, &destX, &destZ)) {
        printf("platrevamp: underground — no cavern tile under header %d;"
               " the Explorer Kit only opens on the outdoor matrix\n",
               fs->location != NULL ? (int)fs->location->mapHeaderID : -1);
        return 0;
    }

    /* Where to put us back. The engine keeps the surface tile in the save's
     * "special location" slot for exactly this, and the climb reads it from
     * the same place, so a session that ends underground still knows the way
     * out on the next boot. */
    special = FieldOverworldState_GetSpecialLocation(
        SaveData_GetFieldOverworldState(fs->saveData));
    Location_Set(special, fs->location->mapHeaderID, WARP_ID_NONE,
                 PlayerAvatar_GetXPos(fs->playerAvatar),
                 PlayerAvatar_GetZPos(fs->playerAvatar), DIR_SOUTH);

    trip = Heap_Alloc(UNDERGROUND_HEAP, sizeof(UndergroundTrip));
    if (trip == NULL) {
        printf("platrevamp: underground would not allocate\n");
        return 0;
    }
    memset(trip, 0, sizeof(*trip));
    trip->destX = destX;
    trip->destZ = destZ;

    s_running = 1;
    MapObjectMan_PauseAllMovement(fs->mapObjMan);
    trip_start(fs, caller, descend_task, trip);
    printf("platrevamp: underground — descending to (%d,%d)\n", destX, destZ);
    return 1;
}

int platrevamp_underground_leave(FieldSystem *fs, FieldTask *caller)
{
    UndergroundTrip *trip;
    const Location *special;

    if (!trip_may_start(fs, caller) || !s_down)
        return 0;
    if (fs->mapLoadType != MAP_LOAD_TYPE_UNDERGROUND)
        return 0;

    special = FieldOverworldState_GetSpecialLocation(
        SaveData_GetFieldOverworldState(fs->saveData));
    if (special == NULL || special->mapHeaderID == MAP_HEADER_UNDERGROUND)
        return 0;

    trip = Heap_Alloc(UNDERGROUND_HEAP, sizeof(UndergroundTrip));
    if (trip == NULL) {
        printf("platrevamp: underground would not allocate\n");
        return 0;
    }
    memset(trip, 0, sizeof(*trip));
    trip->header = (int)special->mapHeaderID;
    trip->destX = special->x;
    trip->destZ = special->z;

    s_running = 1;
    trip_start(fs, caller, climb_task, trip);
    printf("platrevamp: underground — climbing out to header %d\n", trip->header);
    return 1;
}

/* A session that leaves the field with us still underground (a disconnect, a
 * warp the server drove, the title) must not leave the two answers standing:
 * the next map would be told it has a comm stack it does not have. */
void platrevamp_underground_forget(void)
{
    if (s_down || s_running)
        printf("platrevamp: underground — state dropped with the field\n");
    s_down = 0;
    s_running = 0;
}
