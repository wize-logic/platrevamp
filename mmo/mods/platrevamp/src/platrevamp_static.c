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
 */

#include <stdio.h>

#include "constants/battle.h"
#include "field/field_system.h"
#include "field_system.h"
#include "map_object.h"
#include "player_avatar.h"
#include "savedata.h"
#include "vars_flags.h"

/* The site faced when the last held fight began: its band flag and its local
 * id, or -1 while no static site is in a fight. */
static int s_site_flag = -1;
static int s_site_localid = -1;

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

/* The held fight ended with the engine's result mask. Won, or the Pokemon
 * caught, takes the person off the map for good; anything else leaves them. */
void platrevamp_static_battle_ended(FieldSystem *fs, u32 result)
{
    MapObject *obj;
    int flag = s_site_flag, localid = s_site_localid;

    s_site_flag = -1;
    s_site_localid = -1;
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
    /* The server's own instance of a wild fight only ever hears RUN at the
     * end of one -- the fight is fought here -- so the win is told before
     * that RUN goes, and the server hides the site for this character. */
    {
        extern int platrevamp_static_won_send(void); /* platrevamp_boot.c */
        platrevamp_static_won_send();
    }
    printf("platrevamp: static site: the fight at flag %d is %s; the Pokemon is "
           "gone\n", flag, result == BATTLE_RESULT_WIN ? "won" : "a catch");
}
