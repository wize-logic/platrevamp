#ifndef PLATREVAMP_IDMAP_H
#define PLATREVAMP_IDMAP_H
/* idmap.h — translate ids between the PlatRevamp server and the pokeplatinum engine.
 *
 * The server's world state is sourced from several decompilations — species,
 * moves and maps from the GBA trees and pokeplatinum, its item catalogue from
 * the Gen-5 name table — and the engine this client renders with is Gen-4 DS
 * (pokeplatinum). Every server id that ends up in a rendered value — a party
 * member's species, its moves, a bag item — has to pass through one bounds
 * check, and where the id spaces really differ, one translation. This module is
 * that chokepoint.
 *
 * What the divergence actually is, measured against the server's own data and
 * both decomp trees rather than assumed from generation names:
 *
 *   - Species: the server sends the National Dex number (its codegen normalises
 *     the Gen-3 internal index to National Dex on the way out; see the server's
 *     NationalDex.kt), and pokeplatinum numbers species by National Dex too
 *     (SPECIES_BULBASAUR=1 … SPECIES_ARCEUS=493). So the mapping is the identity,
 *     bounds-checked to the last species the two halves both NAME — which is
 *     Genesect, since the server's table grew to Black's 649 on 2026-08-30.
 *
 *     THAT IS NOT THE SAME QUESTION AS WHETHER IT CAN BE DRAWN, and it used to
 *     be. Until a Gen 5 species could exist at all, one bound answered both, and
 *     the bound was the engine's own 493. Now there are three drawing bounds and
 *     none of them belongs here: sprite.h's, which no fill moves because Black's
 *     sheets do not cross; species_port.h's, which a fill of the personal, icon
 *     and name archives moves to 649; and the engine's own clamps, which draw a
 *     placeholder for anything past their tables rather than reading off the end
 *     of them. Bounding an id at the narrowest of those here would refuse a
 *     monster the client can perfectly well hold, name and put in a box, because
 *     one of its five pictures is missing.
 *
 *   - Moves: Gen-3 and Gen-4 share move ids over the whole Gen-3 range —
 *     pokefirered and pokeplatinum both have MOVE_POUND=1 … MOVE_PSYCHO_BOOST=354,
 *     and Gen-4 only appended ids after that (up to MOVE_SHADOW_FORCE=467). The
 *     server's own move table is read from the DS decomp and covers all 467, so
 *     the mapping is the identity in both directions, bounds-checked to the last
 *     move the engine has.
 *
 *   - Items: the server sends an item as a wire id `region*1000 + index`, always
 *     in the region-5 block, where `index` is the item's position in the Gen-5
 *     name table its own catalogue is minted from — read out of the server's
 *     ItemDataParser and confirmed against a running one, which answers Potion
 *     as 5017 and a Dusk Ball as 5013. The engine numbers items by the same
 *     Gen-5 order (ITEM_DUSK_BALL=13, ITEM_POTION=17), and 431 of the 443 ids
 *     both worlds have carry the same name in both trees, so the mapping is the
 *     identity. A third numbering lives on each engine JSON as `gbaID` — the
 *     FireRed id, or NONE. Potion's gba id is 13, which is already a Dusk Ball
 *     here; seating that number draws the wrong icon. `Item_FromGBAID` is Pal
 *     Park / GBA migrator only. What is not shared is: twelve mail slots, which
 *     hold different mail in Gen 5 and are a content divergence rather than an
 *     id one (the engine draws its own); the two HM slots the Gen-5 table
 *     blanked out; the engine ids with no item data behind them; and every
 *     Gen-5 item past the last one the engine draws. idmap_items.gen.h is that
 *     shared set, with each row's gba number in the comment.
 *
 *   - Maps: a Platinum header id is split across the two bytes a packet has
 *     room for (the server's NewGameStart and LoadEntity both write it that
 *     way). The Twinleaf bedroom is header 415, so bank 1 map 159. The mapping
 *     is `(bank << 8) | map`, bounds-checked to the last real header the engine
 *     draws, and only for a region this engine can draw. A GBA bank/map pair
 *     is a different id space and traps.
 *
 *   - Text: a text id carries its region in the top nibble, and for the DS region
 *     the remaining bits are the pair the engine's own message loader takes — the
 *     bank's index in the text archive and the message's index inside that bank.
 *     Neither is invented: the engine's build numbers TEXT_BANK_TWINLEAF_TOWN 554
 *     from line 555 of generated/text_banks.txt, and that bank's own generated
 *     header numbers TwinleafTown_Text_BigThud 0, which is the first message of
 *     res/text/twinleaf_town.json. So the translation is a split and two bounds
 *     checks; idmap_text.gen.h is how long each bank is, which is the only thing
 *     the second one needs. The GBA regions spend the same 28 bits on a retail ROM
 *     offset instead, which this does not resolve — those are not this engine's
 *     strings.
 *
 * The trap contract: a value with no verified correspondence returns MMO_ID_NONE
 * and, when `why` is non-NULL, points `*why` at a static reason string. This is
 * never a legal rendered id — a caller MUST treat MMO_ID_NONE as a hard error
 * (log it, skip or refuse), never draw it.
 * On success `*why` is set to NULL. Shipping a guessed id for something the two
 * sides do not both have — an item slot only one of them fills, a species the
 * engine cannot draw — is exactly what this module refuses to do. */
#include "mmo.h"

#define MMO_ID_NONE 0

/* The bounds these functions enforce, each tagged to the engine constant it
 * mirrors so a later engine bump is a one-line change here. */
#define MMO_SPECIES_MAX      649   /* SPECIES_GENESECT: last species both halves name */
#define MMO_MOVE_MAX         559   /* MOVE_FUSION_BOLT: last move both halves name. Naming a
                                    * move and having its data, text and animation are two
                                    * questions; past 467 the second is move_port.h's, off
                                    * the live archives a fill grows (tools/portmoves.py). */
/* The last header the image itself carries is MAP_HEADER_ROCK_PEAK_RUINS at
 * 592. A runtime package appends past it -- 593 is the authored hub's, and a
 * ported map takes 594 upwards, one per row of mmo/data/MAPS -- and those headers
 * are answered by the game's own getters, so refusing them here would refuse a
 * map the engine can draw. So the bound is the last APPENDED header rather
 * than the image's own last one. It is not the two bytes the packet has room
 * for: a bank byte and a map byte cannot address above 0xFFFF, so a ceiling
 * there is a check that can never fire, and the trap below said "past the last
 * one the engine draws" about a bound that was nothing of the kind.
 * tools/portmap.py holds the same two numbers -- FIRST_FREE_HEADER, and one
 * ported map per row -- and mapformat_test.sh checks both against the two
 * decompilations they come from. */
#define MMO_MAP_HEADER_PORTED_FIRST 594 /* after the image's 593 and the hub's one */
#define MMO_MAP_HEADER_PORTED_COUNT 540 /* HeartGold's whole map header table */
#define MMO_MAP_HEADER_MAX \
    (MMO_MAP_HEADER_PORTED_FIRST + MMO_MAP_HEADER_PORTED_COUNT - 1)
#define MMO_ITEM_REGION      5     /* item wire ids arrive in the region-5 block */
#define MMO_ITEM_REGION_MUL  1000  /* wire id = region*1000 + Gen-5 item index */

/* The text id layout, shared with the server's TextId. Sinnoh is the region the
 * engine draws, so it is the only one whose strings this client can resolve. */
#define MMO_TEXT_REGION        3   /* Region.SINNOH's wire value */
#define MMO_TEXT_REGION_SHIFT  28
#define MMO_TEXT_BANK_SHIFT    16
#define MMO_TEXT_BANK_MASK     0xFFFu
#define MMO_TEXT_ENTRY_MASK    0xFFFFu

u16 mmo_id_species_from_server(u16 dex,  const char **why);
u16 mmo_id_species_to_server(u16 ds,     const char **why);
u16 mmo_id_move_from_server(u16 move,    const char **why);
u16 mmo_id_move_to_server(u16 ds,        const char **why);
u16 mmo_id_item_from_server(u16 wire,    const char **why);
u16 mmo_id_item_to_server(u16 ds,        const char **why);

/* Text is a pair, not a scalar, so these report through out-params and return 0
 * on success or -1 on a trap. The trap contract above is otherwise unchanged:
 * *why points at a static reason and the out-params are left alone. */
int mmo_id_text_from_server(u32 wire, u16 *bank, u16 *entry, const char **why);
int mmo_id_text_to_server(u16 bank, u16 entry, u32 *wire,    const char **why);

/* 1 if the engine's text archive holds this bank at all. The bank a list menu
 * carries arrives without a message index to check it against, so this is the
 * whole of what can be asked about it -- and it is the question that keeps an
 * invented bank out of the archive's member table. */
int mmo_id_text_bank_valid(int bank);

/* A DS map id is the platinum header split across the two bytes the packet
 * has room for. Returns that header (0 .. MMO_MAP_HEADER_MAX), or -1 on a
 * trap — header 0 is a real map, so this cannot use MMO_ID_NONE. */
int mmo_id_map_header_from_server(int region, int bank, int map, const char **why);

#endif /* PLATREVAMP_IDMAP_H */
