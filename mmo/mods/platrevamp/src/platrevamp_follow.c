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

#include "constants/player_avatar.h"
#include "map_header.h"
#include "map_object.h"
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

static void forget(void)
{
    g_gfx = -1;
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
static void hide_while_ridden(FieldSystem *fs, MapObject *obj)
{
    static int hidden = -1;
    int want = ridden(fs);

    if (want != hidden) {
        hidden = want;
        printf("platrevamp: follower %s\n",
               want ? "hidden while you ride" : "back on its feet");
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
        }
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
        hide_while_ridden(fs, obj);
        return;
    }

    /* Nothing seated. Put it on the tile the player is standing on and let
     * FOLLOW_PLAYER walk it off: the move task's first act is to notice the
     * player has moved and step onto where they were, so a follower that
     * starts underfoot is one that starts correctly rather than one that has
     * to be placed behind a facing we would have to guess. */
    player = MapObjectMan_GetPlayerMapObject(fs->mapObjMan);
    if (player == NULL) {
        return;
    }

    obj = MapObjectMan_AddMapObject(fs->mapObjMan,
                                    MapObject_GetX(player),
                                    MapObject_GetZ(player),
                                    MapObject_GetFacingDir(player),
                                    want, MOVEMENT_TYPE_FOLLOW_PLAYER, header);
    if (obj == NULL) {
        /* The table is full. A missing follower is a missing sprite; the
         * engine's own answer to a full table is a NULL it writes through, and
         * the crowd cull in platrevamp_boot.c is what keeps us away from it. */
        return;
    }
    MapObject_SetLocalID(obj, (u32)PLATREVAMP_FOLLOW_LOCALID);
    hide_while_ridden(fs, obj);
    g_gfx = want;
    printf("platrevamp: follower gfx %d at (%d,%d)\n", want,
           MapObject_GetX(obj), MapObject_GetZ(obj));
    fflush(stdout);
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
