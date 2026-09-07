package de.fiereu.platrevamp.codegen.learnset

import de.fiereu.platrevamp.codegen.gen5.Gen5Tables
import java.io.File

/**
 * The machines the species Black adds are compatible with.
 *
 * Until 2026-09-06 the server held no move source of any kind for 494..649, which is stronger than
 * it sounds: [de.fiereu.platrevamp.pokemon.MoveSourceRegistry] answering null is "nothing here knows",
 * but the level up learnsets for those species HAVE been there since the species port, so
 * `LocalScriptService` already had a table to hold them to and refused every move that was not on
 * it. A ported species could not legally be taught a machine move, and the report that said it had
 * been was written down as a cheat.
 *
 * Machines are paired by the MOVE they teach and never by their number, which is the one thing
 * about a machine that does not cross: Gen 5's TM01 is Hone Claws where this game's is Focus Punch.
 * `mmo/tools/gen5_tables.py` does the pairing on the cartridge side and commits move ids;
 * `mmo/tools/portspecies.py` does the same pairing in the other direction for the client's own
 * bitfield, from the same two facts, so the two halves cannot drift.
 *
 * EGG MOVES AND TUTORS ARE ABSENT, and the two absences are different. Black has no move tutors at
 * all, so an empty tutor list is the true answer. Its egg moves are in an archive this project has
 * not read, so an empty egg list is NOT a claim that a ported species hatches knowing nothing -- it
 * is the same silence there was before, narrowed. Nothing is lost by it: a species with a level up
 * list was already being held to that list alone, so every move this adds is a move that used to be
 * refused.
 */
fun gen5MoveSources(dir: File): List<ParsedMoveSources> =
    Gen5Tables(dir)
        .species
        .mapNotNull {
          if (it.machineMoveIds.isEmpty()) null
          else
              ParsedMoveSources(
                  dexId = it.id,
                  machineMoveIds = it.machineMoveIds.distinct().sorted(),
                  eggMoveIds = emptyList(),
                  tutorMoveIds = emptyList(),
              )
        }
        .sortedBy { it.dexId }
