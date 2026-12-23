package de.fiereu.platrevamp.codegen.maps

import de.fiereu.platrevamp.codegen.story.FlagVarParser
import java.io.File
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonElement
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.contentOrNull
import kotlinx.serialization.json.int
import kotlinx.serialization.json.intOrNull
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive

/**
 * A map's `events.json`, with every name in it that stands for a number replaced by the number.
 *
 * The decomp writes a script as its label, a warp's other end as that warp's id and a trainer as
 * the trainer, and its `mapproc.c` turns those into what the cartridge holds. The server speaks the
 * cartridge's numbers, so [read] does the same turning, by the same rules, and hands on plain rows:
 * `script`, `data`, `initial_dir` and `dest_warp_id` are numbers in what comes back. The one
 * exception is a trainer, whose `script` is the trainer's own constant, because which trainer it is
 * is what the readers want from it.
 *
 * A name this cannot resolve stops the build: a wrong number here is a door to the wrong place.
 */
class PlatinumEvents(private val rootDir: File) {

  private val raw = mutableMapOf<String, JsonObject?>()
  private val labels = mutableMapOf<String, Map<String, Int>>()

  private val constants: Map<String, Int> by lazy {
    FlagVarParser.ndsConstants(rootDir).associate { it.name to it.numericId }
  }

  /** The script ranges, highest first the way the engine searches them: a file and its offset. */
  private val globalLabels: Map<String, Int> by lazy {
    val file = File(rootDir, "include/constants/field/script_ranges.h")
    val text = file.readText()
    val offsets =
        SCRIPT_OFFSET.findAll(text).associate { it.groupValues[1] to it.groupValues[2].toInt() }
    val out = mutableMapOf<String, Int>()
    for (row in SCRIPT_RANGE.findAll(text)) {
      val offset = offsets[row.groupValues[1]] ?: error("${file.path} has no ${row.groupValues[1]}")
      entries(PlatinumHeaders.source(rootDir, row.groupValues[2])).forEachIndexed { index, label ->
        out.putIfAbsent(label, offset + index)
      }
    }
    require(out.isNotEmpty()) { "${file.path} names no script ranges; its shape changed" }
    out
  }

  private val berryTreeScript: Int by lazy { offset("BERRY_TREE_INTERACTIONS") }
  private val hiddenItemScript: Int by lazy { offset("HIDDEN_ITEMS") }

  private val signposts: List<String> by lazy {
    File(rootDir, "res/graphics/signposts/field_board.order")
        .readLines()
        .map { it.trim() }
        .filter { it.isNotEmpty() }
        .map { it.replace('.', '_') }
  }

  /** The rows of one events archive, or null where the header names none. */
  fun read(archive: String): JsonObject? {
    val events = load(archive) ?: return null
    val stem = archive.removePrefix("events_")
    return JsonObject(
        events.mapValues { (kind, rows) ->
          val list = rows as? JsonArray ?: return@mapValues rows
          JsonArray(
              list.map { element ->
                val row = element.jsonObject
                when (kind) {
                  "object_events" -> objectEvent(row, stem)
                  "warp_events" -> warpEvent(row, stem)
                  "bg_events" -> bgEvent(row, stem)
                  else -> row.with("script" to JsonPrimitive(script(row, stem)))
                }
              })
        })
  }

  private fun objectEvent(row: JsonObject, stem: String): JsonObject {
    val base = row.with("initial_dir" to JsonPrimitive(direction(row, stem)))
    val clone = row["clone"]?.jsonObject
    if (clone != null) {
      // Another map's person, standing here because the two maps share an edge. The number it
      // carries for a hidden flag is that map.
      val map = clone.text("map", stem)
      val owner = header(map)
      val people = load("events_$owner")?.get("object_events")?.jsonArray.orEmpty()
      val id = clone.text("id", stem)
      val index = people.indexOfFirst { it.jsonObject["id"]?.jsonPrimitive?.contentOrNull == id }
      require(index >= 0) { "$stem clones $id of $map, which has nobody of that name" }
      return base.with(
          "clone_id" to JsonPrimitive(index),
          "hidden_flag" to JsonPrimitive(map),
          "script" to JsonPrimitive(CLONE_SCRIPT),
          "data" to data(people[index].jsonObject, owner))
    }
    val trainer = row["trainer"]?.jsonObject
    val script =
        when {
          trainer != null -> JsonPrimitive(trainer.text("id", stem))
          row["berry_tree"] != null -> JsonPrimitive(berryTreeScript)
          else -> JsonPrimitive(script(row, stem))
        }
    return base.with("script" to script, "data" to data(row, stem))
  }

  /** The three numbers an object carries beside its script, which its kind decides. */
  private fun data(row: JsonObject, stem: String): JsonElement {
    row["trainer"]?.jsonObject?.let { trainer ->
      return numbers(
          trainer["sight_range"]?.jsonPrimitive?.intOrNull
              ?: error("a trainer in $stem has no sight range"),
          trainer["interval_steps"]?.jsonPrimitive?.intOrNull ?: 0)
    }
    row["berry_tree"]?.let {
      return numbers(it.jsonPrimitive.int)
    }
    row["signpost"]?.let {
      val name = it.jsonPrimitive.content
      val first = if (name.startsWith("route_map_")) "route_map_00_NCGR" else "city_map_empty_NCGR"
      val index = signposts.indexOf(name)
      require(index >= 0 && first in signposts) { "$stem has a signpost $name with no graphics" }
      return numbers(index - signposts.indexOf(first))
    }
    return row["data"] ?: numbers()
  }

  private fun warpEvent(row: JsonObject, stem: String): JsonObject {
    val dest = row.text("dest_header_id", stem)
    if (dest == DYNAMIC_HEADER) return row.with("dest_warp_id" to JsonPrimitive(DYNAMIC_WARP))
    val warp = row.text("dest_warp_id", stem)
    warp.toIntOrNull()?.let {
      return row.with("dest_warp_id" to JsonPrimitive(it))
    }
    val doors = eventsOf(dest)?.get("warp_events")?.jsonArray.orEmpty()
    val index = doors.indexOfFirst { it.jsonObject["id"]?.jsonPrimitive?.contentOrNull == warp }
    require(index >= 0) { "$stem warps to $warp of $dest, which has no such warp" }
    return row.with("dest_warp_id" to JsonPrimitive(index))
  }

  private fun bgEvent(row: JsonObject, stem: String): JsonObject {
    val flag =
        row["hidden_item"]?.jsonPrimitive?.content
            ?: return row.with("script" to JsonPrimitive(script(row, stem)))
    val value = constants[flag] ?: error("$stem hides an item under $flag, which is no flag")
    return row.with(
        "script" to
            JsonPrimitive(hiddenItemScript + value - constants.getValue("HIDDEN_ITEM_FLAGS_START")))
  }

  /** A row's script id: its own number, or its label's place in the map's table or a shared one. */
  private fun script(row: JsonObject, stem: String): Int {
    val value = row["script"]?.jsonPrimitive ?: return 0
    value.intOrNull?.let {
      return it
    }
    val own =
        labels.getOrPut(stem) {
          val file = PlatinumHeaders.source(rootDir, "scripts_$stem")
          if (!file.exists()) emptyMap()
          else entries(file).withIndex().associate { (index, label) -> label to index + 1 }
        }
    return own[value.content]
        ?: globalLabels[value.content]
        ?: error("$stem runs ${value.content}, which no script table holds")
  }

  private fun direction(row: JsonObject, stem: String): Int {
    val value = row["initial_dir"]?.jsonPrimitive ?: return 0
    return value.intOrNull
        ?: DIRECTIONS[value.content]
        ?: error("$stem has somebody facing ${value.content}, which is no direction")
  }

  private fun entries(file: File): List<String> =
      file
          .readLines()
          .takeWhile { !SCRIPT_TABLE_END.containsMatchIn(it) }
          .mapNotNull { SCRIPT_TABLE_ENTRY.find(it)?.groupValues?.get(1) }

  private fun offset(name: String): Int {
    val file = File(rootDir, "include/constants/field/script_ranges.h")
    return SCRIPT_OFFSET.findAll(file.readText())
        .firstOrNull { it.groupValues[1] == "SCRIPT_ID_OFFSET_$name" }
        ?.groupValues
        ?.get(2)
        ?.toInt() ?: error("${file.path} no longer defines SCRIPT_ID_OFFSET_$name")
  }

  private fun header(name: String): String = name.removePrefix("MAP_HEADER_").lowercase()

  private fun eventsOf(header: String): JsonObject? = load("events_${header(header)}")

  private fun load(archive: String): JsonObject? =
      raw.getOrPut(archive) {
        val file = PlatinumHeaders.source(rootDir, archive)
        if (file.exists()) Json.parseToJsonElement(file.readText()).jsonObject else null
      }

  private fun numbers(vararg values: Int) = JsonArray(values.map { JsonPrimitive(it) })

  private fun JsonObject.with(vararg changes: Pair<String, JsonElement>) =
      JsonObject(this + changes)

  private fun JsonObject.text(key: String, stem: String): String =
      this[key]?.jsonPrimitive?.contentOrNull ?: error("an event of $stem has no $key")

  private companion object {
    /** What `mapproc.c` gives a clone for a script: it has none of its own. */
    const val CLONE_SCRIPT = 0xFFFF
    const val DYNAMIC_HEADER = "MAP_HEADER_DYNAMIC"

    /** `WARP_ID_DYNAMIC`. */
    const val DYNAMIC_WARP = 256

    /** `constants/map_object.h`. */
    val DIRECTIONS =
        mapOf(
            "DIR_NONE" to -1, "DIR_NORTH" to 0, "DIR_SOUTH" to 1, "DIR_WEST" to 2, "DIR_EAST" to 3)
    val SCRIPT_OFFSET = Regex("""#define\s+(SCRIPT_ID_OFFSET_\w+)\s+(\d+)""")
    val SCRIPT_RANGE = Regex("""Entry\((SCRIPT_ID_OFFSET_\w+),\s*(scripts_\w+),""")
    val SCRIPT_TABLE_ENTRY = Regex("""^\s*ScriptEntry\s+([A-Za-z_]\w*)""")
    val SCRIPT_TABLE_END = Regex("""^\s*ScriptEntryEnd\b""")
  }
}
