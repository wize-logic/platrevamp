/* idmap.c — the server<->engine id translation chokepoint. See idmap.h.
 *
 * Species and moves are identities over a checked range; items are a lookup into
 * the generated, name-verified table. Every path either returns a legal engine
 * (or server) id or returns MMO_ID_NONE with a reason — never a guess. */
#include "idmap.h"

/* The verified FireRed-index <-> platinum-id item pairs. Regenerate with
 * tools/gen_idmap_items.py; do not hand-edit. */
#include "idmap_items.gen.h"

static u16 trap(const char **why, const char *msg)
{
    if (why)
        *why = msg;
    return MMO_ID_NONE;
}

static u16 ok(const char **why, u16 id)
{
    if (why)
        *why = 0;
    return id;
}

u16 mmo_id_species_from_server(u16 dex, const char **why)
{
    if (dex == 0)
        return trap(why, "species: id 0 is not a species");
    if (dex > MMO_SPECIES_MAX)
        return trap(why, "species: National Dex number past what the engine can draw");
    return ok(why, dex);
}

u16 mmo_id_species_to_server(u16 ds, const char **why)
{
    /* The engine numbers species by National Dex too, so the range is the same
     * in both directions. */
    if (ds == 0)
        return trap(why, "species: id 0 is not a species");
    if (ds > MMO_SPECIES_MAX)
        return trap(why, "species: engine id past the National Dex range");
    return ok(why, ds);
}

u16 mmo_id_move_from_server(u16 move, const char **why)
{
    if (move == 0)
        return trap(why, "move: id 0 is not a move");
    if (move > MMO_MOVE_GBA_MAX)
        return trap(why, "move: server sent an id past the Gen-3 move range");
    return ok(why, move);
}

u16 mmo_id_move_to_server(u16 ds, const char **why)
{
    if (ds == 0)
        return trap(why, "move: id 0 is not a move");
    if (ds > MMO_MOVE_DS_MAX)
        return trap(why, "move: engine id past the last platinum move");
    if (ds > MMO_MOVE_GBA_MAX)
        return trap(why, "move: Gen-4-only move has no Gen-3 equivalent to send");
    return ok(why, ds);
}

u16 mmo_id_item_from_server(u16 wire, const char **why)
{
    unsigned region = wire / MMO_ITEM_REGION_MUL;
    unsigned index = wire % MMO_ITEM_REGION_MUL;
    if (region != MMO_ITEM_REGION)
        return trap(why, "item: wire id is not in the region-5 block");
    for (unsigned i = 0; i < MMO_ITEM_MAP_COUNT; i++)
        if (MMO_ITEM_MAP[i].gba == index)
            return ok(why, MMO_ITEM_MAP[i].ds);
    return trap(why, "item: FireRed index has no verified platinum item");
}

u16 mmo_id_item_to_server(u16 ds, const char **why)
{
    if (ds == 0)
        return trap(why, "item: id 0 is not an item");
    for (unsigned i = 0; i < MMO_ITEM_MAP_COUNT; i++)
        if (MMO_ITEM_MAP[i].ds == ds)
            return ok(why, (u16)(MMO_ITEM_REGION * MMO_ITEM_REGION_MUL + MMO_ITEM_MAP[i].gba));
    return trap(why, "item: engine item has no verified server id");
}
