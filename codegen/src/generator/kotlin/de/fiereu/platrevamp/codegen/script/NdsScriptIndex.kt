package de.fiereu.platrevamp.codegen.script

import java.io.File

/** One archive of Sinnoh scripts: the entry table, in order, and the body behind each label. */
class NdsScriptArchive(
    val name: String,
    /** `ScriptEntry` rows in file order. The script id an event carries is the 1-based position. */
    val entries: List<String>,
    private val bodies: Map<String, List<String>>,
) {
  fun commandsFor(label: String): List<String>? = bodies[label]
}

/**
 * The DS decomp's script archives, by the stem a map header names them with.
 *
 * A GBA script is found by a globally unique label; a Sinnoh event carries a *number*, and that
 * number is a position in its own archive's `ScriptEntry` table. So the index is per archive and
 * the label is only a name for the body the table points at.
 */
object NdsScriptIndex {
  private val ENTRY = Regex("""^\s*ScriptEntry\s+(\w+)\s*$""")
  private val LABEL = Regex("""^(\w+):\s*$""")

  fun build(decompDir: File): Map<String, NdsScriptArchive> {
    val dir = File(decompDir, "res/field/scripts")
    require(dir.isDirectory) { "no script archives at $dir" }
    return dir.listFiles { f -> f.isFile && f.extension == "s" }
        .orEmpty()
        .sortedBy { it.name }
        .associate { it.nameWithoutExtension to parse(it) }
  }

  private fun parse(file: File): NdsScriptArchive {
    val entries = mutableListOf<String>()
    val bodies = LinkedHashMap<String, MutableList<String>>()
    var current: MutableList<String>? = null
    for (raw in file.readLines()) {
      val line = raw.substringBefore("//").trim()
      if (line.isEmpty() || line.startsWith("#") || line.startsWith(".")) continue
      val entry = ENTRY.matchEntire(line)
      if (entry != null) {
        entries += entry.groupValues[1]
        continue
      }
      // ScriptEntryEnd and the InitScript rows close the table; neither is a body line.
      if (line.startsWith("ScriptEntry") || line.startsWith("InitScript")) continue
      val label = LABEL.matchEntire(line)
      if (label != null) {
        current = bodies.getOrPut(label.groupValues[1]) { mutableListOf() }
        continue
      }
      current?.add(line)
    }
    return NdsScriptArchive(file.nameWithoutExtension, entries, bodies)
  }
}
