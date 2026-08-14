#ifndef PLATREVAMP_IDMAP_H
#define PLATREVAMP_IDMAP_H
/* idmap.h — translate ids between the MonMMO server and the pokeplatinum engine.
 *
 * The server's world state is sourced from the Gen-3 (GBA) decompilations
 * (pokefirered / pokeemerald); the engine this client renders with is Gen-4 DS
 * (pokeplatinum). Their id spaces are not the same, so every server id that ends
 * up in a rendered value — a party member's species, its moves, a bag item — has
 * to pass through one translation. This module is that chokepoint.
 *
 * What the divergence actually is, measured against the server's own data and
 * both decomp trees rather than assumed from generation names:
 *
 *   - Species: the server sends the National Dex number (its codegen normalises
 *     the Gen-3 internal index to National Dex on the way out; see the server's
 *     NationalDex.kt), and pokeplatinum numbers species by National Dex too
 *     (SPECIES_BULBASAUR=1 … SPECIES_ARCEUS=493). So the mapping is the identity,
 *     bounds-checked to what the engine can draw.
 *
 *   - Moves: Gen-3 and Gen-4 share move ids over the whole Gen-3 range —
 *     pokefirered and pokeplatinum both have MOVE_POUND=1 … MOVE_PSYCHO_BOOST=354,
 *     and Gen-4 only appended ids after that (up to MOVE_SHADOW_FORCE=467). The
 *     server only knows Gen-3 moves, so server→engine is the identity over
 *     [1,354]; engine→server traps a Gen-4-only move (355+), which has no Gen-3
 *     equivalent to send back.
 *
 *   - Items: the one genuine renumbering. The server sends an item as a wire id
 *     `region*1000 + index`, always in the region-5 (Gen-3) block, where `index`
 *     is the FireRed item id (POTION=13). pokeplatinum numbers the same item
 *     differently (POTION=17). The verified correspondence — exact ITEM_ constant
 *     name shared by both decomp trees, with TM/HM slots additionally checked to
 *     teach the same move — is the table in idmap_items.gen.h.
 *
 * The trap contract: a value with no verified correspondence returns MMO_ID_NONE
 * and, when `why` is non-NULL, points `*why` at a static reason string. This is
 * never a legal rendered id — a caller MUST treat MMO_ID_NONE as a hard error
 * (log it, skip or refuse), never draw it. Shipping a guessed id for something
 * the trees do not agree on (a Gen-3-only key item, a divergent HM, an item
 * spelled differently in each tree) is exactly what this module refuses to do.
 * On success `*why` is set to NULL. */
#include "mmo.h"

#define MMO_ID_NONE 0

/* The bounds these functions enforce, each tagged to the engine constant it
 * mirrors so a later engine bump is a one-line change here. */
#define MMO_SPECIES_MAX      493   /* SPECIES_ARCEUS: last species platinum draws */
#define MMO_MOVE_GBA_MAX     354   /* MOVE_PSYCHO_BOOST: last Gen-3 (server) move */
#define MMO_MOVE_DS_MAX      467   /* MOVE_SHADOW_FORCE: last platinum move */
#define MMO_ITEM_REGION      5     /* item wire ids arrive in the region-5 block */
#define MMO_ITEM_REGION_MUL  1000  /* wire id = region*1000 + FireRed item index */

u16 mmo_id_species_from_server(u16 dex,  const char **why);
u16 mmo_id_species_to_server(u16 ds,     const char **why);
u16 mmo_id_move_from_server(u16 move,    const char **why);
u16 mmo_id_move_to_server(u16 ds,        const char **why);
u16 mmo_id_item_from_server(u16 wire,    const char **why);
u16 mmo_id_item_to_server(u16 ds,        const char **why);

#endif /* PLATREVAMP_IDMAP_H */
