package de.fiereu.platrevamp.codegen.trainer

import de.fiereu.platrevamp.common.enums.MAX_IV
import java.io.File
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.contentOrNull
import kotlinx.serialization.json.intOrNull
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive

/**
 * HeartGold's trainers, which are ONE json array rather than a file each or two C tables: index in
 * `files/poketool/trainer/trainers.json` is the trainer id, the same number a ported map's people
 * carry (`tools/portmap.py --trainers`, where a person's trainer is their line minus one).
 *
 * Its constants come out of `#define` headers rather than the line-indexed dumps under `generated/`
 * that [PlatinumTrainerParser] reads, and its prize multipliers are still in the battle overlay's
 * assembly as a list of (class, rate) shorts, so both are parsed here.
 *
 * What this drops, and why. A member's `genderOverride` and `abilityOverride` are Gen 4 fields the
 * trainer model has no room for; `capsule` is a ball seal, `ai_flags` and the canned `messages` are
 * presentation and behaviour this server's battle engine does not read. The trainer's own `items`
 * (the X Attacks an ace trainer throws) are the same: this engine's AI does not use them.
 */
class HeartGoldTrainerParser(private val rootDir: File) {

  private val json = Json { ignoreUnknownKeys = true }
  private val trainerIds = defines("trainers.h", "TRAINER_")
  private val classIds = defines("trainer_class.h", "TRAINERCLASS_")
  private val speciesIds = defines("species.h", "SPECIES_")
  private val moveIds = defines("moves.h", "MOVE_")
  private val itemIds = defines("items.h", "ITEM_")

  fun parseAll(): List<ParsedTrainer> {
    val prizeRates = readPrizeRates()
    val names = trainerIds.entries.associate { (name, id) -> id to name }
    val file = File(rootDir, "files/poketool/trainer/trainers.json")
    require(file.exists()) { "Decomp not initialized at $rootDir (missing ${file.path})" }
    val all =
        json.parseToJsonElement(file.readText()).jsonObject["trainers"]?.jsonArray
            ?: error("${file.path} has no `trainers` array; its shape changed")

    return all.mapIndexedNotNull { id, element ->
          if (id == 0) return@mapIndexedNotNull null // TRAINER_NONE, the empty slot
          val obj = element.jsonObject
          val party = obj["party"]?.jsonArray.orEmpty().mapNotNull { toMon(it.jsonObject) }
          if (party.isEmpty()) {
            println("[trainer] skipped johto trainer $id, it has no usable members")
            return@mapIndexedNotNull null
          }
          val trainerClass = obj["class"]?.jsonPrimitive?.contentOrNull.orEmpty()
          ParsedTrainer(
              id = id,
              // The name carries the game's own `{TRNAME}` prefix, which is a text-template marker
              // and not part of what anybody is called.
              name = obj["name"]?.jsonPrimitive?.contentOrNull.orEmpty().removePrefix("{TRNAME}"),
              trainerClass = classIds[trainerClass] ?: 0,
              doubleBattle = (obj["double"]?.jsonPrimitive?.intOrNull ?: 0) != 0,
              prizeRate = prizeRates[trainerClass] ?: 0,
              party = party,
              defeatedFlag = names[id]?.let { "johto/FLAG_DEFEATED_$it" } ?: "",
          )
        }
        .sortedBy { it.id }
  }

  private fun toMon(member: JsonObject): ParsedTrainerMon? {
    val dexId = speciesIds[member["species"]?.jsonPrimitive?.contentOrNull] ?: return null
    val level = member["level"]?.jsonPrimitive?.intOrNull ?: return null
    val moves =
        (member["moves"] as? JsonArray)
            ?.mapNotNull { moveIds[it.jsonPrimitive.contentOrNull] }
            ?.filter { it != 0 }
            .orEmpty()
    // The same 0 to 255 scale the other two games' parties carry, under the name the source gives
    // it. Nothing in this cartridge writes past 250.
    val difficulty = (member["difficulty"]?.jsonPrimitive?.intOrNull ?: 0).coerceIn(0, 255)
    return ParsedTrainerMon(
        dexId = dexId,
        level = level,
        iv = difficulty * MAX_IV / 255,
        heldItem = itemIds[member["item"]?.jsonPrimitive?.contentOrNull] ?: 0,
        moveIds = moves,
    )
  }

  /**
   * `sPrizeMoneyTbl`, which pays a trainer class this much per level of its last monster. It is
   * still assembly here, as a list of `(class, rate)` shorts; a class the table leaves out pays
   * nothing.
   */
  private fun readPrizeRates(): Map<String, Int> {
    val file = File(rootDir, "asm/overlay_12_battle_command.s")
    require(file.exists()) { "Decomp not initialized at $rootDir (missing ${file.path})" }
    val body = file.readText().substringAfter("sPrizeMoneyTbl:", "")
    require(body.isNotEmpty()) { "${file.path} has no sPrizeMoneyTbl; its shape changed" }
    val rows =
        PRIZE_ROW.findAll(body.substringBefore("\n\t.balign")).associate {
          it.groupValues[1] to it.groupValues[2].toInt()
        }
    require(rows.isNotEmpty()) { "${file.path} parsed to no prize rows; its shape changed" }
    return rows
  }

  /** A `#define NAME value` header, which is how this decomp keeps its enums. */
  private fun defines(name: String, prefix: String): Map<String, Int> {
    val file = File(rootDir, "include/constants/$name")
    require(file.exists()) { "Decomp not initialized at $rootDir (missing ${file.path})" }
    return file
        .readLines()
        .mapNotNull { DEFINE_ROW.find(it.trim())?.groupValues }
        .filter { it[1].startsWith(prefix) }
        .associate { it[1] to it[2].toInt() }
  }

  private companion object {
    val PRIZE_ROW = Regex("""\.short\s+(TRAINERCLASS_\w+),\s*(\d+)""")
    val DEFINE_ROW = Regex("""^#define\s+(\w+)\s+(\d+)\s*$""")
  }
}
