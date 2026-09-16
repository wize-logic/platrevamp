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
    private val violations: ViolationLog,
) {

  /**
   * How fast a player may take tiles.
   *
   * Collision was checked on every step and the position was always the server's, so this was never
   * a way through a wall. It was a way to cross Sinnoh in the time it takes to cross a room:
   * nothing above the socket asked how *often* a step arrived, and the pipeline's flood limiter
   * sits at a few hundred frames a second.
   *
   * **The ceiling is the console's frame rate, and it has to be.** A step is reported when the
   * engine commits a movement action (`PlayerAvatar_SetMovement`, which `PlayerAvatar_MoveMain`
   * reaches only once the previous action has ended), so an honest client cannot report more than
   * one step per frame however fast it is going. Sixty a second is therefore a ceiling nothing
   * played on a paced client can touch, and it still holds a scripted walker to twice the fastest
   * the game itself moves anyone.
   *
   * Anything lower is a number set against one of the engine's speeds, and the engine has several:
   * `MovementAction_InitWalk` spends eight frames on a walked tile (7.5 a second), four running,
   * surfing or sliding on ice (15), two on the bike's top gear, a fast ice slide and the forced
   * descent of the Cycling Road (30), and one on the fastest action of all. Twelve a second, the
   * first number here, refused every third step of a bike ride. Thirty-two, the second, cleared the
   * bike by six percent, which is not a margin: a ride sat at 94% of the ceiling for as long as it
   * lasted, and anything systematic on top of that (a guest paced a fraction sharp against a panel,
   * a forced-movement tile, a host that runs a hair over sixty) spent the burst and then refused a
   * step every few seconds for the rest of the ride.
   *
   * That refusal used to be an expensive one: the client was answered with a position, and a
   * position was a teleport that re-seated the avatar and cancelled the action underneath it. It is
   * cheap now: a refusal that leaves the player where they already are goes back as a face turn
   * ([correct]), and the client holds a position until the avatar has finished its step before it
   * so much as looks at it. The ceiling stays where it is regardless: refusing an honest step still
   * costs more than letting an impossible one through.
   *
   * The burst is two seconds of it, so a connection that goes quiet and then delivers a handful at
   * once is not refused. Past that the step is dropped and the client is snapped back to the tile
   * the server has, which is the same correction a desync gets.
   */
  private val pace = PaceLimit(burst = STEP_BURST, perSecond = STEPS_PER_SECOND)

  /** One step. The client sends the tile it left and the direction, the server derives the rest. */
  fun onMovement(event: PacketEvent<MovementPacket>) {
    val ctx = event.session
    val state = ctx.attributes[PLAYER_STATE] ?: return
    val charId = state.characterId ?: return
    val msg = event.packet
    log.debug { "Movement: char=$charId from (${msg.x}, ${msg.y}) dir=${msg.direction}" }

    val stored = characterStore.getCharacter(charId) ?: return
    val currentMap =
        mapManager.getMap(
            stored.info.positionRegionId,
            stored.info.positionBankId,
            stored.info.positionMapId,
        ) ?: return
    val fromX = stored.info.positionX.toInt()
    val fromY = stored.info.positionY.toInt()
    val atServerTile = msg.x == fromX && msg.y == fromY

    // A step the game could not have taken this soon: more than one in a console frame, which is
    // more often than the engine can commit an action. Refused rather than delayed, and counted.
    if (!pace.allow(charId)) {
      violations.record(
          charId,
          ViolationLog.Kind.IMPOSSIBLE_PACE,
          "is taking tiles faster than the engine can commit them; the step was dropped")
      correct(
          Reason.PACE,
          ctx,
          charId,
          Seat(currentMap, fromX, fromY, state.facingDirection),
          agrees = atServerTile,
      )
      return
    }

    when {
      // Drop every step until the client asks for its player, else one left over from the old map
      // can fire a second warp.
      state.justWarped -> return
      // A script owns the player, like the decomp's lockall.
      state.inDialog -> {
        correct(
            Reason.DIALOG,
            ctx,
            charId,
            Seat(currentMap, fromX, fromY, state.facingDirection),
            agrees = atServerTile,
        )
        return
      }
      !atServerTile -> {
        correct(
            Reason.DESYNC,
            ctx,
            charId,
            Seat(currentMap, fromX, fromY, msg.direction),
            "the client stepped from (${msg.x}, ${msg.y})",
        )
        return
      }
    }

    // Only once the step is accepted, so a locked player keeps the facing its script left.
    state.facingDirection = msg.direction

    // How far the step went. A walk is one tile, a ledge two, a Distortion World gap three, and a
    // ramp throws a rider one or three depending on a gear only the client has.
    val (toX, toY) = MapEventLayout.stepLanding(currentMap, fromX, fromY, msg.direction, msg.tiles)

    // Stairs and arrow warps fire from the tile the player stands on.
    val standingBehavior = currentMap.tileAt(fromX, fromY)?.behavior
    if (standingBehavior?.warpsWhenWalking == msg.direction) {
      val onTileWarp = MapEventLayout.warpAt(currentMap, stored.storyFlags, fromX, fromY)
      if (onTileWarp != null) {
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
        correct(
            Reason.EDGE,
            ctx,
            charId,
            Seat(currentMap, fromX, fromY, msg.direction),
            "no connection carries a step to ($toX, $toY)",
            agrees = true,
        )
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
      // The entry used to be clamped to the target's bounds, and a clamped
      // coordinate is a tile the connection never named — it has put players
      // under the map. A crossing the data does not cover, or one that lands
      // inside collision, is a wall instead: the player bumps the edge and
      // stays somewhere they can move.
      if (entryX !in 0 until targetMap.width ||
          entryY !in 0 until targetMap.height ||
          !isWalkable(targetMap, entryX, entryY, state, msg.direction)) {
        correct(
            Reason.EDGE,
            ctx,
            charId,
            Seat(currentMap, fromX, fromY, msg.direction),
            "($entryX, $entryY) on the far map is not somewhere to land",
            agrees = true,
        )
        return
      }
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
      warpService.executeWarp(ctx, charId, warp)
      return
    }

    if (fieldMoveService.tryPushBoulder(ctx, state, currentMap, toX, toY, msg.direction)) {
      correct(
          Reason.BOULDER,
          ctx,
          charId,
          Seat(currentMap, fromX, fromY, msg.direction),
          agrees = true,
      )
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
      correct(
          Reason.WALL,
          ctx,
          charId,
          Seat(currentMap, fromX, fromY, msg.direction),
          "($toX, $toY) is not a tile this server can be stood on",
          agrees = true,
      )
      return
    }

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
   * Why a step was put back, for anyone reading a live server's log.
   *
   * Every one of these used to be a `log.debug`, which a live server does not print, so a player
   * saying "it keeps clamping me" could not be answered: six different refusals all look the same
   * from the outside and only the pace one left a trace. None of them is ordinary play either. The
   * client reports a step the engine has already committed ([WALL] and [EDGE] therefore mean the
   * two halves disagree about the map, not that somebody walked into a wall), and the rest are a
   * script holding the player, a tile the server does not have them on, or a rock.
   */
  private enum class Reason {
    PACE,
    DIALOG,
    DESYNC,
    EDGE,
    BOULDER,
    WALL,
  }

  /** Where a correction puts the client back, which is always the position the server holds. */
  private data class Seat(val map: MapDef, val x: Int, val y: Int, val direction: Direction)

  /**
   * Refuse a step, and answer it the way the game client answers one of its own.
   *
   * Five of the six refusals fire while the client is standing exactly where this server has it:
   * only [Reason.DESYNC] is about a disagreement over the tile. For those five a position packet
   * says nothing the far end does not already know, and for a year it was the thing that said it: a
   * teleport that cancelled whatever action the avatar was in, once per refused step.
   *
   * The game client refuses its own steps the same way and does not send a position for one either:
   * `bI` answers a blocked step with the face-turn packet and nothing else. [agrees] is that case,
   * and the client's own controller treats a position equal to the one it holds as a no-op anyway
   * (`FL1.lf` skips its whole move block), so this is the same answer in one packet instead of a
   * round trip through a teleport. A real disagreement still gets the position.
   *
   * Every refusal is said out loud with its reason either way: six of them look identical from the
   * outside, and a live server could not answer "it keeps clamping me" while they were all debug.
   */
  private fun correct(
      reason: Reason,
      ctx: SessionContext,
      charId: Long,
      seat: Seat,
      detail: String? = null,
      agrees: Boolean = false,
  ) {
    log.info {
      "$reason: char=$charId ${if (agrees) "kept on" else "put back on"} (${seat.x}, ${seat.y})" +
          " facing ${seat.direction}" +
          if (detail == null) "" else "; $detail"
    }
    if (agrees) {
      ctx.send(EntityFaceTurnPacket(entityId = charId, facing = seat.direction.ordinal.toByte()))
      return
    }
    sendPositionReset(ctx, charId, seat.map, seat.x, seat.y, seat.direction)
  }

  /** Snap the client back to the position the server considers authoritative. */
  private fun sendPositionReset(
      ctx: SessionContext,
      charId: Long,
      map: MapDef,
      x: Int,
      y: Int,
      direction: Direction,
  ) {
    ctx.send(movePacket(charId, map, x, y, direction))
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

  /** Turning in place. Only observers need it, the client has already turned itself. */
  fun onFaceDirection(event: PacketEvent<FaceDirectionPacket>) {
    val ctx = event.session
    val state = ctx.attributes[PLAYER_STATE] ?: return
    val charId = state.characterId ?: return
    if (state.inDialog) {
      // The client already turned itself, so put it back. A face turn is only ever sent about
      // other entities, so the correction rides on the same packet a blocked step uses.
      val stored = characterStore.getCharacter(charId) ?: return
      val map =
          mapManager.getMap(
              stored.info.positionRegionId,
              stored.info.positionBankId,
              stored.info.positionMapId,
          ) ?: return
      correct(
          Reason.DIALOG,
          ctx,
          charId,
          Seat(
              map,
              stored.info.positionX.toInt(),
              stored.info.positionY.toInt(),
              state.facingDirection,
          ),
          "a face turn arrived while a script held the player",
          agrees = true,
      )
      return
    }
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

  internal companion object {
    /**
     * Steps a second nothing honest can beat.
     *
     * The engine commits at most one movement action a console frame, and a step is reported when
     * it commits one, so sixty is the rate a client running flat out on a paced host reports at if
     * every single frame took a whole tile. The fastest the game actually moves anyone is half of
     * that (the bike's top gear, a fast ice slide, the Cycling Road's forced descent), so this
     * leaves the fastest honest ride the whole of its own speed again in headroom.
     */
    const val STEPS_PER_SECOND = 60.0

    /** Two seconds of [STEPS_PER_SECOND], for a connection that goes quiet and then catches up. */
    const val STEP_BURST = 120.0
  }
}
