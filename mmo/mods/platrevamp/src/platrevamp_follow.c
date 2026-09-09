/*
 * platrevamp_follow.c -- the Pokemon that walks on the tile you just left.
 *
 * This is HeartGold's `FollowMon_InitMapObject` with three things changed and
 * everything else left alone, because the behaviour is worth porting exactly
 * and the differences are all in what this game is rather than in what a
 * follower does.
 *
 * WHAT IS THE SAME. Which party member follows you: the first that is not
 * fainted, or the first non-egg if the whole party is. What it looks like:
 * species, form, gender and shiny, read off the engine's own Pokemon exactly as
 * HeartGold reads them. How it moves: `MOVEMENT_TYPE_FOLLOW_PLAYER`, which
 * Platinum already implements in C (`src/unk_02069BE0.c`) and which this client
 * already walks the story partner with -- its move task watches the player's
 * PREVIOUS tile and steps there at the player's own speed, which is the whole
 * behaviour and none of it is ours.
 *
 * WHAT IS DIFFERENT, AND WHY:
 *
 *   the picture     HeartGold's sprite id is one of its own; here a follower is
 *                   an APPENDED graphics id out of a filled content package.
 *                   `mmo_follower_gfx` does that arithmetic (src/follower.c) and
 *                   `pc_modfs_billboard` is how we ask whether the package
 *                   actually planted it. A player who has not filled a package
 *                   gets no follower and one line saying so, rather than a
 *                   graphics id the engine has never heard of.
 *
 *   where it may    HeartGold asks `MapHeader_GetFollowMode`, a two-bit field on
 *   walk            every one of its map headers: prevent, height-restrict,
 *                   allow. A PORTED map answers with that byte, carried out of
 *                   the player's own cartridge beside the map sections
 *                   (tools/portfollow.py), so those maps get the source game's
 *                   answer and not a guess -- 42 of them take no follower at
 *                   all and 320 take only the small ones, which no predicate of
 *                   ours was going to arrive at. THIS game's own maps have no
 *                   such field for one to be ported into, so they keep the rule
 *                   in mmo/DIVERGENCE.md: outdoors always, indoors unless the
 *                   follower is one of the 31 large ones, never in the union
 *                   room. The large/small question is answered by the billboard
 *                   model the porter cooked rather than by a table of our own.
 *
 *   a bike, and     HeartGold HIDES the follower while the player is cycling or
 *   the water       surfing rather than putting it away: `FollowMon_InitMapObject`
 *                   calls `sub_0206A054` for both states, which sets the map
 *                   object's own hidden flag. It is the same object throughout,
 *                   so getting off the bike shows it again where it already
 *                   was. This does the same with this game's own
 *                   `MapObject_SetHidden`, off the same two player states --
 *                   both games number them the same way, walking 0, cycling 1,
 *                   surfing 2.
 *
 *   how long it     HeartGold keeps its follower across a map change with
 *   lives           `SetObjectFlagIsPersistent`. Our warp tears the object
 *                   table down (`MapObjectMan_DeleteAll`, SETTLED §101), so the
 *                   follower is RE-SEATED on every settled map rather than
 *                   persisted, and the seat is a local id we look up rather
 *                   than a pointer we hold -- a held pointer is the leak and
 *                   the double-free the crowd path already learned about.
 *
 * THE UNDERGROUND NEEDS NO CHECK. It is its own application and not a field
 * map, so a tick gated on a running field map never runs there at all.
 *
 * WHY THE CALLER SUPPLIES `field_ready`. There is exactly one definition of
 * "the field is settled enough to touch its object table" in this build and it
 * lives in platrevamp_boot.c beside the peer and npc paths. A second copy here
 * would drift, and the drift would look like a follower that appears one frame
 * early on some maps and not others.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "generated/movement_types.h"

#include "field/field_system.h"
#include "field_system.h"       /* FieldSystem_HasChildProcess */

#include "constants/player_avatar.h"
#include "map_header.h"
#include "map_object.h"
#include "map_object_move.h"          /* MapObject_GetDxFromDir / GetDzFromDir */
#include "map_tile_behavior.h"        /* TileBehavior_IsDoor / IsWarpEntrance* */
#include "terrain_collision_manager.h" /* TerrainCollisionManager_CheckCollision */
#include "party.h"
#include "player_avatar.h"
#include "pokemon.h"
#include "save_player.h"

#include "pc_modfs.h"

#include "../../../include/follower.h"
#include "../../../include/species_port.h"

/* platrevamp_follow_talk.c. The mood the talk keeps belongs to the lead this file
 * seats, so its lifetime is this file's: it decays a field frame at a time and
 * a world we left keeps none of it. */
void platrevamp_follow_talk_step(void);
void platrevamp_follow_talk_reset(void);

/* The local-id band. 0x100 is the remote-avatar band and 0x200 the npc one
 * (platrevamp_boot.c); this is the third, and it holds exactly one object, so the
 * band is a single number rather than a base and a slot. */
#define PLATREVAMP_FOLLOW_LOCALID 0x300

/* enum BillboardModel. A cooked follower row names one of these two, and which
 * one IS the answer to "is this one of the big ones" -- so the height rule
 * reads the package rather than a size table of our own. */
#define BILLBOARD_MODEL_GENERIC_64x64 5

/* What is on the map right now, so a change of party or of map is a change of
 * one number rather than a re-derivation. -1 is "nothing seated". */
static int g_gfx = -1;

/* WHY THERE IS NO FOLLOWER, SAID ONCE PER REASON.
 *
 * Declining quietly is indistinguishable from not running at all, which cost an
 * afternoon: the first headless drive of this printed nothing and the tick
 * turned out never to be reaching a settled field, which no amount of staring
 * at the seating code would have shown. Every arm that returns "nobody" names
 * itself, and the pointer compare keeps a steady state to one line rather than
 * one a frame. */
static const char *g_said;

static void no_follower(const char *why)
{
    if (g_said == why) {
        return;
    }
    g_said = why;
    printf("platrevamp: no follower (%s)\n", why);
    fflush(stdout);
}

/* Whether an arrival has already put one on THIS map. Cleared with the rest of
 * it when the map goes away, which is what makes it once per map: see
 * seat_on_arrival below for why the ordinary "is one seated?" question cannot
 * be asked while the arrival is still running. */
static int g_arrived;

static void forget(void)
{
    g_gfx = -1;
    g_arrived = 0;
}

/* Our object on this map, by the local id we gave it, or NULL. */
static MapObject *seated(FieldSystem *fs)
{
    return MapObjMan_LocalMapObjByIndex(fs->mapObjMan, PLATREVAMP_FOLLOW_LOCALID);
}

/* The same answer, for platrevamp_follow_talk.c. It lives here because the local
 * id is this file's -- a second copy of 0x300 next door is how the talk would
 * one day start answering for somebody else's object. */
MapObject *platrevamp_follow_object(FieldSystem *fs);

MapObject *platrevamp_follow_object(FieldSystem *fs)
{
    if (fs == NULL || fs->mapObjMan == NULL) {
        return NULL;
    }
    return seated(fs);
}

/* The party member that follows you.
 *
 * HeartGold's rule exactly: the first one still standing, or -- when the whole
 * party is fainted -- the first that is not an egg, so a blacked-out trainer
 * still has somebody behind them. An all-egg party has nobody, which HeartGold
 * reaches by asserting and this returns NULL for.
 */
static Pokemon *follower_of(Party *party)
{
    int n = Party_GetCurrentCount(party);
    int i;
    Pokemon *first_alive = NULL;
    Pokemon *first_whole = NULL;

    for (i = 0; i < n; i++) {
        Pokemon *mon = Party_GetPokemonBySlotIndex(party, i);

        if (mon == NULL || Pokemon_GetValue(mon, MON_DATA_IS_EGG, NULL)) {
            continue;
        }
        if (first_whole == NULL) {
            first_whole = mon;
        }
        if (first_alive == NULL
            && Pokemon_GetValue(mon, MON_DATA_HP, NULL) > 0) {
            first_alive = mon;
        }
    }
    return first_alive != NULL ? first_alive : first_whole;
}

/* HeartGold's own two-bit follow mode, in its own numbers. Bit 2 is ours: the
 * eleven Bell Tower maps a Diglett or a Dugtrio is turned away from, which the
 * source keeps as a switch on map ids rather than in the header. */
#define FOLLOW_MODE_PREVENT         0
#define FOLLOW_MODE_HEIGHT_RESTRICT 1
#define FOLLOW_MODE_ALLOW           2
#define FOLLOW_MODE_MASK            3
#define FOLLOW_NO_DIGLETT           4

/* platrevamp_follow_talk.c: the byte a ported map's own game carries, or -1 for a
 * map that has no opinion -- which is every map of this game's. */
int platrevamp_follow_talk_map_mode(enum MapHeaderID header);

/* Whether this map takes this follower.
 *
 * A PORTED map is asked in its own game's words. Everything else keeps the rule
 * that is ours, and it is deliberately readable in one screen: a map either
 * takes a follower or it does not, and the only thing size changes is whether a
 * Steelix fits in a room. */
static int allowed_here(enum MapHeaderID header, int large, int species,
                        const char **why)
{
    int mode = platrevamp_follow_talk_map_mode(header);

    if (mode >= 0) {
        /* Diglett and Dugtrio, refused in the Bell Tower and nowhere else.
         * Their national numbers, because that is what mmo/FOLLOWERS is
         * indexed by and what the wire carries. */
        if ((mode & FOLLOW_NO_DIGLETT) && (species == 50 || species == 51)) {
            *why = "the Bell Tower turns a Diglett away";
            return 0;
        }
        switch (mode & FOLLOW_MODE_MASK) {
        case FOLLOW_MODE_PREVENT:
            *why = "this map takes none (its own game says so)";
            return 0;
        case FOLLOW_MODE_HEIGHT_RESTRICT:
            if (large) {
                *why = "too big for this map (its own game says so)";
                return 0;
            }
            return 1;
        default:
            return 1;
        }
    }

    if (MapHeader_IsUnionRoom(header)) {
        *why = "this map takes none";
        return 0;
    }
    if (large && !MapHeader_IsOutdoors(header)) {
        *why = "too big for this map";
        return 0;
    }
    return 1;
}

/* HeartGold hides the follower on a bike and on the water rather than putting
 * it away (`FollowMon_InitMapObject`'s CYCLING and SURFING arms, both of which
 * reach `sub_0206A054`). The object stays, so stepping off shows it again
 * exactly where it was standing. */
static int ridden(FieldSystem *fs)
{
    int state;

    if (fs->playerAvatar == NULL) {
        return 0;
    }
    state = PlayerAvatar_GetPlayerState(fs->playerAvatar);
    return state == PLAYER_AVATAR_CYCLING || state == PLAYER_AVATAR_SURFING;
}

/* Whether the package planted this graphics id, and whether it is a big one.
 * Both answers come from the cooked row, so a package that carries only some
 * of the set is handled by the same door that carries all of it. */
static int cooked(int gfx, int *large)
{
    struct pc_modfs_billboard row;

    if (!pc_modfs_billboard(gfx, &row)) {
        return 0;
    }
    *large = (row.model == BILLBOARD_MODEL_GENERIC_64x64);
    return 1;
}

/* Show or hide it, once per change of state so a steady bike is one line and
 * not one a frame. */
/*
 * WHILE IT IS STANDING INSIDE THE PLAYER, NOBODY SHOULD SEE IT.
 *
 * A follower is created on the player's own tile -- that is the cartridge's
 * placement and it is not ours to change -- and FOLLOW_PLAYER walks it off on
 * the player's next step. Until that step it is on the same tile, and a
 * Pokemon drawn on top of the trainer is the "it moves on top of the player"
 * the owner reported (2026-09-08). It is worst right after an arrival, where
 * the wait is however long the player stands still on the new map.
 *
 * So the tile decides whether it is drawn, the same way riding does. Nothing
 * about the follow itself changes: it is where the cartridge puts it, doing
 * what the cartridge's own movement type does, and simply not painted over the
 * person it is following.
 */
static int nowhere_to_be(FieldSystem *fs, MapObject *obj)
{
    MapObject *player = MapObjectMan_GetPlayerMapObject(fs->mapObjMan);
    int x, z;

    if (player == NULL || obj == NULL) {
        return 0;
    }
    x = MapObject_GetX(obj);
    z = MapObject_GetZ(obj);
    /* Inside the trainer, or inside the scenery. The second is the doorway a
     * warp put it in and any wall a fly or a stair left behind the player: it
     * is where it belongs to be standing and not where it can be seen
     * standing, so it waits there until the player's first step walks it onto
     * open ground. */
    if (x == MapObject_GetX(player) && z == MapObject_GetZ(player)) {
        return 1;
    }
    return TerrainCollisionManager_CheckCollision(fs, x, z) ? 1 : 0;
}

/* [tile_too] is off for the one moment it must be: an arrival. The follower is
 * created on the player's tile by definition, so the tile rule would hide it
 * for the whole map change -- and the map change is exactly when it should be
 * seen stepping out of the doorway, under a screen that is fading in anyway.
 * On a settled map the same tile means it has nowhere to be but inside the
 * player, and then it is not drawn. */
static void hide_while_ridden(FieldSystem *fs, MapObject *obj, int tile_too)
{
    static int hidden = -1;
    int riding = ridden(fs);
    int inside = tile_too && nowhere_to_be(fs, obj);
    int want = riding || inside;

    if (want != hidden) {
        hidden = want;
        printf("platrevamp: follower %s\n",
               riding ? "hidden while you ride"
                      : (inside ? "hidden until it has ground to stand on"
                                : "back on its feet"));
        fflush(stdout);
    }
    MapObject_SetHidden(obj, want);
}

/* What should be walking behind the player this frame, or -1 for nothing. */
static int want_gfx(FieldSystem *fs, enum MapHeaderID header)
{
    Party *party;
    Pokemon *mon;
    int species, form, gender, shiny, gfx, large = 0;

    if (fs->saveData == NULL) {
        no_follower("no save");
        return -1;
    }
    party = SaveData_GetParty(fs->saveData);
    if (party == NULL) {
        no_follower("no party");
        return -1;
    }
    mon = follower_of(party);
    if (mon == NULL) {
        /* Keyed on the COUNT rather than said once: "empty" that never changes
         * and "empty" that a server is about to fill look identical otherwise,
         * and which of the two it is was the whole question the first time this
         * was driven headless. */
        static int said_count = -1;
        int have = Party_GetCurrentCount(party);

        if (have != said_count) {
            said_count = have;
            printf("platrevamp: no follower (party holds %d, none of it can"
                   " walk)\n", have);
            fflush(stdout);
        }
        return -1;
    }

    species = mmo_species_port_wire_id((int)Pokemon_GetValue(mon, MON_DATA_SPECIES, NULL));
    form = (int)Pokemon_GetValue(mon, MON_DATA_FORM, NULL);
    gender = (int)Pokemon_GetValue(mon, MON_DATA_GENDER, NULL);
    shiny = Pokemon_IsShiny(mon) ? 1 : 0;

    gfx = mmo_follower_gfx(species, form, gender, shiny);
    if (gfx < 0) {
        no_follower("this species has no follower in the table");
        return -1;
    }
    if (!cooked(gfx, &large)) {
        no_follower("no package carries this one; fill one with"
                    " tools/portfollow.py");
        return -1;
    }
    {
        const char *why = "this map takes none";

        if (!allowed_here(header, large, species, &why)) {
            no_follower(why);
            return -1;
        }
    }
    g_said = NULL;
    return gfx;
}

/*
 * One settled frame. `field_ready` is the caller's own settled test, so this
 * file does not keep a second opinion about when the object table is safe.
 */
void platrevamp_follow_tick(FieldSystem *fs, int field_ready);

/* Put one on the tile the player is standing on and let FOLLOW_PLAYER walk it
 * off: the move task's first act is to notice the player has moved and step
 * onto where they were, so a follower that starts underfoot is one that starts
 * correctly rather than one that has to be placed behind a facing we would have
 * to guess.
 *
 * THIS IS THE CARTRIDGE'S OWN PLACEMENT and it was checked rather than assumed:
 * HeartGold's map change calls FollowMon_InitMapObject with the player's own
 * arrival x, y and direction (pokeheartgold `field_warp_tasks.c:287`), which
 * reaches MapObject_Create at exactly those coordinates with no offset
 * (`follow_mon.c:1899`). Seating it "behind the player" would be our invention,
 * not theirs. */
static MapObject *create_follower(FieldSystem *fs, enum MapHeaderID header,
                                  int want, const char *how)
{
    MapObject *player = MapObjectMan_GetPlayerMapObject(fs->mapObjMan);
    MapObject *obj;
    const char *where = "on your tile";
    int dir, x, z, bx, bz;

    if (player == NULL) {
        return NULL;
    }
    dir = MapObject_GetFacingDir(player);
    x = MapObject_GetX(player);
    z = MapObject_GetZ(player);

    /*
     * ONE TILE BEHIND, WHICH IS OURS AND NOT THE CARTRIDGE'S (owner's call,
     * 2026-09-08: "it's invented, but not everything can be derived").
     *
     * HeartGold puts it on the player's own tile and gets away with it because
     * of machinery around the arrival that this port has no equivalent for, so
     * copying the coordinate faithfully copies the wrong half: what a player
     * sees here is a Pokemon inside them until they take a step. Behind is
     * where it would have been anyway a moment later, and on a warp it is the
     * doorway they just came through -- so the invented placement is the one
     * that matches what the cartridge LOOKS like, which is the thing being
     * ported.
     *
     * ALWAYS BEHIND, and the ground does not get a vote on the PLACEMENT.
     * Asking terrain collision first was tried and was worse than useless: the
     * tile behind a player who just came through a door IS the door, which is
     * blocked, so all three measured arrivals declined and fell back underfoot
     * -- the exact case this exists for. Whether it is DRAWN there is a
     * separate question, and hide_while_ridden answers it: on blocked ground
     * it waits, unseen, for the player's first step to put it on real ground
     * behind them, which is the doorway emerge. On open ground it is simply
     * there, behind them, from the first frame.
     */
    x -= MapObject_GetDxFromDir(dir);
    z -= MapObject_GetDzFromDir(dir);
    where = "behind you";

    obj = MapObjectMan_AddMapObject(fs->mapObjMan, x, z, dir,
                                    want, MOVEMENT_TYPE_FOLLOW_PLAYER, header);
    if (obj == NULL) {
        /* The table is full. A missing follower is a missing sprite; the
         * engine's own answer to a full table is a NULL it writes through, and
         * the crowd cull in platrevamp_boot.c is what keeps us away from it. */
        return NULL;
    }
    MapObject_SetLocalID(obj, (u32)PLATREVAMP_FOLLOW_LOCALID);
    /* The tile rule applies here too now. It was off at creation while the
     * follower was created ON the player -- hiding it then would have hidden
     * it for the whole arrival, which is when it should be seen coming through
     * the door. It is created BEHIND them since, so the only way it is on their
     * tile at this point is something having gone wrong, and a Pokemon drawn
     * inside the trainer for even a frame is the thing being fixed. */
    hide_while_ridden(fs, obj, 1);
    g_gfx = want;
    /* WHICH OF THE TWO SEATED IT, because that is the whole of the door
     * behaviour and a log that does not say cannot be read afterwards. */
    printf("platrevamp: follower gfx %d at (%d,%d), %s, %s\n", want,
           MapObject_GetX(obj), MapObject_GetZ(obj), how, where);
    fflush(stdout);
    return obj;
}

/*
 * THE FOLLOWER HAS TO EXIST WHILE THE DOOR IS STILL OPENING, or it never comes
 * through one.
 *
 * A Platinum map change is a FieldTask from end to end (`field_map_change.c`:
 * FieldTask_ChangeMap, FieldTransition_StartMapAndFadeInFieldWarp,
 * FieldTask_FadeInFieldWarp), and the rest of this file only runs on a SETTLED
 * field -- `fs->task == NULL`. So until this existed the follower could not be
 * created until the whole arrival was over: it appeared underfoot at the
 * player's final tile, invisible, and was first seen when the player took
 * their next step. From the other side of the screen that is a follower that
 * resets at every door, which is what the owner reported (2026-09-08).
 *
 * HeartGold creates it in map SETUP -- before the arrival animation -- so the
 * object is there for the fade-in and steps onto the doorway as the player
 * walks out of it. This is that moment, as near as this mod can stand to it.
 *
 * ONCE PER MAP, AND NOT BY ASKING WHETHER ONE IS SEATED. Under a task
 * MapObjMan_LocalMapObjByIndex wants MAP_OBJ_STATUS_0 and finds nothing, so
 * `seated()` answers NULL for the whole arrival and a lookup-driven create
 * would add a follower every frame of the fade. `g_arrived` is the answer
 * instead, cleared by forget() when the map stops running, which is exactly
 * once per map.
 *
 * A CHILD PROCESS IS NOT AN ARRIVAL. An application over the field -- the bag,
 * a battle -- also leaves the map running with this file's gate shut, and
 * seating into one would be putting an object on a map somebody else is
 * drawing over. Only the task-without-an-application case is a warp.
 */
static void seat_on_arrival(FieldSystem *fs)
{
    enum MapHeaderID header;
    int want;

    if (g_arrived || FieldSystem_HasChildProcess(fs)) {
        return;
    }
    header = fs->location != NULL ? fs->location->mapHeaderID
                                  : (enum MapHeaderID)0;
    want = want_gfx(fs, header);
    if (want < 0) {
        return;
    }
    /* Whatever happens, this map has had its one attempt: a table that was
     * full on the arrival frame is not a reason to try again every frame of
     * the fade, and the settled tick below is the second chance. */
    g_arrived = 1;
    (void)create_follower(fs, header, want, "arriving");
}

void platrevamp_follow_tick(FieldSystem *fs, int field_ready)
{
    enum MapHeaderID header;
    MapObject *obj;
    MapObject *player;
    int want;

    if (fs == NULL || fs->mapObjMan == NULL) {
        forget();
        return;
    }
    if (!field_ready) {
        /* The map going away is what ends a seat, not a dialog box: a message
         * is a field task and the objects come back after it. Only a field that
         * is no longer running its map has really lost ours. */
        if (!FieldSystem_IsRunningFieldMap(fs)) {
            forget();
            return;
        }
        /* The map is up and something is still running on it -- on an arrival
         * that is the warp's own task, and this is the one moment the follower
         * has to exist for. */
        seat_on_arrival(fs);
        return;
    }

    /* FieldSystem_UnkSub108_MoveMoodTowardsNeutral, which the source runs off
     * its own field control once a frame. */
    platrevamp_follow_talk_step();

    header = fs->location != NULL ? fs->location->mapHeaderID
                                  : (enum MapHeaderID)0;
    want = want_gfx(fs, header);
    obj = seated(fs);

    if (want < 0) {
        if (obj != NULL) {
            printf("platrevamp: follower put away\n");
            fflush(stdout);
            MapObject_Delete(obj);
        }
        forget();
        return;
    }

    if (obj != NULL) {
        /* A lead that changed is a different picture on the same object, which
         * is what HeartGold's FollowMon_ChangeMon does rather than respawning:
         * a respawn would put the follower back on the player's tile and lose
         * the step it was in the middle of. */
        if (g_gfx != want) {
            MapObject_SetGraphicsID(obj, (u32)want);
            printf("platrevamp: follower gfx %d -> %d\n", g_gfx, want);
            fflush(stdout);
            g_gfx = want;
        }
        hide_while_ridden(fs, obj, 1);
        return;
    }

    /* Nothing seated, and the map is settled: an arrival that could not seat
     * one -- a full table, a party that only became walkable since -- gets its
     * second chance here. */
    (void)create_follower(fs, header, want, "on a settled map");
}

/* Called when the world is left, so a new session does not believe in the last
 * one's follower. */
void platrevamp_follow_reset(void);

void platrevamp_follow_reset(void)
{
    forget();
    g_said = NULL;
    platrevamp_follow_talk_reset();
}
