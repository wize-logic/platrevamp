@file:JvmName("Main")

package de.fiereu.platrevamp.codegen.script

import de.fiereu.platrevamp.codegen.maps.REGIONS
import java.io.File

/**
 * One shot bootstrap of the overworld script stubs. Run by hand, the output is committed source and
 * is never regenerated on build, so hand written ports are safe. Args are the server.game kotlin
 * source root, the roms folder, then one `region|gameCode|decompDir` per region. A DS region has no
 * ROM to resolve its strings against — the decomp names them itself — and says so with the game
 * code `nds`.
 */
private const val NDS = "nds"

fun main(args: Array<String>) {
  require(args.size >= 3) {
    "Usage: <server-game-kotlin-src> <roms-dir> <region|gameCode|decomp>... got ${args.toList()}"
  }
  val outputDir = File(args[0])
  val romsDir = File(args[1])

  val assigned = mutableSetOf<String>()
  val mapValues = mutableListOf<String>()
  for (spec in args.drop(2)) {
    val (region, gameCode, decomp) = spec.split("|")
    mapValues +=
        if (gameCode == NDS) {
          val constants =
              REGIONS[region] ?: error("Unknown region '$region', known: ${REGIONS.keys}")
          NdsScriptGenerator(region, constants.regionId, outputDir).generate(File(decomp))
        } else {
          ScriptGenerator(region, outputDir).generate(File(decomp), romsDir, gameCode, assigned)
        }
  }

  val regions = args.drop(2).map { it.substringBefore("|") }.toSet()
  writeRegistry(outputDir, mapValues, regions)
  println("[script] wrote registry over ${mapValues.size} maps, ${assigned.size} scripts")
}

/**
 * The registry is committed source covering every region, and a run bootstraps only the regions it
 * was given. So the rows of the regions this run did not touch are carried over from the file that
 * is already there, and only theirs are replaced.
 */
private fun carriedOver(file: File, regions: Set<String>): List<String> {
  if (!file.isFile) return emptyList()
  // The file on disk has been through the formatter, which wraps a long row and can break a
  // qualified name across lines, so the whitespace inside one is stripped rather than matched.
  val row = Regex("""putAll\(\s*([\w.\s]+?)\s*\)""")
  return row.findAll(file.readText())
      .map { m -> m.groupValues[1].filterNot(Char::isWhitespace) }
      .filterNot { value -> regions.any { value.contains(".generated.$it.") } }
      .toList()
}

private fun writeRegistry(outputDir: File, generated: List<String>, regions: Set<String>) {
  val pkg = "de.fiereu.platrevamp.server.game.script.generated"
  val file = File(outputDir, pkg.replace('.', '/') + "/GeneratedScripts.kt")
  val mapValues = carriedOver(file, regions) + generated
  val chunks = mapValues.chunked(40)
  val sb = StringBuilder()
  sb.append("package ").append(pkg).append("\n\n")
  sb.append("import de.fiereu.platrevamp.server.game.script.Script\n\n")
  sb.append("/**\n")
  sb.append(
      " * Every ported script keyed by its decomp label. Bootstrapped once from the decomp then\n")
  sb.append(
      " * edited by hand, so this file is committed source and is not regenerated on build.\n")
  sb.append(" */\n")
  sb.append("internal object GeneratedScripts {\n")
  sb.append("  val byLabel: Map<String, Script> =\n")
  sb.append("      HashMap<String, Script>().apply {\n")
  for (i in chunks.indices) sb.append("        chunk").append(i).append("()\n")
  sb.append("      }\n\n")
  for ((i, chunk) in chunks.withIndex()) {
    sb.append("  private fun MutableMap<String, Script>.chunk").append(i).append("() {\n")
    for (value in chunk) sb.append("    putAll(").append(value).append(")\n")
    sb.append("  }\n\n")
  }
  sb.append("}\n")

  file.parentFile.mkdirs()
  file.writeText(sb.toString())
}
