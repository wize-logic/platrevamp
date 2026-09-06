package de.fiereu.platrevamp.server.game.services

import de.fiereu.network.PacketEvent
import de.fiereu.network.SessionContext
import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.common.enums.TileBehavior
import de.fiereu.platrevamp.items.ItemRegistry
import de.fiereu.platrevamp.maps.MapManager
import de.fiereu.platrevamp.maps.NpcDef
import de.fiereu.platrevamp.maps.generated.ported.PortedMarts
import de.fiereu.platrevamp.net.game.packets.EntityInteractPacket
import de.fiereu.platrevamp.net.game.packets.TileInteractPacket
import de.fiereu.platrevamp.server.game.script.Badge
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

// The ordinary mart's tier for a badge count, which both cartridges spell as the same switch:
// none buys tier 1, one or two buy 2, three or four buy 3, five or six buy 4, seven buys 5, and
// the eighth buys the whole table.
private val COMMON_MART_TIER_BY_BADGES = listOf(1, 2, 2, 3, 3, 4, 4, 5, 6)

// An item's wire id is its engine index in the region-5 block (mmo/include/idmap.h).
private const val ITEM_WIRE_BLOCK = 5000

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
    private val shopService: ShopService,
    private val items: ItemRegistry,
    private val staticEncounters: StaticEncounterService,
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

    // A counter between the player and the person: the engine's own lookup steps one tile past
    // a TABLE tile before asking who stands there (`TileBehavior_IsTable`), which is how every
    // clerk in both cartridges is spoken to. Looking only one tile ahead found nobody behind any
    // ported counter, so the press the client sent for the shelf opened nothing (2026-09-02).
    var npcX = facingX
    var npcY = facingY
    if (currentMap.tileAt(facingX, facingY)?.behavior == TileBehavior.COUNTER) {
      when (state.facingDirection) {
        Direction.RIGHT -> npcX += 1
        Direction.LEFT -> npcX -= 1
        Direction.UP -> npcY -= 1
        Direction.DOWN -> npcY += 1
        else -> {}
      }
    }

    val npc = npcService.visibleNpcAt(session, regionId, bankId, mapId, npcX, npcY)
    if (npc != null) {
      // A trainer the table owns has no script to look up: its object carries the trainer id in the
      // place a script id would go, so the fight is the table's and talking to it starts the fight.
      val map = mapManager.getMap(regionId, bankId, mapId)
      if (npc.trainerId != 0 &&
          map != null &&
          trainerSight.challengeOnInteract(session, state, npc, map))
          return
      // A clerk on a ported map has no script here either: the bag and the money are this
      // server's, so the shelf has to be, and the client sends the press across rather than
      // opening its own copy of the cartridge's list.
      if (npc.martShelf >= 0) {
        openPortedMart(
            session,
            state,
            stored,
            npc,
            npcService.entityIdFor(regionId, bankId, mapId, npc.entityIdx))
        return
      }
      // A person whose script stages a wild fight has no script here either: the fight is this
      // server's to deal, and the lead-up the client plays is the package's folded scene.
      if (npc.script.startsWith(StaticEncounterService.MARK)) {
        staticEncounters.challenge(session, state, npc, regionId, bankId, mapId)
        return
      }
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
      // A sign whose script stages a wild fight -- the orbs on the Spear Pillar, the Old Chateau's
      // television, the Hallowed Tower -- is dealt here for the same reason a person is.
      if (bgEvent.script.startsWith(StaticEncounterService.MARK)) {
        staticEncounters.challengeScenery(session, state, bgEvent.script, regionId, bankId, mapId)
        return
      }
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

    // A fight this map's own scripts stage that nobody on the map carries. Two of Sinnoh's are
    // like that: the Hall of Origin's Arceus runs off a coord event the player walks onto, and the
    // Distortion World's Giratina stands on a map with no event table at all. The client plays
    // either scene on its own engine and asks across at the battle command the only way it can, by
    // pressing the tile it faces -- so the press lands here having resolved to nobody, and the map
    // is what names the fight. It is safe to answer a press that found nothing with it because the
    // client only ever sends one deliberately: an ordinary A press on a map of this game's own is
    // the engine's own business and never crosses (platrevamp_on_field_interact).
    if (currentMap.staticSite.isNotEmpty() &&
        staticEncounters.challengeScenery(
            session, state, currentMap.staticSite, regionId, bankId, mapId)) {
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

  /**
   * The shelf a ported clerk sells, opened here.
   *
   * Shelf 0 is the ordinary mart, which in both cartridges is one table for every town widened by
   * how many badges the player has: the count buys a tier, and every row at or under it is stocked.
   * The tiers are the source's own switch, and this game's `ScrCmd_PokeMartCommon` has the same one
   * over its own copy of the same table. Anything else is one of the numbered shops, a plain list.
   *
   * An item id here is the source cartridge's, and the two numberings are the same one: this
   * client's engine indexes items exactly as the Gen 5 name table the catalogue is built from does
   * (mmo/tools/gen_idmap_items.py measured it), and the wire id is that index in the region-5
   * block.
   */
  private fun openPortedMart(
      session: SessionContext,
      state: PlayerState,
      stored: StoredCharacter,
      npc: NpcDef,
      npcEntityId: Long,
  ) {
    val region = Region.byWireValue(stored.info.positionRegionId)?.name?.lowercase()
    val badges =
        if (region == null) 0 else Badge.entries.count { it.keyIn(region) in stored.storyFlags }
    val ids =
        if (npc.martShelf == 0) {
          val tier =
              COMMON_MART_TIER_BY_BADGES.getOrElse(badges) { COMMON_MART_TIER_BY_BADGES.last() }
          PortedMarts.COMMON.filter { it.second <= tier }.map { it.first }
        } else {
          PortedMarts.SPECIALTIES.getOrNull(npc.martShelf - 1)
              ?: run {
                log.warn { "npc ${npc.entityIdx} sells shelf ${npc.martShelf}, which is not one" }
                return
              }
        }
    val shelf = ids.mapNotNull { items.get(ITEM_WIRE_BLOCK + it) }
    if (shelf.isEmpty()) {
      log.warn { "npc ${npc.entityIdx} sells ${ids.size} item(s) this build has none of" }
      return
    }
    log.info {
      "Mart: npc ${npc.entityIdx} on ${state.regionId}:${state.bankId}:${state.mapId} opens " +
          "shelf ${npc.martShelf} with ${shelf.size} line(s) at $badges badge(s)"
    }
    shopService.open(session, npcEntityId, shelf)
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
