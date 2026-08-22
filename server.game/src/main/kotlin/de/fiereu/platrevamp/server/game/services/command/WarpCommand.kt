package de.fiereu.platrevamp.server.game.services.command

import de.fiereu.platrevamp.common.CharacterPermissions
import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.maps.MapDef
import de.fiereu.platrevamp.maps.MapManager
import de.fiereu.platrevamp.maps.WarpTile
import de.fiereu.platrevamp.server.game.services.WarpService
import de.fiereu.platrevamp.server.game.storage.CharacterStore
import javax.inject.Inject
import javax.inject.Singleton

/**
 * Put a character on a map by its wire address, without a warp tile to stand on.
 *
 * Every other way onto a map goes through content: a door, a story checkpoint, a connection. That
 * is right for a player and useless for a map that has no door yet — a ported one, or one being
 * brought up. `/pos` already reads the address back out, so this is its other half.
 *
 * The address is the one the wire carries and `/pos` prints, NOT a header id: a Platinum header is
 * split across the two bytes a packet has for it, so header 594 is bank 2 map
 * 82. A destination the server has no table for is still allowed, because reaching one is the
 *     point; the client refuses what it cannot draw and says why.
 *
 * WHERE ON THE MAP. A warp writes the character's saved position, so a bad destination is not a bad
 * trip — it is a character that logs in there for ever after. With no coordinates this used to land
 * on (0, 0), which on a map cut out of a larger region is whatever the north-west corner of the
 * bounding rectangle happens to be; on Goldenrod it is open sea. So when the server knows the map's
 * terrain the tile is CHECKED and a bad one is refused by name, and with no coordinates the middle
 * of the biggest place a player can walk is chosen instead of the corner.
 */
@Singleton
class WarpCommand
@Inject
constructor(
    private val warpService: WarpService,
    private val characterStore: CharacterStore,
    private val mapManager: MapManager,
) : ChatCommand {
  override val name = "warp"
  override val usage = "/warp <bank> <map> [x] [y] [region]"
  override val description = "put yourself on a map by its bank and map number"
  override val permission = CharacterPermissions.DEVELOPER

  override suspend fun run(ctx: CommandContext) {
    val args = ctx.args
    if (args.size < 2) {
      ctx.reply("usage: $usage — /pos prints the address you are on now")
      return
    }
    val bank = args[0].toIntOrNull()
    val map = args[1].toIntOrNull()
    if (bank == null || map == null || bank !in 0..255 || map !in 0..255) {
      ctx.reply("bank and map are each a byte (0-255); a header id is not one number here")
      return
    }
    val region: Byte = (args.getOrNull(4)?.toIntOrNull() ?: ctx.state.regionId).toByte()
    val target = mapManager.getMap(region, bank.toByte(), map.toByte())

    val asked = args.getOrNull(2)?.toIntOrNull()
    val askedY = args.getOrNull(3)?.toIntOrNull()
    val x: Int
    val y: Int
    if (asked != null && askedY != null) {
      val why = target?.let { standable(it, asked, askedY) }
      if (why != null) {
        ctx.reply("($asked, $askedY) on $bank:$map $why — pick another, or pass none for a guess")
        return
      }
      x = asked
      y = askedY
    } else {
      val guess = target?.let { middleOfTheLargestWalkableRegion(it) }
      if (guess == null && target?.terrain != null) {
        ctx.reply("no standable tile on $bank:$map — nothing to warp onto")
        return
      }
      x = guess?.first ?: 0
      y = guess?.second ?: 0
    }

    val charId = ctx.characterId
    warpService.executeWarp(
        ctx.session,
        charId,
        WarpTile(
            x = 0,
            y = 0,
            targetRegionId = region,
            targetBankId = bank.toByte(),
            targetMapId = map.toByte(),
            targetX = x,
            targetY = y,
            exitFacing = Direction.DOWN,
        ),
    )
    characterStore.flushCharacterAsync(charId)
    ctx.reply("warping to region $region bank $bank map $map at ($x, $y)")
  }

  /** Why a player on foot cannot stand here, or null when they can. Null too with no terrain. */
  private fun standable(map: MapDef, x: Int, y: Int): String? {
    val terrain = map.terrain ?: return null
    val tile = terrain.tileAt(x, y) ?: return "is off its ${terrain.width}x${terrain.height} plane"
    if (tile.collision.toInt() != 0) return "is a wall"
    if (tile.behavior.isWater) return "is open water"
    return null
  }

  /**
   * A tile to land on when none was named: the one nearest the middle of the map that is part of
   * the LARGEST place a player can walk.
   *
   * Nearest-to-the-middle alone is not enough. Goldenrod's plane is a rectangle cut out of a
   * region, so most of it is the sea the city sits beside, and the sea has single tiles of land in
   * it — (0, 0) is one grass tile with water on every side. Landing there is landing nowhere, and
   * because a warp writes the saved position it is landing nowhere on every login afterwards. The
   * biggest connected region is the town.
   */
  private fun middleOfTheLargestWalkableRegion(map: MapDef): Pair<Int, Int>? {
    val terrain = map.terrain ?: return null
    val w = terrain.width
    val h = terrain.height
    val walkable = BooleanArray(w * h) { standable(map, it % w, it / w) == null }
    val seen = BooleanArray(w * h)
    var best: List<Int> = emptyList()
    for (start in walkable.indices) {
      if (!walkable[start] || seen[start]) continue
      val region = mutableListOf<Int>()
      val queue = ArrayDeque(listOf(start))
      seen[start] = true
      while (queue.isNotEmpty()) {
        val at = queue.removeFirst()
        region += at
        val x = at % w
        val y = at / w
        if (x > 0) push(at - 1, walkable, seen, queue)
        if (x < w - 1) push(at + 1, walkable, seen, queue)
        if (y > 0) push(at - w, walkable, seen, queue)
        if (y < h - 1) push(at + w, walkable, seen, queue)
      }
      if (region.size > best.size) best = region
    }
    if (best.isEmpty()) return null
    val cx = w / 2
    val cy = h / 2
    val pick = best.minBy { kotlin.math.abs(it % w - cx) + kotlin.math.abs(it / w - cy) }
    return pick % w to pick / w
  }

  private fun push(at: Int, walkable: BooleanArray, seen: BooleanArray, queue: ArrayDeque<Int>) {
    if (walkable[at] && !seen[at]) {
      seen[at] = true
      queue.addLast(at)
    }
  }
}
