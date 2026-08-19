package de.fiereu.platrevamp.server.game.services

import de.fiereu.platrevamp.maps.BgEventDef
import de.fiereu.platrevamp.maps.MapDef
import de.fiereu.platrevamp.maps.WarpTile
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

/**
 * A map's warps and signs as this player sees them.
 *
 * [MapDef] lists the events where the cartridge baked them. `SetWarpEventPos` and `SetBgEventPos`
 * move one off the tile so the other answers — Valley Windworks parks the warp at (243, 650) until
 * the Works Key unlocks the door, then parks the sign instead. That is a per-player overlay, the
 * same shape as [NpcService]'s story placement: the flag is the source of truth, so a step cannot
 * race the OnTransition that would have written the same move.
 *
 * Maps whose scripts only swap which destination a tile answers to (the lakes, Spear Pillar) stay
 * on the baked positions until they are named here.
 */
internal object MapEventLayout {

  fun warps(map: MapDef, storyFlags: Set<String>): List<WarpTile> =
      when {
        isValleyWindworksOutside(map) &&
            SinnohFlags.FLAG_UNLOCKED_VALLEY_WINDWORKS_DOOR !in storyFlags ->
            map.warps.mapIndexed { i, warp ->
              if (i == VALLEY_WINDWORKS_DOOR_WARP) warp.copy(x = PARK_X, y = PARK_Y) else warp
            }
        else -> map.warps
      }

  fun bgEvents(map: MapDef, storyFlags: Set<String>): List<BgEventDef> =
      when {
        isValleyWindworksOutside(map) &&
            SinnohFlags.FLAG_UNLOCKED_VALLEY_WINDWORKS_DOOR in storyFlags ->
            map.bgEvents.mapIndexed { i, event ->
              if (i == VALLEY_WINDWORKS_DOOR_SIGN) event.copy(x = PARK_X, y = PARK_Y) else event
            }
        else -> map.bgEvents
      }

  fun warpAt(map: MapDef, storyFlags: Set<String>, x: Int, y: Int): WarpTile? =
      warps(map, storyFlags).find { it.x == x && it.y == y }

  private fun isValleyWindworksOutside(map: MapDef): Boolean =
      (map.regionId.toInt() and 0xFF) == SINNOH &&
          (map.bankId.toInt() and 0xFF) == VALLEY_WINDWORKS_BANK &&
          (map.mapId.toInt() and 0xFF) == VALLEY_WINDWORKS_MAP

  private const val SINNOH = 3
  private const val VALLEY_WINDWORKS_BANK = 0
  private const val VALLEY_WINDWORKS_MAP = 200
  private const val VALLEY_WINDWORKS_DOOR_WARP = 0
  private const val VALLEY_WINDWORKS_DOOR_SIGN = 1
  private const val PARK_X = 243
  private const val PARK_Y = 650
}
