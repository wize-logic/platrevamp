package de.fiereu.platrevamp.server.game.world

import de.fiereu.platrevamp.maps.MapManager
import java.util.concurrent.ConcurrentHashMap
import javax.inject.Inject
import javax.inject.Singleton

/** One region's bank and map packed into a key, which is all a local warp can name. */
internal fun localMapKey(bankId: Int, mapId: Int): Int =
    ((bankId and 0xFF) shl 8) or (mapId and 0xFF)

/**
 * Which maps a scene could honestly have walked somebody to from the one they were on.
 *
 * A client that runs its own field scenes reports where it ended up, and the server moves the
 * record there. That report was checked three ways: the map exists, the tile is inside it, and the
 * tile is not collision. All three are about the destination being a real place. None of them is
 * about it being a **reachable** place, so any map in the region and any standable tile on it was
 * accepted, and the region is the whole game. Two hand written packets, no client needed, and a
 * player is standing in the last town.
 *
 * The map data already says what a warp can do, so this is that answer read back. A scene moves a
 * player through a door, up a staircase, along an edge, or back the way they came, and every one of
 * those is an edge of the warp graph the maps themselves describe. So the destination has to be one
 * hop from where the player was, in either direction, or the map they are already on.
 *
 * **In either direction** is deliberate rather than lax. A door is a warp tile on one map naming a
 * tile on another, and the return trip is usually the matching tile going back, but not always:
 * some are one way in the data and the scene still sends the player home. Taking both directions
 * costs nothing a cheat can use, because a one hop neighbour is somewhere the player could have
 * walked to unaided in a few seconds, and it keeps every honest scene working.
 *
 * A heal location is in the set as well, for the region rather than for the map: a blackout is the
 * one legitimate move that crosses the whole world, and it is a scene the client runs.
 *
 * Computed once per map on the first ask and kept, because the graph is fixed at the moment the
 * maps are registered and this runs on the movement path.
 */
@Singleton
class WarpNeighbours @Inject constructor(private val mapManager: MapManager) {

  private val cache = ConcurrentHashMap<Int, Set<Int>>()
  private val healPoints = ConcurrentHashMap<Int, Set<Int>>()

  /**
   * The maps a scene on [bankId]:[mapId] could have left the player on, as [localMapKey] values.
   * Always contains the map itself, which is the in-map case.
   */
  fun oneHopFrom(regionId: Int, bankId: Int, mapId: Int): Set<Int> {
    val here = localMapKey(bankId, mapId)
    return cache.computeIfAbsent((regionId and 0xFF shl 16) or here) { build(regionId, here) }
  }

  private fun build(regionId: Int, here: Int): Set<Int> {
    val reachable = mutableSetOf(here)
    for (map in mapManager.all()) {
      if (map.regionId.toInt() and 0xFF != regionId and 0xFF) continue
      val key = localMapKey(map.bankId.toInt(), map.mapId.toInt())
      // Forward: what this map's own exits name. Reverse: the maps whose exits name this one.
      // A dynamic warp names nothing until it is set, so its placeholder target is not an edge.
      val exits =
          map.warps
              .filterNot { it.dynamic }
              .map { localMapKey(it.targetBankId.toInt(), it.targetMapId.toInt()) } +
              map.connections.map { localMapKey(it.targetBank, it.targetMap) }
      if (key == here) reachable += exits else if (here in exits) reachable += key
    }
    reachable += healLocations(regionId)
    return reachable
  }

  /** Every Pokemon Centre in the region, because a blackout goes to one from anywhere. */
  private fun healLocations(regionId: Int): Set<Int> =
      healPoints.computeIfAbsent(regionId and 0xFF) {
        mapManager
            .all()
            .filter { it.regionId.toInt() and 0xFF == regionId and 0xFF && it.healLocation != null }
            .map { localMapKey(it.bankId.toInt(), it.mapId.toInt()) }
            .toSet()
      }
}
