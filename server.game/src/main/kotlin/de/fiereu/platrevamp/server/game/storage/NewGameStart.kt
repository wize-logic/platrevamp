package de.fiereu.platrevamp.server.game.storage

import de.fiereu.platrevamp.common.DynamicWarp
import de.fiereu.platrevamp.common.HealLocation
import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.story.generated.hoenn.HoennFlags
import de.fiereu.platrevamp.story.generated.hoenn.HoennVars
import de.fiereu.platrevamp.story.generated.kanto.KantoFlags

/**
 * Where a fresh character starts and the story state its source game would already have set. Every
 * region needs its own entry, so a new region is one function here rather than another branch in
 * [CharacterStore].
 */
internal data class NewGameStart(
    val bankId: Byte,
    val mapId: Byte,
    val x: Short,
    val y: Short,
    val dynamicWarp: DynamicWarp? = null,
    /**
     * The respawn the opening sets before the player can reach a Pokémon Center. Both decomps set
     * it from a script that branches (on gender in Emerald, on a scene var in FireRed), so it is
     * spelled out here rather than carried by the map the way a Center's is.
     */
    val healLocation: HealLocation,
    val storyFlags: Set<String> = emptySet(),
    val storyVars: Map<String, Int> = emptyMap(),
)

internal object NewGameStarts {

  fun forRegion(region: Region, female: Boolean): NewGameStart =
      when (region) {
        Region.HOENN -> hoenn(female)
        Region.KANTO -> kanto()
      }

  /** Emerald opens in the moving truck, whose exit goes through the player's dynamic warp. */
  private fun hoenn(female: Boolean): NewGameStart =
      NewGameStart(
          bankId = 75,
          mapId = 40,
          x = 2,
          y = 2,
          dynamicWarp =
              DynamicWarp(
                  Region.HOENN.wireValue,
                  50,
                  9,
                  if (female) 12 else 3,
                  10,
                  Direction.RIGHT,
              ),
          // InsideOfTruck: setrespawn HEAL_LOCATION_LITTLEROOT_TOWN_{BRENDANS,MAYS}_HOUSE_2F.
          healLocation =
              HealLocation(
                  regionId = Region.HOENN.wireValue,
                  bankId = 51,
                  mapId = if (female) 1 else 3,
                  x = 4,
                  y = 2,
              ),
          storyFlags =
              HoennFlags.initiallySet +
                  (if (female) HoennFlags.femaleIntro else HoennFlags.maleIntro) +
                  HoennFlags.FLAG_HIDE_MAP_NAME_POPUP,
          storyVars =
              mapOf(
                  HoennVars.VAR_LITTLEROOT_INTRO_STATE to if (female) 2 else 1,
                  (if (female) HoennVars.VAR_LITTLEROOT_HOUSES_STATE_MAY
                  else HoennVars.VAR_LITTLEROOT_HOUSES_STATE_BRENDAN) to 1,
              ),
      )

  /**
   * FireRed opens in the player's bedroom above their house in Pallet Town, at the coordinates its
   * new game code warps to. Nothing about the opening depends on the player's gender.
   */
  private fun kanto(): NewGameStart =
      NewGameStart(
          bankId = 4,
          mapId = 1,
          x = 6,
          y = 6,
          // PalletTown_PlayersHouse_2F_EventScript_SetRespawn: setrespawn
          // HEAL_LOCATION_PALLET_TOWN.
          healLocation =
              HealLocation(
                  regionId = Region.KANTO.wireValue,
                  bankId = 3,
                  mapId = 0,
                  x = 6,
                  y = 8,
              ),
          storyFlags = KantoFlags.initiallySet,
      )
}
