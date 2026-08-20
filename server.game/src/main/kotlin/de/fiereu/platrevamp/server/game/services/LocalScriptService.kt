package de.fiereu.platrevamp.server.game.services

import de.fiereu.network.PacketEvent
import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.maps.MapManager
import de.fiereu.platrevamp.net.game.packets.ClientScriptOwnershipPacket
import de.fiereu.platrevamp.net.game.packets.ScriptStatePacket
import de.fiereu.platrevamp.net.game.packets.ScriptWarpArrivedPacket
import de.fiereu.platrevamp.server.game.session.CLIENT_RUNS_SCRIPTS
import de.fiereu.platrevamp.server.game.session.PLAYER_STATE
import de.fiereu.platrevamp.server.game.storage.CharacterStore
import io.github.oshai.kotlinlogging.KotlinLogging
import javax.inject.Inject
import javax.inject.Singleton

private val log = KotlinLogging.logger {}

/**
 * The record of a cutscene the client ran.
 *
 * The client's own engine holds the script VM and the 1,124 files of Sinnoh bytecode that drive it,
 * so a scene plays there and this server is told what it changed rather than deciding it. That is a
 * deliberate reversal of the arrangement `ScriptRunner` and the generated corpus were built for;
 * the reasoning, and what stays server-owned regardless, is in `mmo/DIVERGENCE.md`.
 *
 * Two things arrive here, and neither is a request:
 * - a **script-state report**, the flags and vars the VM wrote since the last one. It goes into the
 *   same per-character story store every other progression path uses, so what a client claims is
 *   recorded next to what a server-run script would have written.
 * - a **warp arrival**, saying the client has already changed map. The position and the map group
 *   move to match; no map is sent back, because the client is standing on it.
 *
 * **This trusts the client.** A modified one can claim any flag, any var and any destination. That
 * is the accepted cost of running scenes locally and it is the thing to close next: the same
 * bytecode this server's generator already reads can yield, per script id, the set of flags, vars
 * and destinations that script is permitted to touch, and an arriving claim can be held to it. The
 * key shape below is chosen so that check can be added without moving the store.
 */
@Singleton
class LocalScriptService
@Inject
constructor(
    private val storyService: StoryService,
    private val characterStore: CharacterStore,
    private val mapManager: MapManager,
    private val presenceService: PresenceService,
) {

  /**
   * The client saying whether it runs the game's field scripts itself. It arrives once, in front of
   * the request that would start this map's entry script, so exactly one of the two ever runs a
   * scene. A session that never sends it leaves the scripts to the server, which is what the
   * headless CLI needs.
   */
  fun onScriptOwnership(event: PacketEvent<ClientScriptOwnershipPacket>) {
    val runs = event.packet.clientRunsFieldScripts
    event.session.attributes[CLIENT_RUNS_SCRIPTS] = runs
    log.debug { "Session says its field scripts are ${if (runs) "its own" else "the server's"}" }
  }

  /** A report of what the client's VM wrote. Recorded, never answered. */
  fun onScriptState(event: PacketEvent<ScriptStatePacket>) {
    val state = event.session.attributes[PLAYER_STATE] ?: return
    val characterId = state.characterId ?: return
    val regionId = state.regionId.toByte()
    val msg = event.packet

    for (flag in msg.flags) {
      val key = VmStoryKeys.flag(regionId, flag.id.toInt() and 0xFFFF)
      if (flag.on) storyService.setFlag(characterId, key)
      else storyService.clearFlag(characterId, key)
    }
    for (v in msg.vars) {
      storyService.setVar(
          characterId,
          VmStoryKeys.variable(regionId, v.id.toInt() and 0xFFFF),
          v.value.toInt() and 0xFFFF)
    }
    if (msg.flags.isNotEmpty() || msg.vars.isNotEmpty()) {
      log.debug {
        "Character $characterId ran a local script: ${msg.flags.size} flag(s), ${msg.vars.size} var(s)"
      }
    }
  }

  /**
   * The client has already changed map. Move the record and the map group to where it says it is.
   *
   * The header the engine uses splits into the wire's bank/map pair; the region does not change,
   * because nothing local can cross one. An unknown destination is refused and logged rather than
   * written, since a position on a map this server cannot draw is one nobody can be seen on.
   */
  fun onScriptWarpArrived(event: PacketEvent<ScriptWarpArrivedPacket>) {
    val session = event.session
    val state = session.attributes[PLAYER_STATE] ?: return
    val characterId = state.characterId ?: return
    val stored = characterStore.getCharacter(characterId) ?: return
    val msg = event.packet

    val bank = ((msg.mapHeaderId shr 8) and 0xFF).toByte()
    val map = (msg.mapHeaderId and 0xFF).toByte()
    val regionId = stored.info.positionRegionId
    val target = mapManager.getMap(regionId, bank, map)
    if (target == null) {
      log.warn {
        "Character $characterId reports a local warp to header ${msg.mapHeaderId}" +
            " ($regionId:$bank:$map), which this server has no map for"
      }
      return
    }
    if (msg.x < 0 || msg.x >= target.width || msg.y < 0 || msg.y >= target.height) {
      log.warn {
        "Character $characterId reports a local warp to (${msg.x}, ${msg.y}) on" +
            " $regionId:$bank:$map, which is ${target.width}x${target.height}"
      }
      return
    }

    val facing = Direction.entries.getOrNull(msg.direction) ?: stored.info.positionFacing
    val samePlace =
        stored.info.positionBankId == bank &&
            stored.info.positionMapId == map &&
            stored.info.positionX == msg.x &&
            stored.info.positionY == msg.y
    if (samePlace) return

    log.debug {
      "Character $characterId walked itself to $regionId:$bank:$map (${msg.x}, ${msg.y})"
    }
    presenceService.leave(session)
    characterStore.updateCharacter(
        stored.info.copy(
            positionBankId = bank,
            positionMapId = map,
            positionX = msg.x,
            positionY = msg.y,
            positionFacing = facing,
        ))
    characterStore.flushCharacterAsync(characterId)
    state.bankId = bank.toInt()
    state.mapId = map.toInt()
    state.x = msg.x
    state.y = msg.y
    state.elevation = target.tileAt(msg.x.toInt(), msg.y.toInt())?.elevation ?: 0
    state.facingDirection = facing
    // The client already asked for the destination's players by loading it; entering the new map
    // group is what makes this player visible to them.
    presenceService.enter(session)
  }
}

/**
 * The key a local-VM flag or var is stored under: `region/vm/flag/N` and `region/vm/var/N`.
 *
 * The `region/...` shape is the one every other story key uses (SETTLED §86); `vm` is what keeps
 * the two id spaces apart. These numbers are the engine's own Platinum flag and var ids, and the
 * ported Kotlin corpus writes named GBA-derived keys into the same store — one namespace would let
 * an unrelated number collide with a named flag.
 *
 * Numbers rather than names, on purpose. The client is what gives them meaning now, so a name table
 * here would be a second place for the id space to drift from the engine header that defines it.
 */
internal object VmStoryKeys {
  fun prefix(regionId: Byte): String =
      (Region.byWireValue(regionId)?.name?.lowercase() ?: "") + "/vm/"

  fun flag(regionId: Byte, id: Int): String = "${prefix(regionId)}flag/$id"

  fun variable(regionId: Byte, id: Int): String = "${prefix(regionId)}var/$id"

  /** The numeric flag id in [key], or null if [key] is not one of ours for this region. */
  fun flagId(regionId: Byte, key: String): Int? = idUnder(key, "${prefix(regionId)}flag/")

  /** The numeric var id in [key], or null if [key] is not one of ours for this region. */
  fun varId(regionId: Byte, key: String): Int? = idUnder(key, "${prefix(regionId)}var/")

  private fun idUnder(key: String, prefix: String): Int? =
      if (key.startsWith(prefix)) key.substring(prefix.length).toIntOrNull() else null
}
