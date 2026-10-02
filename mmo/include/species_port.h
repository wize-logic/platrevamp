#ifndef PLATREVAMP_SPECIES_PORT_H
#define PLATREVAMP_SPECIES_PORT_H
/* species_port.h — the species this game did not ship, once a fill has put them
 * in its own archives.
 *
 * The server's tables run to Black's 649 and this game's run to 493. Closing
 * that is not one bound: `Pokemon_InitWith` reads the personal archive for a
 * species, `BoxPokemon_SetDefaultMoves` reads the learnset archive, the
 * evolution check reads a third, the box grid reads the icon archive and its
 * panel reads the species name bank. Every one of those is indexed by the
 * species id, so an id past what they hold is a read off the end and not a
 * missing picture. `mmo/tools/portspecies.py` appends to all five out of a
 * cartridge the player owns; this is where the client asks where it put them.
 *
 * WHAT A FILL DOES NOT BUY, and this file will not pretend otherwise:
 *
 *   - the battle sprite. pl_pokegra has no Gen 5 sheet and the cartridge's own
 *     are cell-composed pools no Gen 4 path reads (mmo/docs/ASSETS.md), so the
 *     engine draws its placeholder — bounded, since 2026-08-30, rather than
 *     reading past the archive.
 *   - the cry, since 2026-08-31, through its own door rather than this one:
 *     tools/portcries.py decodes Black's 156 cry waves (both games shelve a
 *     cry at wave-arc index = species) into the imports package, and
 *     mods/platrevamp/src/platrevamp_cries.c plays them where the engine's clamp
 *     to Bulbasaur's would have been. Without that fill the clamp stands,
 *     audible on purpose.
 *   - the learnset, whose member is filled EMPTY because a Gen 5 one cannot be
 *     spelled in it: this game's learnset entry packs a move into nine bits,
 *     which stops at 511 where the Gen 5 table reaches 559. The pairs are
 *     compiled in unpacked instead, and learnset_port.h is that door. The old
 *     reason given here, that the server owns a monster's moves, was wrong: the
 *     client rolls the wild monster it is fighting, so an empty member was a
 *     wild Gen 5 with four empty slots that could only Struggle.
 *
 * The evolutions were filled empty beside it until 2026-09-06, on the same
 * stated grounds, and those grounds were wrong. The server does not own whether
 * a monster evolves: nothing on it ever sends the evolution prompt, because
 * THIS side runs the game's own evolution off evo.narc and the server only holds
 * the report against its table afterwards. An empty member was a Gen 5 monster
 * that levels up forever and never evolves. tools/portspecies.py carries the
 * cartridge's own rows now, and the member arithmetic below is what puts them
 * where the patched LoadSpeciesEvolutions looks.
 *
 * The trap contract is sprite.h's and idmap.h's. Every entry point either
 * answers or returns non-zero and, when `why` is non-NULL, points `*why` at a
 * static reason; on success `*why` is NULL. Nothing here substitutes: a species
 * no fill served is refused, and the engine's own clamp is what draws. */
#include "mmo.h"

/* What each archive holds before a fill. A live count at or below its own means
 * no fill has happened, and every question below is refused. */
#define MMO_PORTED_SPECIES_ROM_MEMBERS 508
#define MMO_PORTED_ICON_ROM_MEMBERS    547

/* Two of the species a fill appends collide with ids this engine already
 * spends. SPECIES_EGG is 494 and SPECIES_BAD_EGG is 495 -- Black puts Victini
 * and Snivy there -- and a monster the engine holds under 494 is an egg to a
 * dozen battle checks, to the sprite path and to the name bank. So inside the
 * engine those two live past Genesect, at 650 and 651. The wire keeps Black's
 * numbers, and these two functions are the whole translation: engine_id where
 * a record becomes an engine monster, wire_id where one is reported back.
 * Every other species maps to itself. */
#define MMO_PORTED_EGG_ID            494
#define MMO_PORTED_BAD_EGG_ID        495
#define MMO_PORTED_VICTINI_ENGINE_ID 650
#define MMO_PORTED_SNIVY_ENGINE_ID   651
int mmo_species_port_engine_id(int wire);
int mmo_species_port_wire_id(int engine);

int mmo_species_port_members(void);
void mmo_species_port_set_members(int members);

/* The last species this client can answer for. Without a fill that is the one
 * before the first appended id, which is to say none of them. */
int mmo_species_port_max(void);

/* Whether this id is one a fill is meant to serve at all. Cheap, and it does
 * NOT say the fill happened; the locators below do. */
int mmo_species_port_is_ported(int species);

/* 1 when this build's tables hold engine id `engine` -- the game's own species
 * always, a ported one only once the fill served it. The bound a seat asks
 * before an id becomes a Pokemon; idmap.h's range says "is a species", this
 * says "is in this build". */
int mmo_species_port_live(int engine);

/* The member of pl_personal, wotbl and evo that holds this species. One
 * function for all three because all three held 508 members before the fill and
 * are appended in step; a fill that wrote only some of them is not one this
 * client's tool produced. */
int mmo_species_port_member(int species, int *member, const char **why);

/* The member of pl_poke_icon that holds this species' icon, and which of the
 * three icon palettes it is drawn with. */
int mmo_species_port_icon(int species, int *member, int *palette, const char **why);

/* The message index of this species' name in the species name bank. The bank
 * keeps its two egg names at 494 and 495, so the appended run starts after
 * them and the index is not the species id. */
int mmo_species_port_name(int species, int *entry, const char **why);

#endif /* PLATREVAMP_SPECIES_PORT_H */
