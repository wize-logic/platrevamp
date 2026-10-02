package de.fiereu.platrevamp.codegen.evolution

import de.fiereu.platrevamp.codegen.gen5.Gen5Tables
import java.io.File

/**
 * How the species Black adds evolve, and what their eggs are.
 *
 * The offspring is the root of the family, walked back through the evolution graph of the whole
 * table rather than the Gen 5 part of it: Gen 5 added no incense baby, so the root is the whole
 * rule, and a Gen 5 stage of an older family has to reach a Gen 4 root. The extractor does that
 * walk, because it is the side that can see both halves.
 *
 * Karrablast and Shelmet do not evolve here. Their trade is Gen 5's trade-for-a-species method,
 * which Gen 4 has no number and no mechanic for, and the extractor drops the row by name rather
 * than mapping it onto a method that would fire on the wrong trade. mmo/data/TABLES carries it.
 */
fun gen5Evolutions(dir: File): Pair<List<ParsedSpeciesEvolutions>, List<ParsedBreeding>> {
  val tables = Gen5Tables(dir)
  val evolutions =
      tables.species
          .mapNotNull { species ->
            val rows =
                species.evolutions.map {
                  ParsedEvolution(
                      method = "EvolutionMethod.${it.method}",
                      param = it.param,
                      targetSpeciesId = it.targetSpeciesId,
                  )
                }
            if (rows.isEmpty()) null else ParsedSpeciesEvolutions(species.id, rows)
          }
          .sortedBy { it.dexId }
  val breeding =
      tables.species
          .map {
            ParsedBreeding(
                dexId = it.id,
                offspringSpeciesId = it.offspringSpeciesId,
                eggGroup1 = "EggGroup.${it.eggGroup1}",
                eggGroup2 = "EggGroup.${it.eggGroup2}",
                hatchCycles = it.eggCycles,
            )
          }
          .sortedBy { it.dexId }
  return evolutions to breeding
}
