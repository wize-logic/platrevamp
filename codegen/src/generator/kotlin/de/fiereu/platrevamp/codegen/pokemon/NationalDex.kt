package de.fiereu.platrevamp.codegen.pokemon

import de.fiereu.platrevamp.codegen.defineTable
import de.fiereu.platrevamp.codegen.enumTable
import java.io.File

/**
 * Maps the decomp's internal species id to its national dex number. The two match through gen 1 but
 * diverge from gen 3 on. The client identifies a species by its national dex number, so all
 * generated data must use the national number rather than the internal one.
 */
object NationalDex {

  fun read(rootDir: File): Map<Int, Int> {
    val internalBySuffix =
        defineTable(File(rootDir, "include/constants/species.h"), "SPECIES_").mapKeys {
          it.key.removePrefix("SPECIES_")
        }
    val nationalBySuffix =
        enumTable(File(rootDir, "include/constants/pokedex.h"), "NATIONAL_DEX_").mapKeys {
          it.key.removePrefix("NATIONAL_DEX_")
        }
    return internalBySuffix
        .mapNotNull { (suffix, internal) -> nationalBySuffix[suffix]?.let { internal to it } }
        .toMap()
  }
}
