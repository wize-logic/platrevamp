package de.fiereu.platrevamp.server.game.services

import de.fiereu.network.PacketEvent
import de.fiereu.network.SessionContext
import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.common.enums.TileBehavior
import de.fiereu.platrevamp.common.utils.isNdsRegion
import de.fiereu.platrevamp.maps.MapDef
import de.fiereu.platrevamp.maps.MapManager
import de.fiereu.platrevamp.net.game.packets.EntityFaceTurnPacket
import de.fiereu.platrevamp.net.game.packets.EntityMovePacket
import de.fiereu.platrevamp.net.game.packets.FaceDirectionPacket
import de.fiereu.platrevamp.net.game.packets.GbaEntityMovePacket
import de.fiereu.platrevamp.net.game.packets.MapData
import de.fiereu.platrevamp.net.game.packets.MovementPacket
import de.fiereu.platrevamp.net.game.packets.NpcUpdatePacket
import de.fiereu.platrevamp.server.game.session.PLAYER_STATE
import de.fiereu.platrevamp.server.game.session.PlayerState
import de.fiereu.platrevamp.server.game.session.setMapAddress
import de.fiereu.platrevamp.server.game.storage.CharacterStore
import io.github.oshai.kotlinlogging.KotlinLogging
import javax.inject.Inject
import javax.inject.Singleton

private val log = KotlinLogging.logger {}

@Singleton
class MovementService
@Inject
constructor(
    private val warpService: WarpService,
    private val mapLoadService: MapLoadService,
    private val npcService: NpcService,
    private val presenceService: PresenceService,
    private val mapManager: MapManager,
    private val characterStore: CharacterStore,
    private val encounterService: EncounterService,
    private val mapScriptService: MapScriptService,
    private val trainerSightService: TrainerSightService,
    private val fieldMoveService: FieldMoveService,
    private val safariService: SafariService,
) {

  /**
   * One step, answered the way 31914's server answers its client.
   *
   * That client commits a step locally and only then sends c2s 0x06 with the tile it LEFT and the
   * direction (`ln1.bI`); a bump into a wall goes up the same way, from the tile it stayed on. It
   * expects nothing back: no acknowledgement, no sequence, no refusal packet, and an echo of its
   * own position would only stall it (`FL1.lf` restarts the step timer on every one). So:
   * - a step from the tile the server holds is checked against the terrain and either taken, or
   *   kept as the turn it also is, with nothing sent to the stepper either way;
   * - a step from any other tile is a desync, answered with the hard seat (s2c 0x11, `Tp0` ->
   *   `NV0.yN0`), which is the one packet that client takes as an authoritative position;
   * - nothing counts how often steps arrive. The client paces itself (`NV0.bj1`) and has no answer
   *   for a server that refuses an honest step for its timing.
   */
  fun onMovement(event: PacketEvent<MovementPacket>) {
    val ctx = event.session
    val state = ctx.attributes[PLAYER_STATE] ?: return
    val charId = state.characterId ?: return
    val msg = event.packet
    log.debug { "Movement: char=$charId from (${msg.x}, ${msg.y}) dir=${msg.direction}" }

    // Every step until the client asks for its player again belongs to the map it left, and one
    // left over could fire a second warp. That client is input-locked over the same window
    // (`Ot.Z02.I6`, released by the seat), so nothing honest is lost.
    if (state.justWarped) return

    val stored = characterStore.getCharacter(charId) ?: return
    val currentMap =
        mapManager.getMap(
            stored.info.positionRegionId,
            stored.info.positionBankId,
            stored.info.positionMapId,
        ) ?: return
    val fromX = stored.info.positionX.toInt()
    val fromY = stored.info.positionY.toInt()

    if (msg.x != fromX || msg.y != fromY) {
      log.info {
        "DESYNC: char=$charId stepped from (${msg.x}, ${msg.y}), seated on ($fromX, $fromY)"
      }
      seat(ctx, charId, currentMap, fromX, fromY, state.facingDirection)
      return
    }

    // A script holds the player, which on that client is the s2c 0x0E lock: no step is sent while
    // it holds, so one that arrives anyway changes nothing, the facing included.
    if (state.inDialog) {
      log.info { "LOCKED: char=$charId stepped ${msg.direction} while a script held them" }
      return
    }

    // How far the step went. A walk is one tile, a ledge two, a Distortion World gap three, and a
    // ramp throws a rider one or three depending on a gear only the client has.
    val (toX, toY) = MapEventLayout.stepLanding(currentMap, fromX, fromY, msg.direction, msg.tiles)

    // Stairs and arrow warps fire from the tile the player stands on.
    val standingBehavior = currentMap.tileAt(fromX, fromY)?.behavior
    if (standingBehavior?.warpsWhenWalking == msg.direction) {
      val onTileWarp = MapEventLayout.warpAt(currentMap, stored.storyFlags, fromX, fromY)
      if (onTileWarp != null) {
        state.facingDirection = msg.direction
        warpService.executeWarp(ctx, charId, onTileWarp)
        return
      }
    }

    // Walking off the edge of a map hands the player to the neighbouring map, if there is one. A
    // jump does not: a connection places the player by the crossing axis, which says nothing about
    // where a three-tile hop over the edge would land, and Sinnoh puts no jump tile on a map edge.
    if (toX !in 0 until currentMap.width || toY !in 0 until currentMap.height) {
      val connection =
          if (msg.tiles != 1) null
          else currentMap.connections.find { it.direction == msg.direction }
      // Connections stay inside one region.
      val targetMap =
          connection?.let {
            mapManager.getMap(currentMap.regionId, it.targetBank.toByte(), it.targetMap.toByte())
          }
      if (connection == null || targetMap == null) {
        turn(ctx, charId, state, msg.direction, "no connection carries a step to ($toX, $toY)")
        return
      }
      val entryX =
          when (msg.direction) {
            Direction.LEFT -> targetMap.width - 1
            Direction.RIGHT -> 0
            else -> fromX - connection.unknown
          }
      val entryY =
          when (msg.direction) {
            Direction.UP -> targetMap.height - 1
            Direction.DOWN -> 0
            else -> fromY - connection.unknown
          }
      // A crossing the data does not cover, or one that lands inside collision, is a wall: a
      // clamped coordinate is a tile the connection never named, and it has put players under the
      // map.
      if (entryX !in 0 until targetMap.width ||
          entryY !in 0 until targetMap.height ||
          !isWalkable(targetMap, entryX, entryY, state, msg.direction)) {
        turn(
            ctx,
            charId,
            state,
            msg.direction,
            "($entryX, $entryY) on the far map is not somewhere to land",
        )
        return
      }
      state.facingDirection = msg.direction
      edgeTransition(ctx, charId, currentMap.regionId, connection, entryX.toByte(), entryY.toByte())
      return
    }

    // A door only warps when walked into from below, a ladder warps on the step itself.
    val targetBehavior = currentMap.tileAt(toX, toY)?.behavior
    val stepsIntoWarp =
        when (targetBehavior) {
          TileBehavior.DOOR -> msg.direction == Direction.UP
          else -> targetBehavior?.warpsOnStep == true
        }
    val warp =
        if (!stepsIntoWarp) null else MapEventLayout.warpAt(currentMap, stored.storyFlags, toX, toY)
    if (warp != null) {
      log.info { "WARP at ($toX, $toY) facing ${msg.direction}" }
      state.facingDirection = msg.direction
      warpService.executeWarp(ctx, charId, warp)
      return
    }

    if (fieldMoveService.tryPushBoulder(ctx, state, currentMap, toX, toY, msg.direction)) {
      turn(ctx, charId, state, msg.direction, "pushed the boulder on ($toX, $toY)")
      return
    }

    // Collision, except where the surface this would check is not the one the player is on: the
    // Distortion World's is a stack of floating platforms and the plane behind its header is a
    // flattening of them that agrees with neither direction (MapEventLayout.surfaceIsClientOwned).
    // Checking it there refused the tiles the engine walks and allowed the ones it does not, so the
    // step is taken on the client's word inside the map's own bounds.
    val clientOwned = MapEventLayout.surfaceIsClientOwned(currentMap)
    if (clientOwned) {
      log.debug { "UNMODELLED SURFACE: char=$charId stepping to ($toX, $toY) on its own word" }
    } else if (!isWalkable(currentMap, toX, toY, state, msg.direction)) {
      turn(ctx, charId, state, msg.direction, "($toX, $toY) is not a tile to stand on")
      return
    }

    state.facingDirection = msg.direction
    characterStore.updatePosition(charId, toX.toShort(), toY.toShort(), facing = msg.direction)
    state.x = toX.toShort()
    state.y = toY.toShort()

    // Riding ashore ends the ride, the way the avatar dismounts on the sand in the decomp. There
    // is no script and no question here: the tile the step landed on is the whole answer.
    if (state.isSurfing && currentMap.tileAt(toX, toY)?.behavior?.isWater != true) {
      fieldMoveService.setSurfing(ctx, state, false)
    }

    // A Sinnoh overworld map is a stretch of a shared matrix rather than a rectangle with edges,
    // so a step can leave one map for the next without ever leaving the plane.
    val map = changedZone(ctx, charId, currentMap, toX, toY) ?: currentMap

    // The client already walked itself there, so only the observers need telling.
    presenceService.broadcastToObservers(
        ctx,
        movePacket(charId, map, toX, toY, msg.direction),
    )

    // The Great Marsh's allowance is paid by the step itself, whatever else the step goes on to
    // trigger, the way `Field_UpdateSafari` pays it out of `Field_ProcessStep`. A step that spends
    // the last of it meets nothing on its way out.
    val safariOver = safariService.onStep(ctx, state, map)

    // A trainer noticing the player comes first, then a story coordinate event, then a random
    // encounter — the order `Field_CheckStandardInput` runs them in.
    if (trainerSightService.onStep(ctx, state, map, toX, toY)) return
    if (!mapScriptService.onStep(ctx, state, map, toX, toY) && !safariOver) {
      encounterService.onStep(ctx, charId, map, toX, toY)
    }
  }

  /**
   * The matrix's own header grid, which is the only thing that says which map a tile belongs to on
   * a region built this way: `FieldMap_ChangeZone` reads exactly this and swaps the map header
   * under the player without moving them. Until it was read here every Sinnoh overworld map except
   * the one a character logs in on was unreachable — Twinleaf Town's coordinate triggers kept
   * firing while the player stood on Route 201, and Route 201's own never did.
   *
   * Returns the map the player is now on, or null when the step stayed on the one they were on.
   */
  private fun changedZone(
      ctx: SessionContext,
      charId: Long,
      from: MapDef,
      x: Int,
      y: Int,
  ): MapDef? {
    val header = from.terrain?.headerAt(x, y) ?: return null
    val current = ((from.bankId.toInt() and 0xFF) shl 8) or (from.mapId.toInt() and 0xFF)
    if (header == current) return null
    val bank = (header shr 8).toByte()
    val mapId = (header and 0xFF).toByte()
    // A cell the matrix leaves to MAP_HEADER_EVERYWHERE has no map of its own; those cells carry
    // no land data either, so nothing can stand on one.
    val target = mapManager.getMap(from.regionId, bank, mapId) ?: return null

    val state = ctx.attributes[PLAYER_STATE]
    // A ported header is a byte above 127, so the address goes through the masking setter: the
    // signed value would never equal the map's own id again, and every step after it is refused.
    state?.setMapAddress(from.regionId.toInt(), bank.toInt(), mapId.toInt())
    characterStore.updatePosition(charId, x.toShort(), y.toShort(), bank, mapId)
    characterStore.flushCharacterAsync(charId)
    presenceService.refresh(ctx)
    npcService.spawnNpcsForMap(ctx, bank.toInt(), mapId.toInt(), from.regionId.toInt())
    if (state != null) mapScriptService.onMapEnter(ctx, state, target)

    log.info { "Player $charId changed zone to bank=$bank map=$mapId" }
    return target
  }

  /**
   * A step that went nowhere, kept as the turn it also was.
   *
   * That client sends its own wall bumps as steps from the tile it stayed on, so a refused step is
   * ordinary play and is answered the same way: the facing is the player's, the position is the
   * server's, and the stepper hears nothing. If the client did move, its next step comes from the
   * wrong tile and is seated then.
   */
  private fun turn(
      ctx: SessionContext,
      charId: Long,
      state: PlayerState,
      direction: Direction,
      detail: String,
  ) {
    log.info { "REFUSED: char=$charId kept on (${state.x}, ${state.y}) facing $direction; $detail" }
    state.facingDirection = direction
    characterStore.updatePosition(charId, state.x, state.y, facing = direction)
    presenceService.broadcastToObservers(
        ctx,
        EntityFaceTurnPacket(entityId = charId, facing = direction.ordinal.toByte()),
    )
  }

  /**
   * The hard seat, s2c 0x11: the client drops its queue and stands where it is told, with no walk
   * and no legality check of its own (`NV0.yN0`). The elevation byte is 0xF6, that client's -10,
   * "not yet known", which it settles from the tile.
   */
  private fun seat(
      ctx: SessionContext,
      charId: Long,
      map: MapDef,
      x: Int,
      y: Int,
      direction: Direction,
  ) {
    ctx.send(
        NpcUpdatePacket(
            entityId = charId,
            regionId = map.regionId.toInt() and 0xFF,
            bankId = map.bankId.toInt() and 0xFF,
            mapId = map.mapId.toInt() and 0xFF,
            x = x,
            y = y,
            movementMode = 0xF6,
            heading = direction.ordinal,
        ))
  }

  /**
   * One entity's step, in the packet its map's grid fits.
   *
   * A GBA map is at most 127 tiles a side, so 0xEA packs its tile into two U8s. An NDS map is a
   * matrix and its tiles are global: Twinleaf Town's are around (116, 886). Encoding one of those
   * as U8 throws inside the codec, and the write is lost with it -- so every step taken outdoors in
   * Sinnoh reached the database and no observer at all, while spawns (S16) and face turns (no
   * coordinate) arrived normally. 0xE4 is the same step with S16 tiles, and the client has always
   * read it.
   */
  private fun movePacket(
      charId: Long,
      map: MapDef,
      x: Int,
      y: Int,
      direction: Direction,
  ): Any =
      if (isNdsRegion(map.regionId.toInt() and 0xff))
          EntityMovePacket(entityId = charId, x = x, y = y, direction = direction)
      else
          GbaEntityMovePacket(
              entityId = charId,
              bankId = map.bankId.toInt() and 0xff,
              mapId = map.mapId.toInt() and 0xff,
              x = x,
              y = y,
              movementMode = 2,
              direction = direction,
          )

  /** Turning in place (c2s 0x07). Only observers need it, the client has already turned itself. */
  fun onFaceDirection(event: PacketEvent<FaceDirectionPacket>) {
    val ctx = event.session
    val state = ctx.attributes[PLAYER_STATE] ?: return
    val charId = state.characterId ?: return
    // Locked by a script: that client sends no turn while it is, and no echo answers one.
    if (state.inDialog) return
    val msg = event.packet
    state.facingDirection = msg.direction
    characterStore.updatePosition(charId, state.x, state.y, facing = msg.direction)

    presenceService.broadcastToObservers(
        ctx,
        EntityFaceTurnPacket(entityId = charId, facing = msg.direction.ordinal.toByte()),
    )
  }

  /**
   * Whether a step lands somewhere the player can be, which is the collision bit, what the tile is,
   * and — since Strength — whether a boulder is standing on it.
   *
   * **Water carries no collision.** Sinnoh's surfable tiles all have the impassable bit clear,
   * because on the cartridge it is the avatar's own state that keeps a walking player off them, and
   * that state is the client's. So until this asked, every one of them was walkable on foot here: a
   * player could stroll out to the middle of a lake and stand there.
   *
   * **A boulder is an object, not a tile.** Victory Road's 26 rocks sit on walkable floor, so
   * reading the tile alone let a player walk through every one of them. The engine blocks them
   * locally; this is the server's half of the same wall.
   */
  private fun isWalkable(
      map: MapDef,
      x: Int,
      y: Int,
      state: PlayerState,
      into: Direction
  ): Boolean {
    if (x !in 0 until map.width || y !in 0 until map.height) return false
    if (fieldMoveService.boulderAt(state, map, x, y) != null) return false
    // A bike ramp is an impassable tile a rider gets onto anyway: `PlayerAvatar_WillHitBikeRamp`
    // answers before any set-movement function reads the collision bit, and the ramp's own forced
    // movement throws the rider off again. On foot nothing reads it and the bit stands.
    if (map.tileAt(x, y)?.behavior?.rampRidesToward == into) return true
    // A cell a matrix leaves empty carries no land data, so there is nothing there to stand on --
    // and on a shared plane a whole region's worth of them sit at the edges where the world stops.
    // `tileAt` cannot tell those from a map this server has no plane for at all, so the plane's
    // presence does: with one, an unknown tile is a wall; without one (the GBA regions, whose
    // geometry is the map's own block data) it stays the allow it has always been.
    val tile = map.tileAt(x, y) ?: return map.terrain == null
    if (tile.blocksMovement()) return false
    return when (tile.behavior) {
      // Only something riding on the water gets onto the water.
      TileBehavior.SURFABLE_WATER -> state.isSurfing
      // A waterfall is ridden down by walking into it from above and climbed only by the move,
      // which is `FieldMoveService.useWaterfall` and an A press.
      TileBehavior.WATERFALL -> state.isSurfing && into == Direction.DOWN
      else -> true
    }
  }

  private fun edgeTransition(
      ctx: SessionContext,
      charId: Long,
      regionId: Byte,
      connection: MapData.GbaConnection,
      targetX: Byte,
      targetY: Byte,
  ) {
    val targetBank = connection.targetBank.toByte()
    val targetMap = connection.targetMap.toByte()
    val map = mapManager.getMap(regionId, targetBank, targetMap) ?: return

    val state = ctx.attributes[PLAYER_STATE]
    if (state != null) {
      state.setMapAddress(regionId.toInt(), targetBank.toInt(), targetMap.toInt())
      state.x = targetX.toShort()
      state.y = targetY.toShort()
    }
    characterStore.updatePosition(
        charId,
        targetX.toShort(),
        targetY.toShort(),
        targetBank,
        targetMap,
    )
    characterStore.flushCharacterAsync(charId)
    presenceService.refresh(ctx)

    mapLoadService.preloadConnectedMaps(ctx, map, depth = 1)
    npcService.spawnNpcsForMap(ctx, targetBank.toInt(), targetMap.toInt(), regionId.toInt())

    if (state != null) mapScriptService.onMapEnter(ctx, state, map)

    log.info { "Player $charId edge-transitioned to bank=$targetBank map=$targetMap" }
  }
}
