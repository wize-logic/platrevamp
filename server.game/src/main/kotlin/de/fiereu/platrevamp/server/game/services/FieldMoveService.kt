package de.fiereu.platrevamp.server.game.services

import de.fiereu.network.SessionContext
import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.common.enums.PokemonContainer
import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.common.enums.TileBehavior
import de.fiereu.platrevamp.maps.MapDef
import de.fiereu.platrevamp.maps.MapManager
import de.fiereu.platrevamp.maps.NpcDef
import de.fiereu.platrevamp.maps.generated.sinnoh.SpawnLocations
import de.fiereu.platrevamp.net.game.packets.EntityTransportationPacket
import de.fiereu.platrevamp.net.game.packets.StoryFlagUpdatePacket
import de.fiereu.platrevamp.net.game.packets.TRANSPORTATION_SURFING
import de.fiereu.platrevamp.server.game.script.Badge
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.session.PlayerState
import de.fiereu.platrevamp.server.game.storage.CharacterStore
import de.fiereu.platrevamp.server.game.storage.StoredCharacter
import io.github.oshai.kotlinlogging.KotlinLogging
import javax.inject.Inject
import javax.inject.Singleton

private val log = KotlinLogging.logger {}

/**
 * The HM walls that are not a one-shot removal.
 *
 * Cut and Rock Smash clear an obstacle object and live in the field-move scripts alone. Surf,
 * Waterfall and Rock Climb move the avatar; Strength leaves a boulder on the map and makes it
 * pushable; Fly crosses the region in one step, which is the only one of them the server cannot
 * watch happen and has to judge after the fact ([flyLanding]). The server owns the tile, the party
 * and the badge, so it decides and then *tells* the client. Surf rides as
 * [EntityTransportationPacket]. Strength is the decomp's `FLAG_STRENGTH_ACTIVE` — a visit-scoped
 * flag, not a 0x28 bit (retail has none) — sent as a live [StoryFlagUpdatePacket] and cleared on a
 * map change.
 */
@Singleton
class FieldMoveService
@Inject
constructor(
    private val mapManager: MapManager,
    private val characterStore: CharacterStore,
    private val presenceService: PresenceService,
    private val scriptMovement: ScriptMovementService,
) {

  /**
   * Mount or dismount, telling the player and everyone watching them. Both need it: the packet
   * carries an entity id, and the client that receives it about itself is the one that changes its
   * own avatar (`tS1.D40` branches on whether the id is the session's own).
   */
  fun setSurfing(session: SessionContext, state: PlayerState, surfing: Boolean) {
    if (state.isSurfing == surfing) return
    val charId = state.characterId ?: return
    val transportation =
        if (surfing) TRANSPORTATION_SURFING
        else (state.transportation.toInt() and TRANSPORTATION_SURFING.toInt().inv()).toByte()
    state.transportation = transportation
    val packet = EntityTransportationPacket(entityId = charId, transportation = transportation)
    session.send(packet)
    presenceService.broadcastToObservers(session, packet)
    log.debug { "Character $charId transportation is now $transportation" }
  }

  /**
   * What the player is riding where they are standing, which is whatever the tile under them says.
   *
   * This runs on every `RequestPlayer`, which is the arrival of a session *and* of every map
   * transition after it, so a warp that lands the player indoors takes the mount off them and one
   * that lands them on water puts it back — and the spawn that follows carries the answer, so no
   * separate message is needed for either.
   *
   * Nothing stores a mount: a character logs back in where they logged out, and if that was the
   * middle of a lake they are surfing again. Deriving it rather than storing it is also what the
   * retail client does with a peer (`NV0` sets the bit the moment an entity stands on water and
   * clears it when it does not), so both ends answer this question the same way from the same data.
   */
  fun restoreFromTile(state: PlayerState) {
    state.transportation =
        if (standingOnWater(state)) TRANSPORTATION_SURFING
        else (state.transportation.toInt() and TRANSPORTATION_SURFING.toInt().inv()).toByte()
  }

  /**
   * The same derivation as [restoreFromTile], for a client that walked itself onto or off the water
   * and said so.
   *
   * A field move runs on the client now: the engine dispatches its own Surf script, mounts its own
   * avatar and rides it out onto the lake, and the only thing the server hears is the tile the
   * scene finished on. Without this the mount was the one part of that nobody owned — the server
   * kept a dry player and said so on the wire, and the client, which seats its avatar from what the
   * server says it is riding, put that avatar back on foot in the middle of the water.
   *
   * The tile is still the whole answer and it is still the server's, so this decides rather than
   * believes: a scene that reports a shore dismounts, one that reports water mounts, and a report
   * of anywhere else is refused before it ever reaches here.
   */
  fun syncMountToTile(session: SessionContext, state: PlayerState) =
      setSurfing(session, state, standingOnWater(state))

  /** Whether the tile under the player is water, which is the whole of the mount question. */
  private fun standingOnWater(state: PlayerState): Boolean =
      currentMap(state)?.tileAt(state.x.toInt(), state.y.toInt())?.behavior?.isWater == true

  /**
   * The decomp's `DoStrengthFunc FIELD_MOVE_FUNC_SET_ACTIVE`. Strength is visit-scoped: a map
   * change forgets it, and nothing stores it. The client is told so the engine will slide a boulder
   * the pad walks into; the server is still the end that moves one.
   */
  fun activateStrength(session: SessionContext, state: PlayerState) =
      setStrength(session, state, true)

  /**
   * Forget Strength and this visit's boulder positions. The decomp clears `FLAG_STRENGTH_ACTIVE` on
   * every map change (`field_map_change_flags.c`) and reloads objects from the map, so a push never
   * survives a door.
   */
  fun onMapChange(session: SessionContext, state: PlayerState) {
    if (state.strengthActive) setStrength(session, state, false)
    state.boulderTiles.clear()
  }

  /** The Strength boulder standing on [x], [y] for this visit, or null. */
  fun boulderAt(state: PlayerState, map: MapDef, x: Int, y: Int): NpcDef? =
      map.npcs.firstOrNull {
        it.script == STRENGTH_BOULDER_SCRIPT && boulderPos(state, it) == x to y
      }

  /**
   * Slide the boulder on [toX], [toY] one tile along [into] if the player can move one and that
   * tile can hold it. The player stays put: the decomp's push is walk-on-spot, not a step onto the
   * rock. Returns true when the boulder moved.
   */
  fun tryPushBoulder(
      session: SessionContext,
      state: PlayerState,
      map: MapDef,
      toX: Int,
      toY: Int,
      into: Direction,
  ): Boolean {
    val boulder = boulderAt(state, map, toX, toY) ?: return false
    if (!state.strengthActive && !canUseStrength(state)) return false
    val destX = toX + into.dx
    val destY = toY + into.dy
    if (!boulderCanLand(state, map, destX, destY)) return false
    state.boulderTiles[boulder.entityIdx] = destX to destY
    scriptMovement.repositionNpc(session, state, boulder.entityIdx, destX, destY)
    log.debug { "Strength pushed boulder ${boulder.entityIdx} to ($destX, $destY)" }
    return true
  }

  /**
   * Whether this player could turn Strength on where they stand, which is the two facts
   * `FieldMoves_CheckStrength` reads: the Mine Badge, and a party member that knows the move.
   *
   * The engine asks the same question of the same data — the server seats both the badges and the
   * party into the save it reads — and then keeps the answer in its own `FLAG_STRENGTH_ACTIVE`,
   * which is a visit-scoped flag no packet carries up. So the server cannot wait to be told the
   * move went on; it re-derives it from what it already owns, and a boulder slides here for exactly
   * the player the engine would have slid one for. Being asked once per visit is the client's half
   * of the rule and stays there: nothing pushes without the engine's own script running first.
   */
  private fun canUseStrength(state: PlayerState): Boolean {
    val charId = state.characterId ?: return false
    val stored = characterStore.getCharacter(charId) ?: return false
    val region = Region.byWireValue(stored.info.positionRegionId)?.name?.lowercase() ?: return false
    if (Badge.MINE.keyIn(region) !in stored.storyFlags) return false
    return stored.pokemon.any {
      it.container == PokemonContainer.PARTY && it.moves.any { move -> move.id == MOVE_STRENGTH }
    }
  }

  /**
   * The spawn row a reported landing is Fly's, or null when the landing is not one at all.
   *
   * Fly is the one scene that crosses the world with no warp tile behind it, so the graph
   * [de.fiereu.platrevamp.server.game.world.WarpNeighbours] reads cannot say anything about it and
   * the landing arrives looking exactly like the teleport the audit's `IMPOSSIBLE_POSITION` check
   * exists to refuse. What bounds it instead is that a Fly can only ever end in one of twenty
   * places: the cartridge's own spawn table is the destination list, `Location_InitFly` copies the
   * row's tile out of it verbatim, and the engine faces the player south on arrival. So a landing
   * is Fly's only if it is a row, tile for tile.
   *
   * [header] is the engine's map header id, which is what the client reports and what the table
   * holds; the wire's bank and map are its two halves.
   */
  fun flyLanding(header: Int, x: Int, z: Int): Int? =
      SpawnLocations.FLY.indexOfFirst { it.mapHeaderId == header && it.x == x && it.z == z }
          .takeIf { it >= 0 }
          ?.plus(1)

  /**
   * Whether [stored] could have flown from where it was standing to the spawn row [flyId], which is
   * the four things `FieldMoves_CheckFly` and the town map read between them.
   *
   * The Cobble Badge and a party member that knows the move are the engine's own gate on offering
   * Fly at all, and both are the server's already. The map the player was on is the third: a Fly
   * out of a cave, a gym or the Distortion World is not one the cartridge would have allowed, and
   * without this the move would be an escape rope from anywhere to anywhere.
   *
   * The fourth is the one that reads like save state the server does not hold, and it is not. A
   * destination is offered only once the player has stood in that town —
   * `TryUnlockFlyLocationByMap` sets the row's own `FLAG_FIRST_ARRIVAL_*` on entry and
   * `CheckFlyLocationUnlocked` reads it back — and that flag lives in the engine's `VarsFlags`,
   * which the client diffs and reports whole (`platrevamp_script.c`) and this server seats back on
   * the next join. So the visited set is already here, under [VmStoryKeys], written by the same map
   * entry the cartridge writes it on. Measured 2026-09-07: characters that had walked into
   * Twinleaf, Sandgem, Jubilife and Canalave held exactly those rows and no others.
   */
  fun canFlyTo(stored: StoredCharacter, from: MapDef?, flyId: Int): Boolean {
    val row = SpawnLocations.flyLocation(flyId) ?: return false
    val region = Region.byWireValue(stored.info.positionRegionId)?.name?.lowercase() ?: return false
    if (Badge.COBBLE.keyIn(region) !in stored.storyFlags) return false
    if (from?.flyAllowed != true) return false
    if (VmStoryKeys.flag(stored.info.positionRegionId, row.firstArrivalFlagId) !in
        stored.storyFlags) {
      return false
    }
    return stored.pokemon.any {
      it.container == PokemonContainer.PARTY && it.moves.any { move -> move.id == MOVE_FLY }
    }
  }

  private fun setStrength(session: SessionContext, state: PlayerState, active: Boolean) {
    if (state.strengthActive == active) return
    state.strengthActive = active
    session.send(StoryFlagUpdatePacket(SINNOH_REGION, FLAG_STRENGTH_ACTIVE, active))
  }

  private fun boulderPos(state: PlayerState, npc: NpcDef): Pair<Int, Int> =
      state.boulderTiles[npc.entityIdx] ?: (npc.x to npc.y)

  private fun boulderCanLand(state: PlayerState, map: MapDef, x: Int, y: Int): Boolean {
    if (x !in 0 until map.width || y !in 0 until map.height) return false
    val tile = map.tileAt(x, y) ?: return true
    if (tile.blocksMovement()) return false
    return when (tile.behavior) {
      TileBehavior.SURFABLE_WATER,
      TileBehavior.WATERFALL -> false
      else -> boulderAt(state, map, x, y) == null
    }
  }

  /** The decomp's `UseSurf`: the player mounts and rides onto the water tile they are facing. */
  suspend fun useSurf(session: SessionContext, state: PlayerState) {
    setSurfing(session, state, true)
    scriptMovement.moveSelf(session, state, listOf(walk(state.facingDirection)))
  }

  /**
   * The decomp's `UseWaterfall`: the player climbs the run of waterfall tiles ahead and lands on
   * the water above it. Riding one *down* needs no move and no script — walking into the falls from
   * the top does it, which is why [MovementService] lets a surfing player step onto a waterfall
   * going down and refuses every other way onto one.
   */
  suspend fun useWaterfall(session: SessionContext, state: PlayerState) =
      ride(session, state, TileBehavior.WATERFALL)

  /** The decomp's `UseRockClimb`: the player scales the wall ahead and steps off past the top. */
  suspend fun useRockClimb(session: SessionContext, state: PlayerState) =
      ride(session, state, TileBehavior.ROCK_CLIMB_NORTH_SOUTH, TileBehavior.ROCK_CLIMB_EAST_WEST)

  /**
   * Walk the whole run of [over] tiles ahead of the player and one more onto what follows it.
   *
   * A field-move wall is a run rather than a tile — Sinnoh's waterfalls are three tiles of falling
   * water and a rock face is as tall as the cliff — and the ride ends on the first tile that is
   * neither, which is the ground or the water on the far side. Nothing moves when that tile is off
   * the map or is a wall, so a ride can never leave the player somewhere they could not stand.
   */
  private suspend fun ride(
      session: SessionContext,
      state: PlayerState,
      vararg over: TileBehavior,
  ) {
    val map = currentMap(state) ?: return
    val facing = state.facingDirection
    var tiles = 0
    var x = state.x.toInt()
    var y = state.y.toInt()
    while (true) {
      x += facing.dx
      y += facing.dy
      tiles++
      val behavior = map.tileAt(x, y)?.behavior ?: return
      if (behavior !in over) break
      // A run this long is not a wall, it is a misread; stop rather than walk the player away.
      if (tiles > MAX_RIDE_TILES) return
    }
    if (x !in 0 until map.width || y !in 0 until map.height) return
    if (map.tileAt(x, y)?.blocksMovement() == true) return
    scriptMovement.moveSelf(session, state, List(tiles) { walk(facing) })
  }

  private fun currentMap(state: PlayerState): MapDef? {
    val charId = state.characterId ?: return null
    val info = characterStore.getCharacter(charId)?.info ?: return null
    return mapManager.getMap(info.positionRegionId, info.positionBankId, info.positionMapId)
  }

  private fun walk(direction: Direction): MovementStep =
      when (direction) {
        Direction.UP -> MovementStep.WALK_UP
        Direction.DOWN -> MovementStep.WALK_DOWN
        Direction.LEFT -> MovementStep.WALK_LEFT
        Direction.RIGHT -> MovementStep.WALK_RIGHT
        // A dive is not a step this server takes; nothing reaches here.
        else -> MovementStep.WALK_DOWN
      }

  private companion object {
    /** The tallest rock face in Sinnoh is well under this; the cap is only a runaway guard. */
    const val MAX_RIDE_TILES = 32
    /** Shared field-move script id for a Strength boulder (`SCRIPT_ID(FIELD_MOVES, 2)`). */
    const val STRENGTH_BOULDER_SCRIPT = "10002"
    /** Sinnoh's region id on the wire. */
    const val SINNOH_REGION: Byte = 3
    /** `MOVE_STRENGTH`, the move `FieldMoves_CheckStrength` looks for in the party. */
    const val MOVE_STRENGTH: Short = 70
    /** `MOVE_FLY`, the move `FieldMoves_CheckFly` looks for in the party. */
    const val MOVE_FLY: Short = 19
    /**
     * The decomp's `FLAG_STRENGTH_ACTIVE`. Sent live on 0x2A so the fused client can set the engine
     * sysflag; not a persisted story flag.
     */
    const val FLAG_STRENGTH_ACTIVE = 2402
  }
}

/** Reads as the same question everywhere: the surfing bit of the byte the wire carries. */
val PlayerState.isSurfing: Boolean
  get() = (transportation.toInt() and TRANSPORTATION_SURFING.toInt()) != 0
