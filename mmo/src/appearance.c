/* appearance.c — the six looks.
 *
 * origin: engine | the two Platinum graphics ids. The composed looks'
 * bands, their types and their names are ours.
 */
#include <stddef.h>
#include <string.h>

#include "appearance.h"

/* WHY SIX ROWS, and where the other hundred and seven went.
 *
 * Until 2026-09-09 this catalog offered every object-event body the engine
 * could seat on a walker -- a hiker, a clown, Cynthia -- and a player who
 * picked one walked as it and fought as it. The cost was everything a body
 * is besides a walk: no run frames, no bicycle, no surf, no cast, a battle
 * back that had to be hidden because the picture did not exist, and a card
 * face borrowed from a trainer class that mostly did not exist either. The
 * owner's call was to keep what a game actually draws for its player and
 * nothing else: the boy and the girl of Platinum, of HeartGold and of Black.
 * Those three pairs have every sheet, both battle faces and a card portrait
 * of their own, and mmo/launcher/lookcompose.c composes the four this engine
 * does not ship out of the cartridges the player already owns.
 *
 * The composed rows are OFFERED and DRAWABLE here unconditionally. Whether a
 * package is actually loaded is the fused client's question, and it answers
 * it where the sprite is seated (platrevamp_look.c): a look no package serves
 * falls back to the gender's own Platinum trainer, so an old character keeps
 * walking and a machine without the packages keeps running. */

static const mmo_appearance catalog[] = {
    { MMO_APPEAR_GFX_PLAYER_M, "player_m", "PLATINUM   Lucas",
      MMO_APPEAR_GAME_PLATINUM, 0, -1, MMO_APPEAR_BODY_TYPE_BASE + 0, 1, 1, NULL },
    { MMO_APPEAR_GFX_PLAYER_F, "player_f", "PLATINUM   Dawn",
      MMO_APPEAR_GAME_PLATINUM, 1, -1, MMO_APPEAR_BODY_TYPE_BASE + 1, 1, 1, NULL },
    { MMO_APPEAR_LOOK_GFX_BASE + 0 * MMO_APPEAR_LOOK_STRIDE, "ethan", "HEARTGOLD  Ethan",
      MMO_APPEAR_GAME_HEARTGOLD, 0, 0, MMO_APPEAR_LOOK_TYPE_BASE + 0, 1, 1, NULL },
    { MMO_APPEAR_LOOK_GFX_BASE + 1 * MMO_APPEAR_LOOK_STRIDE, "lyra", "HEARTGOLD  Lyra",
      MMO_APPEAR_GAME_HEARTGOLD, 1, 1, MMO_APPEAR_LOOK_TYPE_BASE + 1, 1, 1, NULL },
    { MMO_APPEAR_LOOK_GFX_BASE + 2 * MMO_APPEAR_LOOK_STRIDE, "hilbert", "BLACK      Hilbert",
      MMO_APPEAR_GAME_BLACKWHITE, 0, 2, MMO_APPEAR_LOOK_TYPE_BASE + 2, 1, 1, NULL },
    { MMO_APPEAR_LOOK_GFX_BASE + 3 * MMO_APPEAR_LOOK_STRIDE, "hilda", "BLACK      Hilda",
      MMO_APPEAR_GAME_BLACKWHITE, 1, 3, MMO_APPEAR_LOOK_TYPE_BASE + 3, 1, 1, NULL },
};

#define CATALOG_COUNT ((int)(sizeof catalog / sizeof catalog[0]))

int mmo_appearance_count(void)
{
    return CATALOG_COUNT;
}

const mmo_appearance *mmo_appearance_at(int index)
{
    if (index < 0 || index >= CATALOG_COUNT)
        return NULL;
    return &catalog[index];
}

const mmo_appearance *mmo_appearance_by_name(const char *name)
{
    int i;

    if (!name)
        return NULL;
    for (i = 0; i < CATALOG_COUNT; i++)
        if (strcmp(catalog[i].name, name) == 0)
            return &catalog[i];
    return NULL;
}

const mmo_appearance *mmo_appearance_by_gfx(int gfx)
{
    int i;

    for (i = 0; i < CATALOG_COUNT; i++)
        if (catalog[i].gfx == gfx)
            return &catalog[i];
    return NULL;
}

int mmo_appearance_gender_gfx(int gender)
{
    return (gender & 1) ? MMO_APPEAR_GFX_PLAYER_F : MMO_APPEAR_GFX_PLAYER_M;
}

int mmo_appearance_is_drawable(int gfx)
{
    const mmo_appearance *a = mmo_appearance_by_gfx(gfx);
    return a != NULL && a->drawable;
}

int mmo_appearance_is_offered(int gfx)
{
    const mmo_appearance *a = mmo_appearance_by_gfx(gfx);
    return a != NULL && a->offered;
}

int mmo_appearance_body_type(int index)
{
    if (index < 0 || index >= CATALOG_COUNT || !catalog[index].offered)
        return -1;
    return catalog[index].type;
}

int mmo_appearance_index_from_type(int type)
{
    int i;

    if (type < MMO_APPEAR_BODY_TYPE_BASE)
        return -1;
    for (i = 0; i < CATALOG_COUNT; i++)
        if (catalog[i].type == type)
            return i;
    return -1;
}

int mmo_appearance_resolve(int gender, const mmo_skin_set *skins)
{
    int i;

    if (skins) {
        for (i = 0; i < MMO_SKIN_SLOTS; i++) {
            int index;

            if (!skins->slot[i].present)
                continue;
            index = mmo_appearance_index_from_type((int)skins->slot[i].type);
            if (index < 0)
                continue;
            if (catalog[index].drawable)
                return catalog[index].gfx;
        }
    }
    return mmo_appearance_gender_gfx(gender);
}

int mmo_appearance_apply_body(mmo_skin_set *skins, int index)
{
    int type;

    if (!skins)
        return -1;
    type = mmo_appearance_body_type(index);
    if (type < 0)
        return -1;
    skins->slot[MMO_SKIN_FOREHEAD].present = 1;
    skins->slot[MMO_SKIN_FOREHEAD].type = (u16)type;
    skins->slot[MMO_SKIN_FOREHEAD].color = 0;
    return 0;
}

int mmo_appearance_look_of_gfx(int gfx)
{
    int off = gfx - MMO_APPEAR_LOOK_GFX_BASE;

    if (off < 0 || off >= MMO_APPEAR_LOOK_COUNT * MMO_APPEAR_LOOK_STRIDE)
        return -1;
    return off / MMO_APPEAR_LOOK_STRIDE;
}

int mmo_appearance_look_gfx(int look, int state)
{
    if (look < 0 || look >= MMO_APPEAR_LOOK_COUNT || state < 0
        || state >= MMO_APPEAR_LOOK_STRIDE)
        return -1;
    return MMO_APPEAR_LOOK_GFX_BASE + look * MMO_APPEAR_LOOK_STRIDE + state;
}

const mmo_appearance *mmo_appearance_by_look(int look)
{
    int i;

    if (look < 0)
        return NULL;
    for (i = 0; i < CATALOG_COUNT; i++)
        if (catalog[i].look == look)
            return &catalog[i];
    return NULL;
}
