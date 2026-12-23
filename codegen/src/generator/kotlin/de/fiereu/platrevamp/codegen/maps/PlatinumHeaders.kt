package de.fiereu.platrevamp.codegen.maps

import java.io.File
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.booleanOrNull
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive

/**
 * The DS decomp's map headers, read the two ways anything here needs them: the enum whose line
 * order is the header id, and the fields each header row carries. The script generator needs the
 * same join the map generator does — a header names its archives by their source file's own stem —
 * so this is shared rather than parsed twice with two readers that could drift apart.
 *
 * The decomp keeps one folder per map (`res/field/maps/<map>/`) and has its own `mapproc` build the
 * header table out of them. What a header names is therefore a rule rather than a line in a file,
 * and [fields] is that rule: a map's archives are the files in its folder, and a map without one
 * takes `everywhere`'s, which is the empty one.
 */
object PlatinumHeaders {

  private const val MAPS = "res/field/maps"

  /** `mapproc.c`'s HEADER_ZERO_STEM: whose files a map without its own takes. */
  private const val SHARED_STEM = "everywhere"
  private const val NO_ENCOUNTERS = "ENCOUNTERS_NONE"

  /** The map header enum, whose line order is the header id. The tail rows are not headers. */
  fun ids(rootDir: File): Map<String, Int> =
      File(rootDir, "generated/map_headers.txt")
          .readLines()
          .map { it.trim() }
          .filter { it.isNotEmpty() }
          .withIndex()
          .filterNot { (_, line) -> line.contains('=') || line == "MAP_HEADER_COUNT" }
          .associate { (index, line) -> line to index }

  /** Each header row's fields, by header name, under the names `MapHeader` gives them. */
  fun fields(rootDir: File): Map<String, Map<String, String>> {
    val matrixByGroup =
        matrixGroups(rootDir).withIndex().associate { (index, group) ->
          group.getValue("id").jsonPrimitive.content to matrixName(index)
        }
    return ids(rootDir).keys.associateWith { header ->
      val stem = header.removePrefix("MAP_HEADER_").lowercase()
      val dir = File(rootDir, "$MAPS/$stem")
      val file = File(dir, "header.json")
      require(file.exists()) { "$header has no ${file.path}; the map folders changed shape" }
      val row = Json.parseToJsonElement(file.readText()).jsonObject
      val group = row.text("mapGroup", file)

      fun owner(name: String) = if (File(dir, name).exists()) stem else SHARED_STEM
      val encounters =
          File(dir, "encounters.json").exists() &&
              row["overrideNoEncounters"]?.jsonPrimitive?.booleanOrNull != true
      mapOf(
          "areaDataArchiveID" to row.text("areaData", file),
          "preloadedMapObjectsArchiveID" to row.text("preloaded", file),
          "mapMatrixID" to
              (matrixByGroup[group] ?: error("${file.path} names $group, which is no map group")),
          "scriptsArchiveID" to "scripts_${owner("scripts.s")}",
          "initScriptsArchiveID" to "scripts_init_${owner("init.s")}",
          "msgArchiveID" to row.text("textBank", file),
          "dayMusicID" to row.text("musicDay", file),
          "nightMusicID" to row.text("musicNight", file),
          "wildEncountersArchiveID" to if (encounters) "encounters_$stem" else NO_ENCOUNTERS,
          "eventsArchiveID" to "events_${owner("events.json")}",
          "mapLabelTextID" to row.text("locationName", file),
          "mapLabelWindowID" to row.text("popupStyle", file),
          "weather" to row.text("weather", file),
          "cameraType" to row.text("cameraType", file),
          "mapType" to row.text("mapType", file),
          "battleBG" to row.text("battleBackground", file),
          "isBikeAllowed" to row.flag("isBikeAllowed", file),
          "isRunningAllowed" to row.flag("isRunningAllowed", file),
          "isEscapeRopeAllowed" to row.flag("isEscapeRopeAllowed", file),
          "isFlyAllowed" to row.flag("isFlyAllowed", file),
      )
    }
  }

  /** The map matrices, whose order in `groups.json` is their archive index. */
  fun matrixGroups(rootDir: File): List<JsonObject> {
    val file = File(rootDir, "$MAPS/groups.json")
    val groups = Json.parseToJsonElement(file.readText()).jsonArray.map { it.jsonObject }
    require(groups.isNotEmpty()) { "${file.path} holds no map groups; its shape changed" }
    return groups
  }

  fun matrixName(index: Int): String = "map_matrix_%03d".format(index)

  /**
   * The source file an archive name stands for: the map's own folder first, then the scripts and
   * encounter tables that belong to no map. The result need not exist; a header may name nothing.
   */
  fun source(rootDir: File, archive: String): File {
    fun map(prefix: String, name: String) =
        File(rootDir, "$MAPS/${archive.removePrefix(prefix)}/$name")
    return when {
      archive.startsWith("events_") -> map("events_", "events.json")
      archive.startsWith("encounters_") ->
          map("encounters_", "encounters.json").takeIf { it.exists() }
              ?: File(rootDir, "$MAPS/$archive.json")
      archive.startsWith("scripts_") -> {
        val own =
            if (archive.startsWith("scripts_init_")) map("scripts_init_", "init.s")
            else map("scripts_", "scripts.s")
        own.takeIf { it.exists() }
            ?: File(rootDir, "res/field/scripts/${archive.removePrefix("scripts_")}.s")
      }
      else -> File(rootDir, "$MAPS/$archive")
    }
  }

  /** Every field script in the tree, a map's own and the shared ones. */
  fun scriptFiles(rootDir: File): List<File> =
      (mapFiles(rootDir) + File(rootDir, "res/field/scripts").listFiles().orEmpty())
          .filter { it.name.endsWith(".s") }
          .sortedBy { it.path }

  /** Every wild encounter table in the tree, a map's own and the ones of no map. */
  fun encounterFiles(rootDir: File): List<File> =
      (mapFiles(rootDir) + File(rootDir, MAPS).listFiles().orEmpty())
          .filter { it.name.startsWith("encounters") && it.name.endsWith(".json") }
          .sortedBy { it.path }

  private fun mapFiles(rootDir: File): List<File> =
      File(rootDir, MAPS)
          .listFiles { file -> file.isDirectory }
          .orEmpty()
          .flatMap { it.listFiles().orEmpty().toList() }

  private fun JsonObject.text(key: String, file: File): String =
      (this[key] as? JsonPrimitive)?.content ?: error("${file.path} no longer carries \"$key\"")

  private fun JsonObject.flag(key: String, file: File): String =
      if (text(key, file).toBooleanStrict()) "TRUE" else "FALSE"
}
