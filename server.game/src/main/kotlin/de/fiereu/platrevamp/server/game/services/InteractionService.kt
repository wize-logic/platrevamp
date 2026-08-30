package de.fiereu.platrevamp.server.game.services

import de.fiereu.network.PacketEvent
import de.fiereu.network.SessionContext
import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.common.enums.TileBehavior
import de.fiereu.platrevamp.maps.MapManager
import de.fiereu.platrevamp.net.game.packets.EntityInteractPacket
import de.fiereu.platrevamp.net.game.packets.TileInteractPacket
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptRegistry
import de.fiereu.platrevamp.server.game.script.ScriptRunner
import de.fiereu.platrevamp.server.game.session.PLAYER_STATE
import de.fiereu.platrevamp.server.game.session.PlayerState
import de.fiereu.platrevamp.server.game.storage.CharacterStore
import de.fiereu.platrevamp.server.game.storage.StoredCharacter
import io.github.oshai.kotlinlogging.KotlinLogging
import javax.inject.Inject
import javax.inject.Singleton

private val log = KotlinLogging.logger {}

@Singleton
class InteractionService
@Inject
constructor(
    private val npcService: NpcService,
    private val mapManager: MapManager,
    private val characterStore: CharacterStore,
    private val scriptRegistry: ScriptRegistry,
    private val scriptRunner: ScriptRunner,
    private val trainerSight: TrainerSightService,
    private val violations: ViolationLog,
) {

  /** The player pressed the action button on a specific entity, that is an npc. */
  fun onEntityInteract(event: PacketEvent<EntityInteractPacket>) {
    val session = event.session
    val state = session.attributes[PLAYER_STATE] ?: return
    if (state.inDialog) return
    val stored = currentCharacter(state) ?: return
    val npcEntityId = event.packet.entityId

    val currentMap =
        mapManager.getMap(
            stored.info.positionRegionId,
            stored.info.positionBankId,
            stored.info.positionMapId,
        ) ?: return
    val regionId = stored.info.positionRegionId.toInt()
    val bankId = stored.info.positionBankId.toInt()
    val mapId = stored.info.positionMapId.toInt()

    for (npc in currentMap.npcs) {
      if (npcService.getNpcEntityId(regionId, bankId, mapId, npc.entityIdx) == npcEntityId) {
        // Its sibling [onTileInteract] never has to ask this, because it works out who is in front
        // of the player from a position and a facing this server already holds. This one is handed
        // a name instead, and it took any name on the map: the ids are not secret, the server
        // hands them out in the open, so one legitimate walk up to a clerk was enough to reopen
        // that mart, or run any other person's script, from across the map for the rest of the
        // session.
        //
        // The reach is the data's own. A person stands on their tile and wanders inside the box
        // their movement range names, so anywhere in that box, plus the one tile you talk across,
        // is every place this conversation could honestly start from.
        val reachX = 1 + npc.movementRangeX
        val reachY = 1 + npc.movementRangeY
        val playerX = stored.info.positionX.toInt()
        val playerY = stored.info.positionY.toInt()
        if (kotlin.math.abs(playerX - npc.x) > reachX ||
            kotlin.math.abs(playerY - npc.y) > reachY) {
          violations.record(
              state.characterId,
              ViolationLog.Kind.OUT_OF_REACH,
              "presses A on entity $npcEntityId at (${npc.x}, ${npc.y}) from" +
                  " ($playerX, $playerY), too far to talk across")
          return
        }
        val script = scriptRegistry.forMap(regionId, bankId, mapId, npc.script)
        if (script != null) {
          runScript(session, state, script, npcEntityId)
        } else {
          log.info { "NPC entityIdx=${npc.entityIdx} script=${npc.script} has no wired dialog" }
        }
        return
      }
    }
    log.info { "Entity interaction for entity $npcEntityId not found on current map" }
  }

  /**
   * The player pressed the action button on the tile they face: a person, a sign, or a piece of
   * furniture.
   *
   * **This is where talking to a person happens, and until now it could not.** The A-press patch
   * sends `TileInteract` for every press without waiting for the engine to work out whether a
   * `MapObject` or a bg event is in front of the player, and this handler only ever searched
   * `bgEvents` — so signs worked and people never had, in every region, which is why the 3,714 npc
   * scripts ported for Hoenn and Kanto had never been reachable from a window either.
   *
   * The other way to answer it was to resolve the faced object in the engine and send
   * `EntityInteract` with its id. **That cannot be wired today**: the packet carries a server
   * entity id and the engine knows only a map's own object index, because this client has no
   * handler for an npc spawn at all (SETTLED §87). It is also the worse place for the question. The
   * tile in front of the player is derived here from a position and a facing the server already
   * owns, and which of a map's people are hidden is story state only the server holds, so both
   * halves of "who is in front of you" already live on this side. `EntityInteract` stays registered
   * and uncalled, which is what retail's opcode split looks like from here.
   *
   * A person answers before a sign does, the way `sub_0203CA40` runs before
   * `FieldEvent_GetInteractedBgEventScript`, and an npc with nothing to say ends the press rather
   * than falling through — the ten tiles in Sinnoh that carry both an object and a bg event all
   * have a real object script, so nothing is shadowed by that order.
   */
  fun onTileInteract(event: PacketEvent<TileInteractPacket>) {
    val session = event.session
    val state = session.attributes[PLAYER_STATE] ?: return
    if (state.inDialog) return
    val stored = currentCharacter(state) ?: return

    val currentMap =
        mapManager.getMap(
            stored.info.positionRegionId,
            stored.info.positionBankId,
            stored.info.positionMapId,
        ) ?: return

    val facingX =
        when (state.facingDirection) {
          Direction.RIGHT -> stored.info.positionX.toInt() + 1
          Direction.LEFT -> stored.info.positionX.toInt() - 1
          else -> stored.info.positionX.toInt()
        }
    val facingY =
        when (state.facingDirection) {
          Direction.UP -> stored.info.positionY.toInt() - 1
          Direction.DOWN -> stored.info.positionY.toInt() + 1
          else -> stored.info.positionY.toInt()
        }
    val regionId = stored.info.positionRegionId.toInt()
    val bankId = stored.info.positionBankId.toInt()
    val mapId = stored.info.positionMapId.toInt()

    val npc = npcService.visibleNpcAt(session, regionId, bankId, mapId, facingX, facingY)
    if (npc != null) {
      // A trainer the table owns has no script to look up: its object carries the trainer id in the
      // place a script id would go, so the fight is the table's and talking to it starts the fight.
      if (npc.trainerId != 0 && trainerSight.challengeOnInteract(session, state, npc)) return
      val script = scriptRegistry.forMap(regionId, bankId, mapId, npc.script)
      if (script == null) {
        log.info {
          "NO SCRIPT: npc ${npc.entityIdx} on $regionId:$bankId:$mapId faces the player and its " +
              "script ${npc.script} is not ported"
        }
        return
      }
      runScript(
          session, state, script, npcService.entityIdFor(regionId, bankId, mapId, npc.entityIdx))
      return
    }

    val bgEvent =
        MapEventLayout.bgEvents(currentMap, stored.storyFlags).find {
          it.x == facingX && it.y == facingY && facingDirOk(it.facingDir, state.facingDirection)
        }
    if (bgEvent != null) {
      val script = scriptRegistry.forMap(regionId, bankId, mapId, bgEvent.script)
      if (script != null) {
        runScript(session, state, script, entityId = -1)
      } else {
        log.info { "Bg event at ($facingX, $facingY) script=${bgEvent.script} has no wired dialog" }
      }
      return
    }

    val fieldMove =
        fieldMoveScriptId(
            currentMap.tileAt(facingX, facingY)?.behavior, state.facingDirection, state.isSurfing)
    if (fieldMove != null) {
      val script = scriptRegistry.forMap(regionId, bankId, mapId, fieldMove)
      if (script != null) {
        runScript(session, state, script, entityId = -1)
        return
      }
      log.info {
        "Field-move tile at ($facingX, $facingY) wants script $fieldMove, which is unwired"
      }
      return
    }

    log.debug { "Tile interaction at ($facingX, $facingY) has no bg event" }
  }

  /**
   * The shared field-move script an HM tile asks for, or null when the tile is only scenery.
   *
   * This is `Field_TileBehaviorToScript`, in its own order and with its own answers: the falls are
   * asked about before anything else, a rock wall only answers the two facings its own behaviour is
   * climbed from, and water is not asked at all by someone already on it. Its badge-and-party gate
   * for Surf is the one thing that moved — into the script, where the refusal is the same silence
   * (`FieldMoves_Water`), because the party and the badge are read there anyway.
   */
  private fun fieldMoveScriptId(
      behavior: TileBehavior?,
      facing: Direction,
      surfing: Boolean,
  ): String? =
      when {
        behavior == null -> null
        behavior == TileBehavior.WATERFALL -> FIELD_MOVE_WATERFALL
        behavior.rockClimbAllows(facing) -> FIELD_MOVE_ROCK_CLIMB
        behavior == TileBehavior.SURFABLE_WATER && !surfing -> FIELD_MOVE_SURF
        else -> null
      }

  private fun currentCharacter(state: PlayerState): StoredCharacter? {
    val charId = state.characterId ?: return null
    return characterStore.getCharacter(charId)
  }

  private fun facingDirOk(eventDir: String, facing: Direction): Boolean =
      eventDir == "BG_EVENT_PLAYER_FACING_ANY" ||
          eventDir == "BG_EVENT_DIR_ALL" ||
          ((eventDir == "BG_EVENT_PLAYER_FACING_NORTH" || eventDir == "BG_EVENT_DIR_NORTH") &&
              facing == Direction.UP) ||
          ((eventDir == "BG_EVENT_PLAYER_FACING_SOUTH" || eventDir == "BG_EVENT_DIR_SOUTH") &&
              facing == Direction.DOWN) ||
          ((eventDir == "BG_EVENT_PLAYER_FACING_WEST" || eventDir == "BG_EVENT_DIR_WEST") &&
              facing == Direction.LEFT) ||
          ((eventDir == "BG_EVENT_PLAYER_FACING_EAST" || eventDir == "BG_EVENT_DIR_EAST") &&
              facing == Direction.RIGHT)

  private fun runScript(
      session: SessionContext,
      state: PlayerState,
      script: Script,
      entityId: Long,
  ) = scriptRunner.run(session, state, script, entityId)

  private companion object {
    // The FIELD_MOVES chunk's own entry order, the ids Field_TileBehaviorToScript returns.
    const val FIELD_MOVE_ROCK_CLIMB = "10003"
    const val FIELD_MOVE_SURF = "10004"
    const val FIELD_MOVE_WATERFALL = "10006"
  }
}
