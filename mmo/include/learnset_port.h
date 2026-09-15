#ifndef PLATREVAMP_LEARNSET_PORT_H
#define PLATREVAMP_LEARNSET_PORT_H
/* learnset_port.h, the level up moves of the species this game did not ship.
 *
 * Every other species-indexed fact a ported species needs rides an archive the
 * fill appends to, and species_port.h is where the client asks which member.
 * The learnset cannot: this game's wotbl entry packs the move into nine bits
 * and stops at 511, where Black's table reaches 559. tools/portspecies.py
 * fills those members empty because of it, so before this table a ported
 * species had no level up moves at all. A wild one came out of
 * CreateWildMon_Scripted with four empty slots, a caught one learned nothing on
 * a level up, and the move relearner had nothing to offer.
 *
 * So the pairs are carried unpacked and compiled in, out of
 * codegen/gen5/species.json, which is the file the server's LearnsetRegistry is
 * generated from as well. Both ends reading one list is what makes the moveset
 * this client rolls and the moveset the server rolls the same moveset by
 * construction. tools/gen_learnset_port.py writes learnset_port.gen.h.
 *
 * The three engine walks that read a learnset go through
 * platrevamp_species_learnset_* (mods/platrevamp/src/platrevamp_species.c) and land
 * here: the initial moveset, the level up learn, and the relearner's list.
 *
 * This says nothing about whether a fill served the species. It cannot be
 * asked about a monster that does not exist, because a species no fill served
 * is refused before it is ever a Pokemon (mmo_species_port_live). */
#include "mmo.h"

/* How many level up entries this species has, or 0 for one this table does not
 * carry, which is every species the game ships with. Takes an ENGINE species
 * id: Victini and Snivy live at 650 and 651 in here and the translation to the
 * wire ids the table is keyed by happens inside. */
int mmo_learnset_port_count(int engine_species);

/* The `index`th entry of that species, sorted by level the way every engine
 * walk expects. Returns 0 and writes nothing for an index past the end. */
int mmo_learnset_port_entry(int engine_species, int index, int *level, int *move);

#endif /* PLATREVAMP_LEARNSET_PORT_H */
