package de.fiereu.platrevamp.server.game.services

import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.maps.BgEventDef
import de.fiereu.platrevamp.maps.MapDef
import de.fiereu.platrevamp.maps.WarpTile
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

/**
 * A map's warps, signs and forced moves as this player sees them.
 *
 * [MapDef] lists the events where the cartridge baked them. `SetWarpEventPos` and `SetBgEventPos`
 * move one off the tile so the other answers — Valley Windworks parks the warp at (243, 650) until
 * the Works Key unlocks the door, then parks the sign instead. That is a per-player overlay, the
 * same shape as [NpcService]'s story placement: the flag is the source of truth, so a step cannot
 * race the OnTransition that would have written the same move.
 *
 * Maps whose scripts only swap which destination a tile answers to (the lakes, Spear Pillar) stay
 * on the baked positions until they are named here.
 *
 * [stepLanding] is the same idea for collision: where a step ends is not always the next tile, and
 * on a Sinnoh map the terrain byte is what says so. Anything that needs the player's own state
 * (surfing, a boulder pushed onto a tile) stays with the mover, which is the half that has it.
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

  /**
   * The tile a step out of ([fromX], [fromY]) in [direction] ends on.
   *
   * A step is not always one tile, and on a Sinnoh map the terrain byte ahead is what says how far.
   * The three lengths are the engine's own, read off the movement actions it plays and the tile it
   * plays them from (`player_move.c`, `PlayerAvatar_CheckCollision` and the order the
   * `SetMovement_*` functions test its bits in):
   * - **two** tiles over a `JUMP_<dir>` tile, which is `JUMP_FAR`: two units a frame for sixteen
   *   frames against a sixteen-unit tile. `WillJump` reads the tile ahead and nothing else.
   * - **three** tiles over a `JUMP_<dir>_TWICE` tile, which is `JUMP_DISTORTION_WORLD`: the same
   *   two units a frame for 8 * 3 of them. `WillJumpTwice` also reads only the tile ahead. All 224
   *   of Sinnoh's are the gaps between the Distortion World's platforms.
   * - **one** tile otherwise, including the step onto a bike ramp, which `WillHitBikeRamp` allows
   *   whatever the ramp tile's collision bit says.
   *
   * None of that needs anything but the map, so none of it is taken on the client's word.
   *
   * [claimedTiles] is, and it is asked exactly once: **off** a ramp tile. There the ramp's own
   * forced movement throws the rider either three tiles (`JUMP_FARTHER`, four units a frame for
   * twelve) or one (`JUMP_NEAR_SLOW`, one unit for sixteen), and which of the two is the cycling
   * gear -- state the engine keeps and the wire has never carried. The client is the only thing
   * that knows, so it says, and the answer is clamped to the two lengths the engine can play. A
   * ramp is the only tile in the region where the terrain does not settle it: 24 of them, in
   * Wayward Cave, Victory Road, Oreburgh Gate and on Route 227.
   *
   * Nothing about the landing is checked here: the engine's jump does not look at where it lands
   * either, and whether the player may be there, or is off the map and crossing into the next one,
   * is the mover's question.
   */
  fun stepLanding(
      map: MapDef,
      fromX: Int,
      fromY: Int,
      direction: Direction,
      claimedTiles: Int = 1,
  ): Pair<Int, Int> {
    // A map this server has no surface for answers with the client's own count and nothing else.
    if (surfaceIsClientOwned(map)) {
      val span = claimedTiles.coerceIn(1, 3)
      return (fromX + direction.dx * span) to (fromY + direction.dy * span)
    }
    val ahead = map.tileAt(fromX + direction.dx, fromY + direction.dy)?.behavior
    val tiles =
        when {
          ahead?.jumpsWhenWalking == direction -> 2
          ahead?.jumpsTwiceWhenWalking == direction -> 3
          map.tileAt(fromX, fromY)?.behavior?.rampRidesToward == direction ->
              if (claimedTiles == 3) 3 else 1
          else -> 1
        }
    return (fromX + direction.dx * tiles) to (fromY + direction.dy * tiles)
  }

  /**
   * True on a map whose walkable surface is not the one this server has data for.
   *
   * The Distortion World is built out of floating platforms rather than a plane, and the engine
   * asks one for its attributes by three coordinates:
   * `GetCurrentFloatingPlatformTileAttributes(system, tileX, tileY, tileZ)`. The land data behind
   * the map header is a flattening of that stack, and it agrees with the surface a player is
   * standing on nowhere in particular. Driven on B1F on 2026-09-04 the two disagreed both ways
   * within six tiles: the engine walked (26, 12) and (27, 12), which this plane marks impassable,
   * and it bumped into (32, 12), which this plane marks clear.
   *
   * So this server's answer about a Distortion World tile is not wrong in a way more terrain
   * reading fixes -- it is an answer about a different surface. Until the platform stack is
   * generated the way every other plane is, a step here is taken as the client reports it: bounded
   * to the three tiles a movement action can cover and to the map, and nothing else. The engine's
   * own collision is what holds a player on the platforms, which on these ten maps is where it held
   * them in the cartridge.
   *
   * Removing this needs the platform data as planes, one per (map, height), and a height on the
   * player's own position; nothing short of that lets this side see the floor.
   */
  fun surfaceIsClientOwned(map: MapDef): Boolean =
      (map.regionId.toInt() and 0xFF) == SINNOH &&
          (map.bankId.toInt() and 0xFF) == DISTORTION_WORLD_BANK &&
          (map.mapId.toInt() and 0xFF) in DISTORTION_WORLD_MAPS

  private fun isValleyWindworksOutside(map: MapDef): Boolean =
      (map.regionId.toInt() and 0xFF) == SINNOH &&
          (map.bankId.toInt() and 0xFF) == VALLEY_WINDWORKS_BANK &&
          (map.mapId.toInt() and 0xFF) == VALLEY_WINDWORKS_MAP

  private const val SINNOH = 3
  private const val DISTORTION_WORLD_BANK = 2
  /**
   * 1F, B1F..B4F, B5F..B7F, Giratina's room and the Turnback Cave room. Bank 2 map 66 is not one.
   */
  private val DISTORTION_WORLD_MAPS = (61..65) + (67..71)
  private const val VALLEY_WINDWORKS_BANK = 0
  private const val VALLEY_WINDWORKS_MAP = 200
  private const val VALLEY_WINDWORKS_DOOR_WARP = 0
  private const val VALLEY_WINDWORKS_DOOR_SIGN = 1
  private const val PARK_X = 243
  private const val PARK_Y = 650
}
