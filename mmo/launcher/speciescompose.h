/*
 * speciescompose.h -- the species a Gen 5 cartridge adds, filled on the
 * player's own machine.
 *
 * The dev pipeline is `tools/portspecies.py`: it opens a Black or White image
 * and writes the 156 species past this game's last one into `mods/imports` --
 * their stats, what they evolve into, their icons, their names and their
 * battle art. A player has none of that (no Python, no checkout, no
 * decompilation) and the bytes cannot be shipped instead, because they are the
 * cartridge's. So this is the APPLY half of that tool in C, the way
 * soundcompose.c is the apply half of the three sound tools and
 * followcompose.c of portfollow.py, and for the same reason: without it the
 * content exists on exactly one machine in the world and every other install
 * draws Platinum's own art and refuses every species past 493.
 *
 * WHAT COMES FROM WHERE. Everything is a function of the two cartridges in
 * hand -- the player's Black for what is added, their Platinum for what it is
 * appended to. The one thing neither image can answer is which of this game's
 * 100 machine bits corresponds to which of the cartridge's: ours is
 * `teachesMove` in the engine's item data, theirs a table in the cartridge's
 * ARM9, and they are matched by the MOVE each teaches because the numbers
 * moved. That correspondence is frozen into src/species_port.gen.h by
 * `portspecies.py --header` and compiled in, the way follower_fill.gen.h
 * carries its own, and gated by tests/import_test.sh against the tree that
 * generates it.
 *
 * THE FILL IS ALL OF IT OR NONE. Seven archives are read for a species the
 * client is asked to draw, and a package holding some of them is a Pokemon
 * that exists in a box and cannot be looked at. So nothing here names itself
 * or is loaded until every part is written; this file is the tables, and until
 * the sprite half lands beside it nothing calls it.
 *
 * SDL-free, stdio and malloc only, so the test suite can drive it the way it
 * drives launch_plan.c, soundcompose.c and followcompose.c.
 */
#ifndef MMO_SPECIESCOMPOSE_H
#define MMO_SPECIESCOMPOSE_H

#include <stddef.h>

/*
 * The five archives a species is looked up in: what it IS (pl_personal), what
 * it learns (wotbl), what it becomes (evo), what it looks like in a box
 * (pl_poke_icon) and what it is CALLED (the two message banks). Filled from
 * `bw_rom` into `pkg`, which is a package directory -- the members land under
 * <pkg>/narc/<archive>/<index> the way the porter writes them.
 *
 * `pt_rom` is the player's own Platinum, and it is needed for the names alone:
 * the name bank is THIS game's, so growing it means reading the one they
 * already have and writing it back longer. Everything else comes off the Gen 5
 * image.
 *
 * `note` is called with a line of progress when it is not NULL; the fill reads
 * a quarter of a gigabyte and a face that says what it is doing is not a face
 * that hung.
 *
 * 0, or -1 with the reason in `err`. Refuses rather than half-filling: a
 * cartridge that cannot answer for itself costs the package nothing, because
 * everything is read and checked before a byte is written.
 */
int mmo_speciescompose_tables(const char *bw_rom, const char *pt_rom,
                              const char *pkg,
                              void (*note)(void *ud, const char *line),
                              void *ud, char *err, size_t errcap);

/*
 * One Gen 4 species entry synthesised from a Gen 5 one, exposed for the test
 * that holds this file and portspecies.py together over the SHARED range: the
 * 493 species both games have are rebuilt from the cartridge and held against
 * this game's own archive, which is the whole oracle for the field mapping.
 *
 * `gen5` is a 60-byte Gen 5 personal entry, `out` a 44-byte Gen 4 one.
 * `machines` selects whether the machine bits are filled from the frozen
 * pairing or left zero -- the personal oracle wants them zero, because Gen 5
 * genuinely changed what some species learn and that is a different question
 * with an oracle of its own.
 */
void mmo_speciescompose_entry(const unsigned char *gen5, unsigned char *out,
                              int machines);

/* One Gen 4 evolution member (44 bytes) from a Gen 5 one (42), exposed for the
 * same reason: 492 of the 493 shared species rebuild byte for byte. */
void mmo_speciescompose_evolution(const unsigned char *gen5,
                                  unsigned char *out);

/*
 * THE ANIMATION ARCHIVE, which is a carry rather than a composition.
 *
 * `mmo_anim` is Black's own cell banks, character maps and animation banks --
 * twelve members a species, front at +0 and back at +6 -- decompressed where
 * the cartridge stores them compressed and copied where it does not. The
 * plugin's live compositor reads them to run a species' loop in a battle; it
 * is not the still art, which is `pl_pokegra` and is assembled rather than
 * carried.
 *
 * Separate from the tables and from the sheets because it is verifiable on its
 * own: every byte of it is the cartridge's, so it either matches the tool's
 * output or it does not, with no composition in between to argue about.
 *
 * 0, or -1 with the reason.
 */
int mmo_speciescompose_anim(const char *bw_rom, const char *pkg,
                            void (*note)(void *ud, const char *line),
                            void *ud, char *err, size_t errcap);

/* A Gen 4 species entry is 44 bytes; `diff` below is one count per offset. */
#define MMO_SPECIESCOMPOSE_ENTRY 44

/*
 * THE SHARED-RANGE ORACLE, and it is the whole reason to trust any of this.
 *
 * Every species BOTH games have is rebuilt from the Gen 5 cartridge and held
 * against this game's own archive on the player's Platinum. A field mapped to
 * the wrong offset does not fail on the 156 appended species -- there is
 * nothing to compare them to -- it fails here, on the 493 where the right
 * answer is already known. So the fill proves itself on what it is not for
 * before it writes what it is.
 *
 * `diff` takes MMO_SPECIESCOMPOSE_ENTRY counts: how many of the shared species
 * differ at each byte. A handful of offsets are EXPECTED to differ, because
 * Gen 5 rebalanced them rather than because this decodes them wrongly -- base
 * experience across almost the whole dex, and the four held-item bytes. Every
 * other offset differing on even one species is a mapping that drifted.
 *
 * Returns how many species were compared, or -1 with the reason.
 */
int mmo_speciescompose_check(const char *bw_rom, const char *pt_rom,
                             int *diff, char *err, size_t errcap);

#endif
