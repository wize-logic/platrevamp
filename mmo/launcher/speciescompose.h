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

#include "launch_plan.h"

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

/*
 * THE BATTLE ART, which is assembled rather than carried.
 *
 * `pl_pokegra` is two 80x80 frames side by side and `height.narc` one byte
 * saying how much of the frame lies under the sprite's feet. A Gen 5 sprite is
 * neither: it is a character map, a bank of cells, a cell animation per moving
 * part and a multi-cell saying where each part sits, which the console
 * composes every frame. So this composes eight moments of one period, lays
 * them out in this game's own sheet -- the first pair IS a Platinum sheet, so
 * the summary screen and the box show the resting pose unchanged -- and writes
 * a trailer the plugin steps through (mods/platrevamp/src/platrevamp_sprite.c).
 *
 * The composing and the placement are blackcompose.h's, shared with the live
 * compositor so a baked strip and the loop drawn over it cannot be measured
 * differently. `pt_rom` is the player's own Platinum: its sheets are the
 * oracle for the writer -- every one of them re-encodes to itself and seats on
 * its own height byte -- before a byte of theirs is composed.
 *
 * BOTH ARCHIVES OR NEITHER: a package with sheets and no heights would put
 * every ported sprite at the top of its slot.
 *
 * 0, or -1 with the reason.
 */
int mmo_speciescompose_sheets(const char *bw_rom, const char *pt_rom,
                              const char *pkg,
                              void (*note)(void *ud, const char *line),
                              void *ud, char *err, size_t errcap);

/*
 * THE 92 MOVES the same cartridge adds, which are six archives and not one: the
 * 16-byte table entry, three message banks, the animation script and the battle
 * stub a move id indexes. All of them or none.
 *
 * The entry is synthesised from Black's own row. The three fields no Gen 5 row
 * carries -- king's rock, the two presentation bits and the contest pair -- are
 * measured off the player's OWN Platinum at fill time, from the moves that
 * already share the effect, the animation donor and the type and class. The
 * animation is a Gen 4 move's script written under the Gen 5 id, and which
 * donor is mmo/data/MOVE_ANIMS, frozen into src/move_port.gen.h because a player has
 * no checkout to read it from.
 *
 * The shared range is the oracle here too: the 467 moves both games have are
 * rebuilt out of Black and must disagree with this game's own table in exactly
 * the ways Gen 5 is known to have changed them, or nothing is written.
 *
 * 0, or -1 with the reason.
 */
int mmo_speciescompose_moves(const char *bw_rom, const char *pt_rom,
                             const char *pkg,
                             void (*note)(void *ud, const char *line),
                             void *ud, char *err, size_t errcap);

/* THE 41 ABILITIES the same cartridge adds: three message banks, and the same
 * shape of oracle as the rest -- the 123 both games name must come off the
 * cartridge spelling this game's own entry character for character, which is
 * the whole claim that Gen 5 appended rather than renumbered. 0, or -1. */
int mmo_speciescompose_abilities(const char *bw_rom, const char *pt_rom,
                                 const char *pkg,
                                 void (*note)(void *ud, const char *line),
                                 void *ud, char *err, size_t errcap);

/* The six things a Pokedex page is drawn from, for the species Black adds: the
 * height and weight arrays of the Pokedex data archive, and the height, weight,
 * category and entry banks. tools/portdex.py is the same fill in Python and the
 * argument for every field; tests/import_test.sh holds the two together. */
int mmo_speciescompose_pokedex(const char *bw_rom, const char *pt_rom,
                               const char *pkg,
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

/*
 * The Play-time half: the `imports` package exists under the install's mods
 * folder with this build's stamp, or is filled right here from the player's own
 * Black and Platinum. A missing cartridge is a refusal that says so and nothing
 * else -- the game starts on Platinum's own art, which is what every install
 * did before this existed.
 *
 * 1 when the package is there to be loaded, 0 when it is not and the reason is
 * the player's to fix, -1 on a real failure.
 */
int mmo_speciescompose_ensure(const mmo_launch_settings *s,
                              const char *port_exe,
                              void (*note)(void *ud, const char *line),
                              void *ud, char *err, size_t errcap);

/*
 * The `imports` the ensure above leaves alone: one somebody staged by hand,
 * with no stamp of this build's in it. Nothing on the screen said one was
 * there, and a hand-staged package can carry modport swaps that paint over
 * the game's own art (Falkner on every Youngster, from the demo recipe).
 *
 * 1 when the install's `imports` is staged by hand, with `out` saying what it
 * changes ("5 changes: leader falkner -> youngster, ..." from its port.log);
 * 0 when it is ours or absent.
 */
int mmo_speciescompose_staged(const mmo_launch_settings *s,
                              const char *port_exe, char *out, size_t cap);

/*
 * The press that replaces it: the staged package is renamed beside itself to
 * `imports.mine-YYYYMMDD` (kept, never deleted; the load list names only
 * `imports`, so the kept copy is not loaded) and the ensure above fills a
 * fresh one from the player's cartridges. Refused before anything moves when
 * the cartridges the fill needs are not chosen.
 *
 * 1 when the fresh package is in place, `out` naming where the old one went;
 * 0 when refused before anything moved; -1 when the fill failed, the player's
 * own put back as `imports` and the half fill left beside it as
 * `imports.unfilled`.
 */
int mmo_speciescompose_rebuild(const mmo_launch_settings *s,
                               const char *port_exe,
                               void (*note)(void *ud, const char *line),
                               void *ud, char *out, size_t cap);

#endif
