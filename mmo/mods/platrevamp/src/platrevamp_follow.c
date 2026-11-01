/*
 * platrevamp_follow.c -- the Pokemon that walks behind you: HeartGold's own.
 *
 * This is pokeheartgold's src/follow_mon.c, routine for routine, on this
 * engine's map objects. Nothing about where the follower is put, when it is
 * shown, how it is hidden on a bike or turned away by a map is decided here;
 * every one of those is the cartridge's line, and where this game's API has a
 * different name for the same bit the name is the only thing that changed.
 *
 * WHAT THE OTHER FILES ARE. The movement -- the follower is DRIVEN by the
 * player's steps rather than watching them -- is platrevamp_follow_move.c, from
 * src/map_object_follow.c. The ball it goes into and comes out of is
 * platrevamp_follow_fx.c, from src/field/field_follow_mon_ball.c. The talk is
 * platrevamp_follow_talk.c. This file is the object: who follows, what it looks
 * like, whether this map takes it, and the two entry points the map change
 * calls (FollowMon_InitMapObject on a new map, FollowMon_ChangeMon on a field
 * put back after a battle or a menu).
 *
 * WHAT IS THIS GAME'S AND NOT THE CARTRIDGE'S, all of it in mmo/docs/DIVERGENCE.md:
 *
 *   the picture     HeartGold's sprite id is one of its own; here a follower is
 *                   an appended graphics id out of a filled content package
 *                   (src/follower.c does FollowMon_GetSpriteID's arithmetic).
 *                   A player who has not filled a package gets no follower and
 *                   one line saying so.
 *
 *   a map of THIS   HeartGold's rule is a two-bit field on every one of its map
 *   game            headers, and a ported map answers with that byte. Platinum's
 *                   headers have no such field; those maps answer with the rule
 *                   HeartGold's 540 headers describe (platrevamp_follow_talk_map_mode
 *                   and platinum_follow_mode below).
 *
 *   the party is    HeartGold re-reads the lead when the party menu closes
 *   the server's    (followMon.unk15). Here the lead can change with no menu
 *                   at all, so the settled tick asks once a frame whether the
 *                   lead is still the Pokemon that was seated, and runs
 *                   FollowMon_ChangeMon's own re-homing when it is not. That
 *                   re-homing therefore runs with the map drawing, which the
 *                   source's never does: the picture is changed through the
 *                   engine's live path (set_gfx below), and a lead this build
 *                   has no follower for takes the object off the map instead
 *                   of leaving it standing where it was.
 *
 * origin: decomp | pokeheartgold src/follow_mon.c: FollowMon_InitMapObject,
 * FollowMon_ChangeMon, FollowMon_CreateMapObject, FollowMon_IsActive,
 * FollowMon_IsVisible, FollowMon_GetPermission,
 * FollowMon_GetPermissionBySpeciesAndMap, FollowMon_DiglettPermissionCheck,
 * FollowMon_SetObjectParams, FollowMon_SetObjectShiny, FollowMon_SetObjectForm,
 * FollowMon_HideUntilStep..FollowMon_GetHopMovement (the param-2 bit field), FollowMon_SetVisibleFlag,
 * FollowMon_Hide; src/save_follow_mon.c; src/field_warp_tasks.c:271 (a warp
 * clears the inhibit); src/field/field_follow_mon.c FollowMon_MarkForRecreate/FollowMon_RecreateForMap
 * (the re-evaluation), FollowMon_GetShapeParamHigh/FollowMon_GetShapeParamLow/FollowMonObject_IsLarge (the three
 * tp_param readers).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "generated/movement_types.h"

#include "field/field_system.h"
#include "field_system.h"

#include "constants/map_object.h"
#include "constants/player_avatar.h"
#include "map_header.h"
#include "map_object.h"
#include "map_object_move.h"
#include "party.h"
#include "player_avatar.h"
#include "pokemon.h"
#include "save_player.h"
#include "savedata.h"
#include "system_flags.h"

#include "pc_modfs.h"

#include "../../../include/follower.h"
#include "../../../include/species_port.h"
#include "platrevamp_follow_internal.h"

/* platrevamp_follow_talk.c. The mood belongs to the lead this file seats and
 * decays one step a field frame (FieldSystem_UnkSub108_MoveMoodTowardsNeutral). */
void platrevamp_follow_talk_step(void);
void platrevamp_follow_talk_reset(void);
int platrevamp_follow_talk_map_mode(enum MapHeaderID header);
int platrevamp_follow_talk_tp_param(int gfx, unsigned char out[4]);

static platrevamp_follow_mon g_follow;

platrevamp_follow_mon *platrevamp_follow_state(void)
{
    return &g_follow;
}

/* WHY THERE IS NO FOLLOWER, SAID ONCE PER REASON. Declining quietly is
 * indistinguishable from not running at all, which cost an afternoon once. */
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

/* FollowMon_GetMapObject. HeartGold keeps the pointer; this game's object
 * table is torn down by the map change, so the object is found by the id
 * FollowMon_CreateMapObject gave it rather than held. */
MapObject *platrevamp_follow_object(FieldSystem *fs)
{
    if (fs == NULL || fs->mapObjMan == NULL) {
        return NULL;
    }
    return MapObjMan_LocalMapObjByIndex(fs->mapObjMan, PLATREVAMP_FOLLOW_ID);
}

/* ------------------------------------------------------------------ *
 *  The param-2 bit field: FollowMon_HideUntilStep .. FollowMon_GetHopMovement
 * ------------------------------------------------------------------ */

static int bits_get(MapObject *obj)
{
    return MapObject_GetDataAt(obj, FOLLOW_PARAM_BITS);
}

static void bits_set(MapObject *obj, int v)
{
    MapObject_SetDataAt(obj, v, FOLLOW_PARAM_BITS);
}

/* FollowMon_SetObjectShiny: bit 0. */
static void shiny_set(MapObject *obj, int on)
{
    int v = (u32)(bits_get(obj) >> 1) << 1;

    if (on) {
        v |= 1;
    }
    bits_set(obj, v);
}

/* FollowMon_SetHideUntilStepBit: bit 1, "hidden by the follow logic and waiting to be shown". */
void platrevamp_follow_bit1_set(MapObject *obj, int on)
{
    int v = bits_get(obj);
    int b0 = v & 1;
    u32 rest = (u32)v >> 2;

    v = (int)(rest << 2);
    v |= (on ? 1 : 0) << 1;
    v |= b0;
    bits_set(obj, v);
}

int platrevamp_follow_bit1_get(MapObject *obj)
{
    return (bits_get(obj) >> 1) & 1;
}

/* FollowMon_SetPendingHop: bits 8-9, the facing remembered across a ledge jump. */
void platrevamp_follow_pending_set(MapObject *obj, int dir)
{
    int v = bits_get(obj);
    u16 high = (u16)((u16)(v >> 10) << 10);

    v = (u8)v;
    v |= high | ((dir & 3) << 8);
    bits_set(obj, v);
}

int platrevamp_follow_pending_get(MapObject *obj)
{
    return (bits_get(obj) >> 8) & 3;
}

/* FollowMon_SetHopMovement: bits 10-15, the action a catch-up step repeats. */
void platrevamp_follow_stored_anim_set(MapObject *obj, int a)
{
    int v = bits_get(obj);
    u32 low = (u32)v & 0x3FF;

    if (a > 23) {
        printf("platrevamp: follower stored action %d is past the 23 the field holds\n", a);
        fflush(stdout);
    }
    v = (int)((a << 10) | (u8)low);
    bits_set(obj, v);
}

int platrevamp_follow_stored_anim_get(MapObject *obj)
{
    return (bits_get(obj) >> 10) & 0x3F;
}

/* FollowMon_SetReleaseBallPending: bit 2, "come out of the ball when next shown". */
void platrevamp_follow_wants_ball_set(MapObject *obj, int on)
{
    int v = bits_get(obj);
    int a = v & 3;
    u32 b = (u32)v >> 3;

    v = (int)((b << 3) | ((on ? 1 : 0) << 2));
    v |= a;
    bits_set(obj, v);
}

int platrevamp_follow_wants_ball_get(MapObject *obj)
{
    return (bits_get(obj) >> 2) & 1;
}

/* FollowMon_SetVisibleFlag: this game's HIDE bit is HeartGold's "VISIBLE" flag (bit 9 in
 * both), and flag 19 rides with it. */
void platrevamp_follow_set_hidden_flags(MapObject *obj, int on)
{
    MapObject_SetHidden(obj, on ? 1 : 0);
    sub_02062DB4(obj, on ? 1 : 0);
}

/* FollowMon_HideUntilStep. */
void platrevamp_follow_hide(MapObject *obj, int on)
{
    platrevamp_follow_set_hidden_flags(obj, on);
    platrevamp_follow_bit1_set(obj, on ? 1 : 0);
}

/* FollowMon_Hide: hidden, and NOT waiting to be shown by the follow logic. */
void platrevamp_follow_hide_quiet(FieldSystem *fs)
{
    MapObject *obj = platrevamp_follow_object(fs);

    if (obj == NULL) {
        return;
    }
    platrevamp_follow_hide(obj, 1);
    platrevamp_follow_bit1_set(obj, 0);
}

/* FollowMonObject_IsLarge / FollowMon_GetShapeParamLow / FollowMon_GetShapeParamHigh: the three fields of
 * tp_param that ride in data slot 1, read only off the follower itself. */
int platrevamp_follow_is_large(MapObject *obj)
{
    if (MapObject_GetLocalID(obj) != PLATREVAMP_FOLLOW_ID) {
        return 0;
    }
    return ((u16)MapObject_GetDataAt(obj, FOLLOW_PARAM_TP) >> 8) & 0xF;
}

int platrevamp_follow_dip_class(MapObject *obj)
{
    if (MapObject_GetLocalID(obj) != PLATREVAMP_FOLLOW_ID) {
        return 0;
    }
    return (u8)MapObject_GetDataAt(obj, FOLLOW_PARAM_TP) & 0xF;
}

int platrevamp_follow_no_dip(MapObject *obj)
{
    if (MapObject_GetLocalID(obj) != PLATREVAMP_FOLLOW_ID) {
        return 0;
    }
    return ((u8)MapObject_GetDataAt(obj, FOLLOW_PARAM_TP) >> 4) & 0xF;
}

int platrevamp_follow_species_of(MapObject *obj)
{
    return MapObject_GetDataAt(obj, FOLLOW_PARAM_SPECIES);
}

/* ------------------------------------------------------------------ *
 *  Who follows, and what it looks like
 * ------------------------------------------------------------------ */

/* CountAlivePokemon, GetFirstAliveMonInParty, GetFirstNonEggInParty. */
static int party_alive(Party *party)
{
    int n = Party_GetCurrentCount(party);
    int i, alive = 0;

    for (i = 0; i < n; i++) {
        Pokemon *mon = Party_GetPokemonBySlotIndex(party, i);

        if (mon != NULL && !Pokemon_GetValue(mon, MON_DATA_IS_EGG, NULL)
            && Pokemon_GetValue(mon, MON_DATA_HP, NULL) > 0) {
            alive++;
        }
    }
    return alive;
}

static Pokemon *party_first_alive(Party *party)
{
    int n = Party_GetCurrentCount(party);
    int i;

    for (i = 0; i < n; i++) {
        Pokemon *mon = Party_GetPokemonBySlotIndex(party, i);

        if (mon != NULL && !Pokemon_GetValue(mon, MON_DATA_IS_EGG, NULL)
            && Pokemon_GetValue(mon, MON_DATA_HP, NULL) > 0) {
            return mon;
        }
    }
    return NULL;
}

static Pokemon *party_first_non_egg(Party *party)
{
    int n = Party_GetCurrentCount(party);
    int i;

    for (i = 0; i < n; i++) {
        Pokemon *mon = Party_GetPokemonBySlotIndex(party, i);

        if (mon != NULL && !Pokemon_GetValue(mon, MON_DATA_IS_EGG, NULL)) {
            return mon;
        }
    }
    return NULL;
}

static Party *party_of(FieldSystem *fs)
{
    if (fs->saveData == NULL) {
        return NULL;
    }
    return SaveData_GetParty(fs->saveData);
}

/* Which graphics id draws this Pokemon, in this game's own band. -1 says the
 * table or the package has nothing for it, and says why. */
static int gfx_for(Pokemon *mon, int *species_out, int *form_out,
                   int *gender_out, int *shiny_out)
{
    int species = mmo_species_port_wire_id((int)Pokemon_GetValue(mon, MON_DATA_SPECIES, NULL));
    int form = (int)Pokemon_GetValue(mon, MON_DATA_FORM, NULL);
    int gender = (int)Pokemon_GetValue(mon, MON_DATA_GENDER, NULL);
    int shiny = Pokemon_IsShiny(mon) ? 1 : 0;
    int gfx = mmo_follower_gfx(species, form, gender, shiny);
    struct pc_modfs_billboard row;

    *species_out = species;
    *form_out = form;
    *gender_out = gender;
    *shiny_out = shiny;
    if (gfx < 0) {
        no_follower("this species has no follower in the table");
        return -1;
    }
    if (!pc_modfs_billboard(gfx, &row)) {
        no_follower("no package carries this one; fill one with"
                    " tools/portfollow.py");
        return -1;
    }
    return gfx;
}

/* FollowMon_GetSizeParamBySpecies: tp_param byte 1 of the species' FIRST
 * sprite (the source indexes by SpeciesToOverworldModelIndexOffset, not by
 * the form's own sprite), read out of the carried table. */
static int size_param_by_species(int species)
{
    int gfx = mmo_follower_gfx(species, 0, 0, 0);
    unsigned char tp[4];

    if (gfx < 0 || !platrevamp_follow_talk_tp_param(gfx, tp)) {
        return 0;
    }
    return tp[1];
}

/* FollowMon_DiglettPermissionCheck. The eleven Bell Tower maps ride as bit 2
 * of the carried follow-mode byte (tools/portfollow.py), so the switch on map
 * ids is one bit test here. */
#define FOLLOW_MODE_PREVENT         0
#define FOLLOW_MODE_HEIGHT_RESTRICT 1
#define FOLLOW_MODE_ALLOW           2
#define FOLLOW_MODE_MASK            3
#define FOLLOW_NO_DIGLETT           4

/* A map of THIS game has no followMode byte. HeartGold's 540 headers say what
 * the rule is (tabulated 2026-09-10, src/data/map_headers.h): every route and
 * town ALLOW, every cave ALLOW unless it is a building that happens to be
 * typed cave, every interior HEIGHT_RESTRICT, and PREVENT for the rooms where
 * nobody walks -- the Union Room, the Wi-Fi rooms, the Battle Tower and the
 * Frontier facilities, the Hall of Fame, the Global Terminal. That rule,
 * applied to this game's map types and this game's names for those rooms. */
static int platinum_follow_mode(enum MapHeaderID header)
{
    if (MapHeader_IsUnionRoom(header)) {
        return FOLLOW_MODE_PREVENT;
    }
    switch ((int)header) {
    case MAP_HEADER_COMMUNICATION_CLUB_COLOSSEUM_2P:
    case MAP_HEADER_COMMUNICATION_CLUB_COLOSSEUM_4P:
    case MAP_HEADER_BATTLE_TOWER:
    case MAP_HEADER_BATTLE_TOWER_ELEVATOR:
    case MAP_HEADER_BATTLE_TOWER_CORRIDOR:
    case MAP_HEADER_BATTLE_TOWER_CORRIDOR_MULTI:
    case MAP_HEADER_BATTLE_TOWER_BATTLE_ROOM:
    case MAP_HEADER_BATTLE_TOWER_MULTI_BATTLE_ROOM:
    case MAP_HEADER_POKEMON_LEAGUE_HALL_OF_FAME:
    case MAP_HEADER_GLOBAL_TERMINAL_1F:
        return FOLLOW_MODE_PREVENT;
    default:
        break;
    }
    if (MapHeader_IsOutdoors(header) || MapHeader_IsCave(header)) {
        return FOLLOW_MODE_ALLOW;
    }
    return FOLLOW_MODE_HEIGHT_RESTRICT;
}

static int follow_mode_of(enum MapHeaderID header)
{
    int mode = platrevamp_follow_talk_map_mode(header);

    return mode >= 0 ? mode : platinum_follow_mode(header);
}

/* FollowMon_GetPermissionBySpeciesAndMap. */
int platrevamp_follow_permission_for(int species, int header)
{
    int mode = follow_mode_of((enum MapHeaderID)header);

    if ((species == 50 || species == 51) && (mode & FOLLOW_NO_DIGLETT)) {
        return 0;
    }
    switch (mode & FOLLOW_MODE_MASK) {
    case FOLLOW_MODE_PREVENT:
        return 0;
    case FOLLOW_MODE_HEIGHT_RESTRICT:
        return size_param_by_species(species) ? 0 : 1;
    case FOLLOW_MODE_ALLOW:
    default:
        return 1;
    }
}

/* FollowMon_GetPermission: on the map the save block remembers, which is the
 * map being LEFT while a warp is in flight. */
int platrevamp_follow_permission(FieldSystem *fs)
{
    MapObject *obj = platrevamp_follow_object(fs);

    if (obj == NULL) {
        return 0;
    }
    return platrevamp_follow_permission_for(platrevamp_follow_species_of(obj),
                                         g_follow.saved_map);
}

/* FollowMon_IsActive. */
int platrevamp_follow_is_active(FieldSystem *fs)
{
    Party *party;

    if (!g_follow.active || platrevamp_follow_object(fs) == NULL) {
        return 0;
    }
    party = party_of(fs);
    return party != NULL && party_alive(party) != 0;
}

/* FollowMon_IsVisible: active and the hidden flag CLEAR. */
int platrevamp_follow_is_visible(FieldSystem *fs)
{
    MapObject *obj;

    if (!platrevamp_follow_is_active(fs)) {
        return 0;
    }
    obj = platrevamp_follow_object(fs);
    return obj != NULL && !MapObject_IsHidden(obj);
}

/* FollowMon_SetObjectParams. tp_param's four bytes cross with the art, so
 * data slot 1 carries exactly what FollowMon_SetObjectForm wrote. */
static void set_object_params(MapObject *obj, int gfx, int species, int shiny)
{
    unsigned char tp[4] = { 0, 0, 0, 0 };

    shiny_set(obj, shiny);
    if (!platrevamp_follow_talk_tp_param(gfx, tp)) {
        static int said;

        if (!said) {
            said = 1;
            printf("platrevamp: no tp_param for follower gfx %d (an older package);"
                   " every follower is treated as small\n", gfx);
            fflush(stdout);
        }
    }
    MapObject_SetDataAt(obj, (tp[1] << 8) | tp[2], FOLLOW_PARAM_TP);
    MapObject_SetDataAt(obj, species, FOLLOW_PARAM_SPECIES);
}

/* THE PICTURE, CHANGED ON A MAP THAT IS ALREADY DRAWING ONE. HeartGold only
 * ever re-homes the follower with the map objects' draw down -- a battle there
 * rebuilds them -- so the source's plain sprite-id write is all it needs, and
 * the field restore below is that same moment. Here the lead also changes with
 * the map up, and then the id on its own changes nothing anybody can see: the
 * species that was loaded keeps drawing, so the Pokemon that just fainted goes
 * on walking behind the player. sub_02061AD4 takes the loaded draw down first
 * and builds the new one, which is what every other live graphics change in
 * this build uses (platrevamp_boot.c's body and appearance seats); with no draw
 * yet it falls through to the same plain write the source does. */
static void set_gfx(MapObject *obj, int gfx)
{
    if ((int)MapObject_GetGraphicsID(obj) == gfx) {
        return;
    }
    if (sub_02062DFC(obj)) {
        sub_02061AD4(obj, gfx);
    } else {
        MapObject_SetGraphicsID(obj, (u32)gfx);
    }
}

/* FieldSystem_SetFollowerPokeParam. */
static void remember(int species, int form, int shiny, int gender, u32 personality)
{
    g_follow.species = species;
    g_follow.shiny = shiny;
    g_follow.form = form;
    g_follow.gender = gender;
    g_follow.personality = personality;
}

/* FollowMon_Clear. */
static void clear_state(void)
{
    g_follow.active = 0;
    g_follow.refuse_pending = 0;
    g_follow.arm_anim = 0;
    g_follow.arm_x = 0;
    g_follow.arm_z = 0;
    g_follow.arm_state = 0;
}

/* FollowMon_CreateMapObject: on the player's own tile, hidden, with the
 * driven movement type and the id every script finds it by. */
static MapObject *create_map_object(FieldSystem *fs, int gfx, int species,
                                    int shiny, int dir, int x, int z)
{
    enum MapHeaderID header = fs->location != NULL ? fs->location->mapHeaderID
                                                   : (enum MapHeaderID)0;
    MapObject *obj = MapObjectMan_AddMapObject(fs->mapObjMan, x, z, dir, gfx,
                                               MOVEMENT_TYPE_FOLLOW_PLAYER, header);

    if (obj == NULL) {
        /* The source asserts; a full table here is a missing sprite and the
         * crowd cull in platrevamp_boot.c is what keeps us away from it. */
        printf("platrevamp: the object table has no seat for the follower\n");
        fflush(stdout);
        return NULL;
    }
    MapObject_SetLocalID(obj, PLATREVAMP_FOLLOW_ID);
    MapObject_SetTrainerType(obj, 0);
    MapObject_SetFlag(obj, 0);
    /* std_following_mon: the A press is taken in C before any script
     * (platrevamp_follow_talk_try), so the object carries no script id here. */
    MapObject_SetScript(obj, 0);
    MapObject_SetDataAt(obj, 0, FOLLOW_PARAM_BITS);
    set_object_params(obj, gfx, species, shiny);
    MapObject_SetMovementRangeX(obj, -1);
    MapObject_SetMovementRangeZ(obj, -1);
    MapObject_SetStatusFlagOn(obj, MAP_OBJ_STATUS_13);
    MapObject_SetFlagIsPersistent(obj, TRUE);
    MapObject_SetStatusFlagOff(obj, MAP_OBJ_STATUS_PAUSE_ANIMATION | MAP_OBJ_STATUS_LOCK_DIR);
    MapObject_SetDynamicHeightCalculationEnabled(obj, 1);
    platrevamp_follow_hide(obj, 1);
    platrevamp_follow_move_bind(obj, FOLLOW_TYPE_DRIVEN);
    return obj;
}

/* FollowMon_InitMapObject. Called where the source calls it: as the map's
 * objects are created, before the zone's own people, with the player's
 * arrival tile and facing. */
void platrevamp_follow_init_map_object_at(FieldSystem *fs, int x, int z, int dir,
                                       int header);

void platrevamp_follow_init_map_object(FieldSystem *fs)
{
    if (fs == NULL || fs->location == NULL) {
        return;
    }
    platrevamp_follow_init_map_object_at(fs, fs->location->x, fs->location->z,
                                      fs->location->faceDirection,
                                      fs->location->mapHeaderID);
}

void platrevamp_follow_init_map_object_at(FieldSystem *fs, int x, int z, int dir,
                                       int header)
{
    Party *party;
    Pokemon *mon;
    int species, form, gender, shiny, gfx, state;
    MapObject *obj;

    clear_state();
    g_follow.unused2 = 0;
    if (fs == NULL || fs->mapObjMan == NULL) {
        return;
    }
    party = party_of(fs);
    if (party == NULL || Party_GetCurrentCount(party) == 0) {
        no_follower("party holds 0");
        return;
    }
    mon = party_alive(party) == 0 ? party_first_non_egg(party)
                                  : party_first_alive(party);
    if (mon == NULL) {
        no_follower("the party holds nothing that can walk");
        return;
    }
    gfx = gfx_for(mon, &species, &form, &gender, &shiny);
    if (gfx < 0) {
        return;
    }
    if (!platrevamp_follow_permission_for(species, header)) {
        no_follower("this map takes none (its game's followMode)");
        return;
    }
    obj = create_map_object(fs, gfx, species, shiny, dir, x, z);
    if (obj == NULL) {
        return;
    }
    g_follow.active = 1;
    remember(species, form, shiny, gender, Pokemon_GetValue(mon, MON_DATA_PERSONALITY, NULL));
    g_said = NULL;
    printf("platrevamp: follower gfx %d seated at (%d,%d), hidden, on the player\n",
           gfx, x, z);
    fflush(stdout);

    state = fs->playerAvatar != NULL ? PlayerAvatar_GetPlayerState(fs->playerAvatar)
                                     : PLAYER_AVATAR_WALKING;
    if (state == PLAYER_AVATAR_CYCLING || state == PLAYER_AVATAR_SURFING) {
        g_follow.unused2 = 2;
        platrevamp_follow_hide_quiet(fs);
        platrevamp_follow_switch_type(fs, FOLLOW_TYPE_LOCKSTEP);
    } else {
        g_follow.unused2 = 1;
    }
    if (g_follow.inhibit) {
        platrevamp_follow_hide_quiet(fs);
    }
}

/* FollowMon_ChangeMon: a field put back with its objects (after a battle,
 * a menu, an application) keeps the follower object and re-homes the lead
 * onto it. The source reads the first ALIVE member here, with no egg
 * fallback; so does this. */
void platrevamp_follow_change_mon(FieldSystem *fs)
{
    Party *party;
    Pokemon *mon;
    MapObject *obj;
    int species, form, gender, shiny, gfx, header, state;

    clear_state();
    if (fs == NULL || fs->mapObjMan == NULL || fs->location == NULL) {
        return;
    }
    party = party_of(fs);
    if (party == NULL || Party_GetCurrentCount(party) == 0) {
        no_follower("party holds 0");
        return;
    }
    mon = party_first_alive(party);
    if (mon == NULL) {
        no_follower("the party holds nothing that can walk");
        return;
    }
    header = fs->location->mapHeaderID;
    gfx = gfx_for(mon, &species, &form, &gender, &shiny);
    obj = platrevamp_follow_object(fs);
    /* A LEAD NOTHING CAN DRAW PUTS THE FOLLOWER AWAY. HeartGold's sprite id
     * never fails -- a species it does not know answers Bulbasaur -- so the
     * source has no such case; here a species past its table, which is every
     * Gen 5 member of a server party, has no follower at all and gfx_for has
     * already said so. The object has to GO. Leaving it standing left the tick
     * asking the same question every settled frame, and the clear_state at the
     * top of this wipes the step the player just armed each time round, so the
     * Pokemon that was there froze on its tile and never walked again: which is
     * what a lead fainting onto an undrawable second member looked like. */
    if (gfx < 0) {
        if (obj != NULL) {
            MapObject_Delete(obj);
        }
        g_follow.active = 0;
        return;
    }
    if (platrevamp_follow_permission_for(species, header)) {
        if (obj == NULL) {
            g_follow.refuse_pending = 1;
            return;
        }
        g_follow.active = 1;
        remember(species, form, shiny, gender, Pokemon_GetValue(mon, MON_DATA_PERSONALITY, NULL));
        set_object_params(obj, gfx, species, shiny);
        set_gfx(obj, gfx);
        /* The restore rebinds every object's movement from the engine's own
         * table; this puts the source's follow back on it. */
        platrevamp_follow_move_bind(obj, platrevamp_follow_type());
        state = fs->playerAvatar != NULL ? PlayerAvatar_GetPlayerState(fs->playerAvatar)
                                         : PLAYER_AVATAR_WALKING;
        if (state == PLAYER_AVATAR_CYCLING || state == PLAYER_AVATAR_SURFING) {
            g_follow.unused2 = 2;
            platrevamp_follow_set_hidden_flags(obj, 1);
        } else {
            g_follow.unused2 = 1;
        }
        if (platrevamp_follow_bit1_get(obj)) {
            platrevamp_follow_set_hidden_flags(obj, 1);
        }
        if (g_follow.inhibit) {
            platrevamp_follow_hide_quiet(fs);
        }
        sub_02062D80(obj, 0);
    } else if (obj != NULL) {
        remember(species, form, shiny, gender, Pokemon_GetValue(mon, MON_DATA_PERSONALITY, NULL));
        set_object_params(obj, gfx, species, shiny);
        set_gfx(obj, gfx);
        platrevamp_follow_move_bind(obj, platrevamp_follow_type());
        g_follow.active = 1;
        g_follow.refuse_pending = 1;
    }
}

/* FollowMon_RecreateForMap: the re-evaluation the source runs when its party menu
 * closes (FollowMon_MarkForRecreate asks for it). No follower and a lead that may walk
 * -> FollowMon_InitMapObject; one that the map now refuses -> gone. */
static void reevaluate(FieldSystem *fs)
{
    MapObject *obj = platrevamp_follow_object(fs);

    if (!g_follow.refuse_pending) {
        return;
    }
    if (!g_follow.active || obj == NULL) {
        PlayerAvatar *av = fs->playerAvatar;

        if (av != NULL && fs->location != NULL) {
            platrevamp_follow_init_map_object_at(fs, PlayerAvatar_GetXPos(av),
                                              PlayerAvatar_GetZPos(av),
                                              PlayerAvatar_GetFacingDir(av),
                                              fs->location->mapHeaderID);
        }
    } else if (!platrevamp_follow_permission_for(platrevamp_follow_species_of(obj),
                                              fs->location->mapHeaderID)) {
        printf("platrevamp: follower put away (this map turns it away)\n");
        fflush(stdout);
        MapObject_Delete(obj);
        g_follow.active = 0;
    }
    g_follow.refuse_pending = 0;
}

/* THE LEAD CAN CHANGE WITHOUT A MENU HERE. The party is the server's, and a
 * trade, a box move or a faint the server settled reaches this client as new
 * party bytes and nothing else. HeartGold has no such path, so it asks only
 * when its own menu closes; this asks once a settled frame whether the lead
 * is still the seated one, and when it is not runs the source's own two
 * answers: ChangeMon re-homes an existing object, and a party that has
 * nobody seated is FollowMon_InitMapObject's question. */
static void notice_party(FieldSystem *fs)
{
    Party *party = party_of(fs);
    Pokemon *mon;
    MapObject *obj = platrevamp_follow_object(fs);

    if (party == NULL) {
        return;
    }
    mon = party_alive(party) == 0 ? party_first_non_egg(party) : party_first_alive(party);
    if (mon == NULL) {
        if (obj != NULL) {
            printf("platrevamp: follower put away (the party holds nothing that can walk)\n");
            fflush(stdout);
            MapObject_Delete(obj);
        }
        g_follow.active = 0;
        return;
    }
    if (obj == NULL) {
        if (!g_follow.active) {
            g_follow.refuse_pending = 1;
        }
        return;
    }
    if (mmo_species_port_wire_id((int)Pokemon_GetValue(mon, MON_DATA_SPECIES, NULL)) != g_follow.species) {
        platrevamp_follow_change_mon(fs);
    } else if (Pokemon_GetValue(mon, MON_DATA_PERSONALITY, NULL) != g_follow.personality
               || (int)Pokemon_GetValue(mon, MON_DATA_FORM, NULL) != g_follow.form
               || (Pokemon_IsShiny(mon) ? 1 : 0) != g_follow.shiny) {
        platrevamp_follow_change_mon(fs);
    }
}

/* Save_FollowMon_SetInhibitFlagState, from ScrCmd_SetFollowMonInhibitState.
 * A warp clears it (field_warp_tasks.c:271). */
void platrevamp_follow_set_inhibit(FieldSystem *fs, int on);
void platrevamp_follow_set_inhibit(FieldSystem *fs, int on)
{
    (void)fs;
    g_follow.inhibit = on ? 1 : 0;
}

void platrevamp_follow_warp_clears_inhibit(void);
void platrevamp_follow_warp_clears_inhibit(void)
{
    g_follow.inhibit = 0;
}

/* Save_FollowMon_SetMapID. */
void platrevamp_follow_save_map(int header);
void platrevamp_follow_save_map(int header)
{
    g_follow.saved_map = header;
}

/* One settled frame. `field_ready` is the caller's own settled test. The
 * source runs the mood decay off its field control; this does the same. */
/* TWO FOLLOWERS ON ONE TILE.
 *
 * A scripted npc partner walks on the tile behind the player, and so does the
 * follower, so with both out they are drawn on top of each other (owner,
 * 2026-09-15). This is a seam of the hybrid rather than a bug in either half:
 * HeartGold's own partner scenes put the Pokemon away themselves, with the
 * inhibit command, because HeartGold has a follower to put away. Platinum's
 * partner scenes (Cheryl, Mira, Riley, Marley, Buck) say nothing at all,
 * because Platinum has no follower, and those are the scenes this game runs.
 * So the rule the data does not carry is carried here instead.
 *
 * The flag is the engine's own "a partner is present", set and cleared by the
 * script commands Platinum's partner scenes already use
 * (scrcmd_system_flags.c), so this follows the partner exactly.
 *
 * Asserted every pass rather than on the change alone: a map change builds the
 * follower object again, and the new one knows nothing about the npc still
 * walking behind the player. Coming back is left to the step that follows, by
 * marking the follower as waiting to be shown, which is how the source reveals
 * it anywhere else: with its ball and its grass rather than by appearing. */
/* An npc is on this map AND walking behind the player.
 *
 * ASKED OF THE MAP, NOT OF THE FLAG, and the difference is a trap I built and
 * the owner walked into. FLAG_HAS_PARTNER says the STORY thinks someone is
 * following; it says nothing about whether that someone exists. A session that
 * comes back mid-escort has the flag, because it is saved, and no npc, because
 * his map object is not. Standing the follower down off the flag alone
 * therefore put the Pokemon away on every login and never brought it back:
 * there was nothing to clear the flag and nothing to share a tile with either.
 *
 * The scan skips our own follower, which wears the same movement type, and it
 * is safe here because this runs only on a settled field, where every object
 * carries MAP_OBJ_STATUS_0 and is findable. */
MapObject *platrevamp_npc_following_object(FieldSystem *fs);

MapObject *platrevamp_npc_following_object(FieldSystem *fs)
{
    MapObject *obj = NULL;
    int at = 0;

    if (fs == NULL || fs->mapObjMan == NULL) {
        return NULL;
    }
    while (MapObjectMan_FindObjectWithStatus(fs->mapObjMan, &obj, &at,
                                             MAP_OBJ_STATUS_0) == TRUE) {
        if (MapObject_GetLocalID(obj) != PLATREVAMP_FOLLOW_ID
            && MapObject_GetMovementType(obj) == (u32)MOVEMENT_TYPE_FOLLOW_PLAYER) {
            return obj;
        }
    }
    return NULL;
}

static int npc_is_following(FieldSystem *fs)
{
    if (fs->saveData == NULL
        || SystemFlag_CheckHasPartner(SaveData_GetVarsFlags(fs->saveData)) != TRUE) {
        return 0;
    }
    return platrevamp_npc_following_object(fs) != NULL;
}

static void partner_stands_the_follower_down(FieldSystem *fs)
{
    MapObject *obj;

    if (fs == NULL || fs->saveData == NULL) {
        return;
    }
    obj = platrevamp_follow_object(fs);
    if (obj == NULL) {
        return;
    }
    if (npc_is_following(fs)) {
        platrevamp_follow_hide_quiet(fs);
        if (!g_follow.partner_away) {
            g_follow.partner_away = 1;
            printf("platrevamp: an npc is walking with the player; the follower"
                   " stands down rather than share its tile\n");
        }
        return;
    }
    if (g_follow.partner_away) {
        g_follow.partner_away = 0;
        platrevamp_follow_hide(obj, 1);
        printf("platrevamp: the npc has gone; the follower comes back out\n");
    }
}

void platrevamp_follow_tick(FieldSystem *fs, int field_ready);

void platrevamp_follow_tick(FieldSystem *fs, int field_ready)
{
    if (fs == NULL || fs->mapObjMan == NULL) {
        return;
    }
    if (!field_ready) {
        return;
    }
    platrevamp_follow_talk_step();
    notice_party(fs);
    reevaluate(fs);
    partner_stands_the_follower_down(fs);
}

/* Called when the world is left, so a new session does not believe in the
 * last one's follower. */
void platrevamp_follow_reset(void);

void platrevamp_follow_reset(void)
{
    memset(&g_follow, 0, sizeof g_follow);
    g_said = NULL;
    platrevamp_follow_move_forget();
    platrevamp_follow_fx_forget();
    platrevamp_follow_talk_reset();
}
