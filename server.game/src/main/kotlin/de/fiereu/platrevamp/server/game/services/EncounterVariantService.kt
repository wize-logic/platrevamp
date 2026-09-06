package de.fiereu.platrevamp.server.game.services

import de.fiereu.platrevamp.maps.EncounterConditions
import de.fiereu.platrevamp.maps.EncounterVariant
import de.fiereu.platrevamp.maps.MapDef
import de.fiereu.platrevamp.maps.generated.sinnoh.DailyEncounters
import de.fiereu.platrevamp.server.game.script.Pokedex
import de.fiereu.platrevamp.server.game.storage.StoredCharacter
import io.github.oshai.kotlinlogging.KotlinLogging
import java.time.LocalDate
import javax.inject.Inject
import javax.inject.Singleton
import kotlin.random.Random

private val log = KotlinLogging.logger {}

/**
 * The state a wild table's conditional slots need, none of which is the table's own.
 *
 * A cartridge reads all of it off the save and the hardware in front of it: the swarm out of the
 * day's roll in `SpecialEncounter`, the second cartridge slot out of `gSystem.gbaCartridgeVersion`,
 * the shaking patch out of the Poke Radar chain. One world has one answer to the first two, so they
 * are the world's here; the third belongs to a step and there is nothing on this wire that carries
 * one.
 */
@Singleton
class EncounterVariantService @Inject constructor(private val worldClock: WorldClock) {

  /**
   * What holds for [stored] on [map] right now.
   *
   * [radarPatch] is the caller's, and every caller passes false: a Poke Radar patch is drawn by the
   * client's own field code off a chain the client keeps, and a step into one arrives here as an
   * ordinary step. The parameter is the seam for the day a patch is on the wire, and the swap
   * itself is already written and tested.
   */
  fun conditionsFor(
      stored: StoredCharacter?,
      map: MapDef,
      radarPatch: Boolean = false,
  ): EncounterConditions {
    val today = worldClock.now().toLocalDate()
    val nationalDex = stored != null && Pokedex.isNationalDexEnabled(stored)
    return EncounterConditions(
        timeOfDay = worldClock.timeOfDay(),
        swarming = map.name.isNotEmpty() && map.name == swarmMapOn(today),
        radarPatch = radarPatch,
        dualSlot = if (nationalDex) gbaSlot else null,
        dailySpecies = dailySpeciesOn(map, today, nationalDex),
    )
  }

  /**
   * What the day puts over slots 6 and 7 of [map]'s grass table on [date], and empty for a map that
   * has no such pair.
   *
   * Two maps in Sinnoh have one, and the cartridge asks a different question of each: the six Great
   * Marsh areas take one species out of a list of thirty-two, one list per dex, and the Trophy
   * Garden takes two out of sixteen but only once the national dex is obtained
   * (`WildEncounters_ReplaceTrophyGardenEncounters` does nothing without it). Both come out of the
   * extra encounter archive rather than out of the map's own, which is why they are looked up here
   * rather than carried on the table.
   */
  internal fun dailySpeciesOn(map: MapDef, date: LocalDate, nationalDex: Boolean): List<Int> {
    if (map.regionId.toInt() != DailyEncounters.REGION) return emptyList()
    val header = ((map.bankId.toInt() and 0xFF) shl 8) or (map.mapId.toInt() and 0xFF)
    val area = DailyEncounters.MARSH_AREAS.indexOf(header)
    return when {
      area >= 0 -> marshPairOn(date, area, nationalDex)
      header == DailyEncounters.TROPHY_GARDEN && nationalDex -> trophyGardenPairOn(date)
      else -> emptyList()
    }
  }

  /**
   * What the Great Marsh's [area] (0 through 5, the cartridge's own numbering) holds on [date]: ONE
   * species, written into both slots.
   *
   * `ReplaceGreatMarshDailyEncounters` cuts that area's index out of a single roll,
   * [DailyEncounters.AREA_BITS] bits at the area's own position, and writes what it finds into both
   * slot 6 and slot 7 -- the same species twice, which is the cartridge's doing and not a rounding
   * of it here. The roll is the save's `marshDaily`, which the day change re-rolls out of the
   * record-mixed RNG; here it is the day's, for the reason [swarmMapOn] gives.
   *
   * A marsh step is a Safari game's here whenever it happens at all ([SafariService] ends the game
   * before the allowance runs out), so this does not ask the way the cartridge's `safariGameActive`
   * does.
   */
  fun marshPairOn(date: LocalDate, area: Int, nationalDex: Boolean): List<Int> {
    val table = if (nationalDex) DailyEncounters.MARSH_NATIONAL_DEX else DailyEncounters.MARSH_LOCAL
    val index =
        (marshRollOn(date) ushr (DailyEncounters.AREA_BITS * area)) and DailyEncounters.AREA_MASK
    val species = table.getOrNull(index) ?: return emptyList()
    return listOf(species, species)
  }

  /** The day's `marshDaily`: one roll, out of which each of the six areas cuts its own index. */
  fun marshRollOn(date: LocalDate): Int = Random(MARSH_STREAM + date.toEpochDay()).nextInt()

  /**
   * The two Mr. Backlot's garden holds on [date], never the same one twice.
   *
   * The cartridge keeps the pair as a shift register in the save: `TrophyGarden_AddNewMon` moves
   * slot 1 down into slot 2 and rolls a new slot 1, refusing a species already in either, and it
   * runs only when the player asks Backlot about the garden -- once a day, behind
   * `FLAG_DAILY_ADDED_TROPHY_GARDEN_MON`, and never at all for a player who does not ask. That
   * register is per save and this world is not, so the pair is the day's here instead, the same for
   * everybody and there whether or not anyone has spoken to him.
   *
   * Rejected: keeping the register per character, which is faithful but needs a seat on the record
   * and a daily flag, and would hand two players standing in the same garden different monsters.
   */
  fun trophyGardenPairOn(date: LocalDate): List<Int> {
    val mons = DailyEncounters.TROPHY_GARDEN_MONS
    if (mons.size < 2) return emptyList()
    val roll = Random(TROPHY_STREAM + date.toEpochDay())
    val first = roll.nextInt(mons.size)
    var second = roll.nextInt(mons.size)
    while (second == first) second = roll.nextInt(mons.size)
    return listOf(mons[first], mons[second])
  }

  /**
   * The one map the swarm is on for [date].
   *
   * `Swarm_GetMapId` indexes [SWARM_MAPS] with the day's roll, so the table is the cartridge's and
   * only the roll is ours: the cartridge draws it from the save's RNG at the day change, which no
   * two players would agree on and no restart would remember. Deriving it from the date instead
   * gives every session the same swarm without any shared state, and gives yesterday's back.
   *
   * The cartridge also asks `SpecialEncounter_IsSwarmEnabled`, which the story turns on once the
   * player has been told swarms exist. There is always a swarm here; a route whose swarm species is
   * the one already in its slots reads no differently either way.
   */
  fun swarmMapOn(date: LocalDate): String =
      SWARM_MAPS[Random(date.toEpochDay()).nextInt(SWARM_MAPS.size)]

  /**
   * Which cartridge this world's second slot holds, or null for an empty one.
   *
   * `WildEncounters_ReplaceDualSlotEncounters` reads a property of the console, and a console is
   * not a thing a player has here: the wire carries no cartridge field and there is no capture that
   * would say what one looks like. So it is the server's, one answer for everybody, off [SLOT_ENV]
   * -- and unset, which is an empty slot, is the default and what every deployment gets until
   * somebody says otherwise. A name this does not know is refused loudly rather than silently
   * treated as empty.
   */
  private val gbaSlot: EncounterVariant? by lazy { readSlot(System.getenv(SLOT_ENV)) }

  internal fun readSlot(name: String?): EncounterVariant? {
    if (name.isNullOrBlank()) return null
    val wanted = "DUAL_SLOT_${name.trim().uppercase()}"
    val variant = EncounterVariant.entries.firstOrNull { it.isDualSlot && it.name == wanted }
    if (variant == null) {
      log.error {
        "$SLOT_ENV is \"$name\", which is not one of " +
            EncounterVariant.entries
                .filter { it.isDualSlot }
                .joinToString(", ") { it.name.removePrefix("DUAL_SLOT_").lowercase() } +
            "; the second slot is empty"
      }
      return null
    }
    log.info { "The second cartridge slot holds ${variant.name.removePrefix("DUAL_SLOT_")}" }
    return variant
  }

  companion object {
    /** Names a GBA cartridge: ruby, sapphire, emerald, firered or leafgreen. */
    const val SLOT_ENV = "PLATREVAMP_GBA_SLOT"

    /**
     * Streams of their own for the two dailies that are not the swarm's. The values are arbitrary
     * and fixed; what they buy is that no day of one of the three lands on the same generator state
     * as a day of another, so a change to one daily leaves the others where they were.
     */
    private const val MARSH_STREAM = 0x9E3779B9L
    private const val TROPHY_STREAM = 0x7F4A7C15L

    /** `sSwarmMapIdTable`, in its own order, by the names this server's maps carry. */
    val SWARM_MAPS =
        listOf(
            "route_201",
            "route_202",
            "route_203",
            "route_206",
            "route_207",
            "route_208",
            "route_209",
            "route_214",
            "route_215",
            "route_217",
            "route_218",
            "route_221",
            "route_222",
            "route_224",
            "route_225",
            "route_226",
            "route_227",
            "route_228",
            "route_229",
            "route_230",
            "valley_windworks_outside",
            "eterna_forest",
        )
  }
}
