package de.fiereu.platrevamp.server.game.services

import de.fiereu.network.SessionContext
import de.fiereu.platrevamp.common.enums.EncounterMethod
import de.fiereu.platrevamp.common.enums.MapType
import de.fiereu.platrevamp.common.enums.TileBehavior
import de.fiereu.platrevamp.maps.MapDef
import de.fiereu.platrevamp.maps.WildEncounterSlot
import de.fiereu.platrevamp.maps.WildEncounterTable
import de.fiereu.platrevamp.server.game.session.PLAYER_STATE
import de.fiereu.platrevamp.server.game.storage.CharacterStore
import io.github.oshai.kotlinlogging.KotlinLogging
import javax.inject.Inject
import javax.inject.Singleton
import kotlin.random.Random

private val log = KotlinLogging.logger {}

// The GBA rolls a land encounter out of 2880 with the table rate scaled by 16.
private const val ENCOUNTER_ROLL_MAX = 2880
private const val ENCOUNTER_RATE_SCALE = 16

/** Rolls a wild encounter when a player's step lands somewhere wild, and starts the battle. */
@Singleton
class EncounterService
@Inject
constructor(
    private val characterStore: CharacterStore,
    private val battleService: BattleService,
    private val worldClock: WorldClock,
) {

  private val random: Random = Random.Default

  /** Called after a completed step. Starts a wild battle if the tile and roll call for one. */
  fun onStep(session: SessionContext, charId: Long, map: MapDef, x: Int, y: Int) {
    if (battleService.inBattle(charId)) return
    val tile = map.tileAt(x, y) ?: return
    val method = methodAt(session, map, tile.behavior) ?: return
    // TODO: Fishing needs the rod-use flow to exist first; each rod then rolls its own table
    //  (OLD_ROD/GOOD_ROD/SUPER_ROD) from the tile the line lands on, not from a step.
    val table = map.encounterTable(method) ?: return
    if (!hasUsablePartyMon(charId)) return
    if (!rollsEncounter(table)) return
    val slot = pickSlot(table.slotsAt(worldClock.timeOfDay())) ?: return
    val level = random.nextInt(slot.minLevel, slot.maxLevel + 1)
    log.info {
      "Wild encounter for char=$charId at ($x, $y) by $method: species ${slot.speciesId} level $level"
    }
    battleService.startWildBattle(session, slot.speciesId, level)
  }

  /**
   * Which table a step at [behavior] rolls, or null for a step that meets nothing.
   *
   * Grass rolls the land table anywhere; a cave floor is the grass of a cave, so on a cave map
   * every walkable tile rolls it — which is the shape the cartridge has, and the reason Zubat finds
   * you where nothing grows. Water rolls its own table, but only under a surfer: the shoreline tile
   * a walker stands on is dry.
   *
   * A cave WITH grass in it is not a cave. The source cartridge marks Viridian Forest, all twelve
   * Safari Zone areas and Mount Silver's upper mountainside as `MAP_TYPE_CAVE`, and every one of
   * them is full of tall grass — so the rule above met a Pokemon on the forest path. Measured over
   * the 116 ported cave maps: 101 hold no grass tile at all and 15 do, and not one true cave has a
   * stray one, which is what makes [MapDef.hasGrass] the tell rather than a list of exceptions.
   */
  private fun methodAt(
      session: SessionContext,
      map: MapDef,
      behavior: TileBehavior,
  ): EncounterMethod? =
      when {
        behavior == TileBehavior.TALL_GRASS || behavior == TileBehavior.LONG_GRASS ->
            EncounterMethod.LAND
        behavior == TileBehavior.SURFABLE_WATER ->
            if (session.attributes[PLAYER_STATE]?.isSurfing == true) EncounterMethod.WATER else null
        map.mapType == MapType.UNDERGROUND && !map.hasGrass -> EncounterMethod.LAND
        else -> null
      }

  private fun hasUsablePartyMon(charId: Long): Boolean =
      characterStore.getCharacter(charId)?.pokemon?.any { it.hp > 0 } ?: false

  private fun rollsEncounter(table: WildEncounterTable): Boolean {
    val chance = (table.encounterRate * ENCOUNTER_RATE_SCALE).coerceAtMost(ENCOUNTER_ROLL_MAX)
    return random.nextInt(ENCOUNTER_ROLL_MAX) < chance
  }

  /** Picks a slot weighted by its encounter rate. */
  private fun pickSlot(slots: List<WildEncounterSlot>): WildEncounterSlot? {
    val total = slots.sumOf { it.weight }
    if (total <= 0) return null
    var roll = random.nextInt(total)
    for (slot in slots) {
      roll -= slot.weight
      if (roll < 0) return slot
    }
    return slots.lastOrNull()
  }
}
