package de.fiereu.platrevamp.server.game.services

import de.fiereu.network.PacketEvent
import de.fiereu.network.SessionContext
import de.fiereu.platrevamp.common.ContestConditions
import de.fiereu.platrevamp.common.ContestRank
import de.fiereu.platrevamp.common.ContestType
import de.fiereu.platrevamp.common.MAX_CONTEST_STAT
import de.fiereu.platrevamp.common.MAX_FRIENDSHIP
import de.fiereu.platrevamp.common.MAX_PARTY_SIZE
import de.fiereu.platrevamp.common.MON_STATUS_MASK
import de.fiereu.platrevamp.common.Pokemon
import de.fiereu.platrevamp.common.PokemonMove
import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.common.enums.GrowthRate
import de.fiereu.platrevamp.common.enums.PokemonContainer
import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.items.ItemRegistry
import de.fiereu.platrevamp.maps.MapManager
import de.fiereu.platrevamp.maps.generated.sinnoh.SpawnLocations
import de.fiereu.platrevamp.moves.MoveRegistry
import de.fiereu.platrevamp.net.game.packets.BagDeltaPacket
import de.fiereu.platrevamp.net.game.packets.BattleOutcomeMon
import de.fiereu.platrevamp.net.game.packets.BattleOutcomePacket
import de.fiereu.platrevamp.net.game.packets.ClientScriptOwnershipPacket
import de.fiereu.platrevamp.net.game.packets.LocalCharacterDeltaPacket
import de.fiereu.platrevamp.net.game.packets.MoneyDeltaPacket
import de.fiereu.platrevamp.net.game.packets.PokemonContainerPacket
import de.fiereu.platrevamp.net.game.packets.PokemonReleasePacket
import de.fiereu.platrevamp.net.game.packets.RegisteredItemPacket
import de.fiereu.platrevamp.net.game.packets.ScriptGrantPacket
import de.fiereu.platrevamp.net.game.packets.ScriptStatePacket
import de.fiereu.platrevamp.net.game.packets.ScriptWarpArrivedPacket
import de.fiereu.platrevamp.pokemon.EvolutionRegistry
import de.fiereu.platrevamp.pokemon.LearnsetRegistry
import de.fiereu.platrevamp.pokemon.MoveSourceRegistry
import de.fiereu.platrevamp.pokemon.SpeciesRegistry
import de.fiereu.platrevamp.server.game.battle.BattleRegistry
import de.fiereu.platrevamp.server.game.battle.ExpCurves
import de.fiereu.platrevamp.server.game.battle.StatCalculator
import de.fiereu.platrevamp.server.game.offline.verify.ReplayVerdict
import de.fiereu.platrevamp.server.game.session.CLIENT_RUNS_SCRIPTS
import de.fiereu.platrevamp.server.game.session.PLAYER_STATE
import de.fiereu.platrevamp.server.game.session.setMapAddress
import de.fiereu.platrevamp.server.game.storage.CharacterStore
import de.fiereu.platrevamp.server.game.storage.ImportRepository
import de.fiereu.platrevamp.server.game.storage.MONEY_MAX
import de.fiereu.platrevamp.server.game.storage.SaveBlockRepository
import de.fiereu.platrevamp.server.game.world.SeaLanes
import de.fiereu.platrevamp.server.game.world.UndergroundExit
import de.fiereu.platrevamp.server.game.world.UndergroundMap
import de.fiereu.platrevamp.server.game.world.WarpNeighbours
import de.fiereu.platrevamp.server.game.world.localMapKey
import io.github.oshai.kotlinlogging.KotlinLogging
import javax.inject.Inject
import javax.inject.Singleton

private val log = KotlinLogging.logger {}

/**
 * What one script-state report may carry, which is what the client's own reporter will send.
 *
 * These are not guesses at a reasonable size. `mmo/mods/platrevamp/src/platrevamp_script.c` diffs
 * the engine's `VarsFlags` block against a shadow and stops at `REPORT_FLAGS_MAX` /
 * `REPORT_VARS_MAX`, leaving the rows that did not fit for the next report to find, and
 * `MMO_SAVE_BLOCK_MAX` is the number of blocks one frame carries. So a report past any of them did
 * not come from that reporter, and the ceiling can be the protocol's own rather than a number
 * invented here.
 *
 * The codec would otherwise take about 21,000 flags in a single full frame, and each one is a write
 * to the character's story rows.
 */
private const val MAX_FLAGS_PER_REPORT = 192
private const val MAX_VARS_PER_REPORT = 64
private const val MAX_BLOCKS_PER_REPORT = 16

/**
 * The most one battle outcome may raise a single contest condition by.
 *
 * Only a Poffin moves these, one at a time, and the best Poffin in the game is worth a few dozen
 * points to one condition. A report is one scene, so this is a Poffin's worth with room to spare; a
 * monster still reaches its ceiling, it just cannot arrive there in a single packet.
 */
private const val MAX_CONDITION_GAIN_PER_REPORT = 60

/**
 * The twenty bits a Super Contest ribbon mask can legally hold: four ranks for each of five types,
 * exactly as [superContestRibbonBit] lays them out. The other forty-four bits name no contest, so a
 * client setting one is writing a number rather than reporting a win.
 */
private val SUPER_CONTEST_RIBBON_MASK: Long =
    (1L shl (ContestType.entries.size * ContestRank.entries.size)) - 1

/**
 * The record of a cutscene the client ran.
 *
 * The client's own engine holds the script VM and the 1,124 files of Sinnoh bytecode that drive it,
 * so a scene plays there and this server is told what it changed rather than deciding it. That is a
 * deliberate reversal of the arrangement `ScriptRunner` and the generated corpus were built for;
 * the reasoning, and what stays server-owned regardless, is in `mmo/docs/DIVERGENCE.md`.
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
 *
 * The reports that carry **value** — an item, a coin, a monster, a battle's outcome — are trusted
 * the same way and cannot be, because a claim of one is a claim on the world every other player
 * shares. Until the allowance above exists they are held to what honest play looks like instead:
 * every gain is counted against [GrantBudget], a monster's level and hp may only move the way a
 * fight moves them, an item id has to be an item, and a spend goes through the store's own delta so
 * it cannot be undone by a stale total. None of that makes a claim true. It bounds what an untrue
 * one is worth, and leaves the character's name in the log when it is refused.
 *
 * Four of those bounds were missing, and each was an unbounded one rather than a loose one. A
 * battle outcome could carry any experience total behind an unchanged level, so experience is now
 * held to the band its level names. It could raise every contest condition to the ceiling and claim
 * the whole Super Contest ribbon set in one packet, so both now spend from a window, which matters
 * more than the rest of this file because a contest is scored against other players rather than
 * against the game. It could name one monster two hundred times, so rows are taken once each. And
 * the outcomes themselves were free, so the levels they carry spend from a window too. A
 * script-state report is held to the width the client's own reporter will send.
 */
@Singleton
class LocalScriptService
@Inject
constructor(
    private val storyService: StoryService,
    private val characterStore: CharacterStore,
    private val mapManager: MapManager,
    private val presenceService: PresenceService,
    private val storyPlayerService: StoryPlayerService,
    private val learnsets: LearnsetRegistry,
    private val moveSources: MoveSourceRegistry,
    private val undergroundTalkService: UndergroundTalkService,
    private val items: ItemRegistry,
    private val species: SpeciesRegistry,
    private val evolutions: EvolutionRegistry,
    private val budget: GrantBudget,
    private val moveRegistry: MoveRegistry,
    private val reportedIndividual: ReportedIndividual,
    private val ribbonCredits: ContestRibbonCredits,
    private val violations: ViolationLog,
    private val warpNeighbours: WarpNeighbours,
    private val saveBlockRepository: SaveBlockRepository,
    private val fieldMoveService: FieldMoveService,
    private val battles: BattleRegistry,
    private val staticEncounters: StaticEncounterService,
    private val importRecords: ImportRepository,
) {

  /**
   * How often a reported battle may have paid out.
   *
   * A quarter of a token a second is one battle every four seconds sustained, which is faster than
   * any fight in this game reaches its last turn, and the burst of ten covers a session catching up
   * after a stall. It is per report rather than per monster, so a whole party growing out of one
   * fight costs one.
   */
  private val outcomePace = PaceLimit(burst = 10.0, perSecond = 0.25)

  /**
   * The client saying whether it runs the game's field scripts itself. It arrives once, in front of
   * the request that would start this map's entry script, so exactly one of the two ever runs a
   * scene. A session that never sends it leaves the scripts to the server, which is what the
   * headless CLI needs.
   */
  fun onScriptOwnership(event: PacketEvent<ClientScriptOwnershipPacket>) {
    val runs = event.packet.clientRunsFieldScripts
    // Asked and answered once, in front of the request that starts the map's entry script. A
    // second answer is not a session changing its mind — nothing in a client sends this twice —
    // it is the one packet that decides whether the value reports below are listened to at all,
    // so it must not be something that can be turned on for a moment and off again.
    val already = event.session.attributes[CLIENT_RUNS_SCRIPTS]
    if (already != null) {
      if (already != runs) {
        log.warn {
          "Session already said its field scripts are ${owner(already)}; refusing the change" +
              " to ${owner(runs)}"
        }
      }
      return
    }
    event.session.attributes[CLIENT_RUNS_SCRIPTS] = runs
    log.debug { "Session says its field scripts are ${owner(runs)}" }
  }

  private fun owner(clientRuns: Boolean) = if (clientRuns) "its own" else "the server's"

  /** A report of what the client's VM wrote. Recorded, never answered. */
  suspend fun onScriptState(event: PacketEvent<ScriptStatePacket>) {
    // The guard every other handler in this file opens with, and the one place it was missing. A
    // report only means anything from a session that said it runs the scenes; from one that did
    // not there is no scene behind it, and the rows would be written anyway.
    if (event.session.attributes[CLIENT_RUNS_SCRIPTS] != true) return
    val state = event.session.attributes[PLAYER_STATE] ?: return
    val characterId = state.characterId ?: return
    // These rows are keyed under the CHARACTER's region, never the region the session's avatar
    // happens to be standing in. The seat that sends them back reads the record's own field, and so
    // do the Pokedex and the offline import, so a report keyed any other way writes rows nothing
    // reads again -- silently, because an unknown region simply prefixes them with the empty
    // string. The session's copy starts life as Hoenn and is only filled in when a map address is
    // seated; the warp report below already reads the record for the same reason.
    val stored = characterStore.getCharacter(characterId)
    if (stored == null) {
      // A disconnect evicts the character while its last packets are still draining. The story
      // rows would be dropped by the store anyway; the save blocks would not, and half a scene --
      // the game's structs without the story that says which scene wrote them -- is worse than
      // none, so the report is refused whole.
      log.warn { "char=$characterId reported a script state but is no longer loaded; dropped" }
      return
    }
    val regionId = stored.info.positionRegionId
    val msg = event.packet

    // A report wider than the reporter can build is not one, so it is refused whole rather than
    // trimmed: a client sending twenty thousand flags is not a scene whose first two hundred are
    // worth keeping. The ceilings are the client's own (see the constants above).
    if (msg.flags.size > MAX_FLAGS_PER_REPORT ||
        msg.vars.size > MAX_VARS_PER_REPORT ||
        msg.blocks.size > MAX_BLOCKS_PER_REPORT) {
      log.warn {
        "char=$characterId reported ${msg.flags.size} flag(s), ${msg.vars.size} var(s) and" +
            " ${msg.blocks.size} block(s), past what a client sends" +
            " ($MAX_FLAGS_PER_REPORT/$MAX_VARS_PER_REPORT/$MAX_BLOCKS_PER_REPORT), refused"
      }
      return
    }
    // Each row is a write to this character's story rows, and one of them is now load bearing: a
    // Fly destination is gated on the row the engine sets when the player first stands in a town
    // (FieldMoveService.canFlyTo). The bound is still on the cost, and it is counted before the
    // first write lands rather than per row, so a refused report writes nothing at all.
    // Blocks are counted with the rows. A block is the widest write in the report by far, up to
    // MAX_SAVE_BLOCK_BYTES of it, and counting only flags and vars meant a report carrying nothing
    // but blocks spent nothing and could be sent as fast as the socket allowed.
    val rowsClaimed = msg.flags.size + msg.vars.size + msg.blocks.size
    if (!budget.allow(characterId, GrantBudget.Kind.STORY_WRITES, rowsClaimed)) {
      violations.record(
          characterId,
          ViolationLog.Kind.PAST_ALLOWANCE,
          "reported $rowsClaimed story rows, past the window's allowance")
      return
    }

    for (flag in msg.flags) {
      val id = flag.id.toInt() and 0xFFFF
      val badge = SyntheticRows.badgeOf(id)
      if (badge != null) {
        // A badge is the character's, held under its own key (Badge) where the trainer card, the
        // HM gates and the offline import read it, not as a vm number. Monotone: the engine never
        // takes one away, so an off row is a fresh save's zero rather than a fact.
        if (flag.on) {
          storyService.setFlag(characterId, badge.key)
          log.info { "char=$characterId earned the ${badge.name} badge" }
        }
        continue
      }
      val key = VmStoryKeys.flag(regionId, id)
      if (flag.on) storyService.setFlag(characterId, key)
      else storyService.clearFlag(characterId, key)
    }
    for (v in msg.vars) {
      val id = v.id.toInt() and 0xFFFF
      if (id == SyntheticRows.RESPAWN) {
        // The engine's black-out warp id, kept as the heal location the server-run white out and
        // the one-hop check read. A number off the spawn table is nothing to store.
        SpawnLocations.healLocation(v.value.toInt() and 0xFFFF)?.let {
          characterStore.setHealLocation(characterId, it)
        }
        continue
      }
      storyService.setVar(
          characterId, VmStoryKeys.variable(regionId, id), v.value.toInt() and 0xFFFF)
    }
    // Whole save blocks, recorded as the bytes they arrived as. Nothing here reads inside one and
    // nothing should: the block is the game's struct, and the id is the game's own save table id.
    // A block that is empty or absurdly wide is dropped rather than stored, because the only thing
    // this server can check about a blob is that it is a plausible one.
    val blocks =
        msg.blocks
            .filter { it.data.isNotEmpty() && it.data.size <= MAX_SAVE_BLOCK_BYTES }
            .associate { it.id to it.data }
    if (blocks.size != msg.blocks.size) {
      log.warn {
        "char=$characterId sent ${msg.blocks.size - blocks.size} save block(s) this server will" +
            " not store (empty, or past $MAX_SAVE_BLOCK_BYTES bytes)"
      }
    }
    // A block id is the game's own save table id and the client keeps fifteen of them, but
    // nothing here checked that, so a report could name any id in the field and each one became a
    // row. What one report carries and a story-write allowance bound the rate; this bounds the
    // total, which is what a client writing ids rather than blocks actually costs. The ceiling is
    // well over the fifteen, so adding a block is still one line of a list on each side, and the
    // ids themselves are deliberately not mirrored here: pinning the engine's enum in Kotlin would
    // be a second copy to keep true.
    val known = saveBlockRepository.load(characterId)
    val fresh = blocks.keys.count { it !in known }
    if (fresh > 0 && known.size + fresh > MAX_SAVE_BLOCK_IDS) {
      violations.record(
          characterId,
          ViolationLog.Kind.PAST_ALLOWANCE,
          "already holds ${known.size} save blocks and reports $fresh more ids," +
              " past the $MAX_SAVE_BLOCK_IDS a client keeps")
      return
    }
    if (blocks.isNotEmpty()) saveBlockRepository.save(characterId, blocks)

    if (msg.flags.isNotEmpty() || msg.vars.isNotEmpty() || blocks.isNotEmpty()) {
      log.debug {
        "Character $characterId ran a local script: ${msg.flags.size} flag(s)," +
            " ${msg.vars.size} var(s), ${blocks.size} save block(s)"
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
    // Only a session that said it runs the scenes may report having walked itself somewhere. This
    // was the one handler in the file without the check every other one opens with, so any client
    // at all could name a destination and be moved to it.
    if (session.attributes[CLIENT_RUNS_SCRIPTS] != true) return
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
    // Inside the map is not the same as somewhere a player can be. A scene never leaves anyone
    // standing in collision, and a tile that blocks movement is the one destination that cannot be
    // walked back out of: the position is stored, so the next login puts them there again.
    if (target.tileAt(msg.x.toInt(), msg.y.toInt())?.blocksMovement() == true &&
        target.warps.none { it.x == msg.x.toInt() && it.y == msg.y.toInt() }) {
      // A door mat is the one blocked tile a warp legitimately leaves a player on -- and the one
      // they can always walk back out of, which is what the refusal below is really guarding.
      // Cherrygrove's Center door was the first ported mat to arrive here (2026-08-31).
      log.warn {
        "Character $characterId reports a local warp onto (${msg.x}, ${msg.y}) of" +
            " $regionId:$bank:$map, which nothing can stand on"
      }
      return
    }
    // The three checks above all ask whether the destination is a real place. None of them asked
    // whether it is a place this player could have got to, and the region is the whole game, so
    // the report was a teleport anywhere in Sinnoh for anybody willing to write two packets.
    //
    // A scene moves a player through a door, a staircase, a map edge or back the way they came,
    // and the map data already says where each of those goes. [WarpNeighbours] reads that graph:
    // the destination has to be one hop from the map they were on, or that map itself, or a
    // Pokemon Centre, because a blackout is the one scene that crosses the world. The dynamic warp
    // is the fourth case and it is the character's own, so it is asked for by name.
    val cameFrom = stored.info
    val destination = localMapKey(bank.toInt(), map.toInt())
    val reachable =
        warpNeighbours.oneHopFrom(
            regionId.toInt(), cameFrom.positionBankId.toInt(), cameFrom.positionMapId.toInt())
    val dynamic = cameFrom.dynamicWarp
    val dynamicAllows =
        dynamic != null &&
            dynamic.regionId == regionId &&
            localMapKey(dynamic.bankId.toInt(), dynamic.mapId.toInt()) == destination
    // Fly is the fifth case and the only one the graph above cannot describe, because it crosses
    // the world with no warp tile behind it. It is not let through as a shape, though: the landing
    // has to be one of the cartridge's twenty spawn tiles exactly, from a map the header says Fly
    // works on, with the badge, the move and the flag that says this player has been there.
    val flyId = fieldMoveService.flyLanding(msg.mapHeaderId, msg.x.toInt(), msg.y.toInt())
    val flyAllows =
        flyId != null &&
            fieldMoveService.canFlyTo(
                stored,
                mapManager.getMap(regionId, cameFrom.positionBankId, cameFrom.positionMapId),
                flyId)
    // A boat is the sixth, and the graph cannot describe it either: the sailor's scene changes the
    // map with no warp tile behind it. The trip itself is the check -- this harbour, that landing,
    // that exact tile -- and Johto's harbour is one of them ([SeaLanes]).
    val boatAllows =
        regionId == Region.SINNOH.wireValue &&
            SeaLanes.allows(
                localMapKey(cameFrom.positionBankId.toInt(), cameFrom.positionMapId.toInt()),
                msg.mapHeaderId,
                msg.x.toInt(),
                msg.y.toInt())
    if (destination !in reachable && !dynamicAllows && !flyAllows && !boatAllows) {
      violations.record(
          characterId,
          ViolationLog.Kind.IMPOSSIBLE_POSITION,
          "reports walking itself to $regionId:$bank:$map, which is not one warp from" +
              " ${cameFrom.positionBankId}:${cameFrom.positionMapId}")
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
      "Character $characterId ${if (flyAllows) "flew" else if (boatAllows) "sailed" else "walked"} itself to" +
          " $regionId:$bank:$map (${msg.x}, ${msg.y})"
    }
    // Descending is the one local warp whose ORIGIN the server has to keep: the way back up lives
    // in a save block the client rebuilds from nothing on its next boot, so a session that ends
    // underground would rejoin with no surface tile at all. UndergroundMap carries the reasoning.
    state.undergroundExit =
        if (UndergroundMap.isUnderground(regionId, bank, map)) {
          state.undergroundExit
              ?: UndergroundExit(
                  regionId = stored.info.positionRegionId,
                  bankId = stored.info.positionBankId,
                  mapId = stored.info.positionMapId,
                  x = stored.info.positionX,
                  y = stored.info.positionY,
                  facing = stored.info.positionFacing,
              )
        } else {
          // A conversation cannot outlive the cavern, and the other party's menu is waiting on a
          // reply that is not coming.
          undergroundTalkService.onLeftUnderground(characterId)
          null
        }
    // Strength and this visit's boulder positions die with the map, the way the decomp clears
    // FLAG_STRENGTH_ACTIVE in field_map_change_flags.c. A push is remembered against the map
    // object's index, and two maps' boulders share those, so carrying one over would put the next
    // map's rock wherever this one's was pushed to.
    if (stored.info.positionBankId != bank || stored.info.positionMapId != map) {
      fieldMoveService.onMapChange(session, state)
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
    state.setMapAddress(state.regionId, bank.toInt(), map.toInt())
    state.x = msg.x
    state.y = msg.y
    state.elevation = target.tileAt(msg.x.toInt(), msg.y.toInt())?.elevation ?: 0
    state.facingDirection = facing
    // Surf is a scene like any other: the engine runs the script, mounts its own avatar and rides
    // it onto the water, and this report is the only thing the server hears about it. The tile it
    // landed on says whether the player is on the water, so the mount is derived from it here the
    // same way a login derives one -- without which the ride ended with the server still holding a
    // player on foot, and its answer put the client's avatar back on foot in the middle of a lake.
    fieldMoveService.syncMountToTile(session, state)
    // The client already asked for the destination's players by loading it; entering the new map
    // group is what makes this player visible to them.
    presenceService.enter(session)
  }

  /**
   * What an engine-run battle left each party member as, recorded onto the stored monsters.
   *
   * The fused client fights with the game's own battle system and rebuilds its fighting party from
   * this store at every battle, so an outcome that is not written back here dies with the session —
   * a level-up gone by the next fight. Entries are keyed by monster id and only a monster in this
   * character's party is written; a move id of 0 is an empty slot, and an entry whose slots are all
   * empty keeps the stored moveset (an unmapped move on the client side arrives as 0).
   */
  fun onBattleOutcome(event: PacketEvent<BattleOutcomePacket>) {
    val session = event.session
    if (session.attributes[CLIENT_RUNS_SCRIPTS] != true) return
    val state = session.attributes[PLAYER_STATE] ?: return
    val characterId = state.characterId ?: return
    val stored = characterStore.getCharacter(characterId) ?: return
    var written = 0
    // What each row said against what was held. A report whose every number matches the record is
    // the client reading a party it has already reseated from this server rather than the one the
    // fight left — the shape that loses a level-up — and it is indistinguishable here from the
    // idempotent report a closed menu sends, so it is written down rather than refused.
    val said = mutableListOf<String>()
    var moved = 0
    // One row per monster. A party holds six, so a report naming the same one two hundred times is
    // not two hundred battles; every row past the first for a monster is dropped before anything
    // reads it, and the whole report cannot describe more monsters than a party has.
    val rows = event.packet.mons.distinctBy { it.id }.take(MAX_PARTY_SIZE)
    // A fight takes time, and nothing here knew that. A ceiling bounded the levels one report
    // could carry and a window bounded a minute of them, but between the two there was no floor
    // under how often a battle can end, so reports could arrive as fast as a socket allows and the
    // window was simply spent in a second. One token per report that claims any growth at all,
    // refilling slower than the shortest real battle. A report that changes nothing is free, which
    // is what a closed menu sends and what a client reseated from this server sends back.
    val claimsGrowth =
        rows.any { entry ->
          val mon = stored.pokemon.firstOrNull { it.id == entry.id } ?: return@any false
          // An evolution counts as growth even when nothing else moved. A stone is used from a
          // menu rather than won in a fight, so a report carrying one need not carry a level, and
          // without this line that report cost nothing and could be sent at line rate.
          entry.level > mon.level ||
              entry.xp > mon.xp ||
              (entry.species != 0 && entry.species != mon.dexId)
        }
    if (claimsGrowth && !outcomePace.allow(characterId)) {
      violations.record(
          characterId,
          ViolationLog.Kind.IMPOSSIBLE_PACE,
          "reports a battle ending sooner than one can be fought")
      return
    }
    for (entry in rows) {
      if (entry.level !in 1..ExpCurves.MAX_LEVEL || entry.xp < 0) continue
      val mon =
          stored.pokemon.firstOrNull { it.id == entry.id && it.container == PokemonContainer.PARTY }
              ?: continue
      // A fight is the one thing that moves these numbers, and it moves them one way. A report
      // that takes a monster backwards is not an outcome, and one that takes it up by more levels
      // than a fight can give is not either — both are a client writing a party rather than
      // recording one.
      if (entry.level < mon.level || entry.xp < mon.xp) {
        log.warn {
          "char=$characterId reports monster ${entry.id} at level ${entry.level}/xp ${entry.xp}," +
              " below the stored ${mon.level}/${mon.xp} — refused"
        }
        continue
      }
      if (entry.level - mon.level > budget.levelsPerOutcome) {
        log.warn {
          "char=$characterId reports monster ${entry.id} jumping ${mon.level} -> ${entry.level}" +
              " in one battle — refused"
        }
        continue
      }
      // The per-outcome cap above bounds one report; nothing bounded how many were worth sending,
      // and ten levels a packet at line rate is a level 100 party in about a second. A refusal here
      // keeps the monster where the record has it and lets the rest of the row through, so a
      // session that hits the ceiling still reports its hit points honestly.
      val levelGain = entry.level - mon.level
      val growthAllowed =
          levelGain <= 0 || budget.allow(characterId, GrantBudget.Kind.LEVELS, levelGain)
      val level = if (growthAllowed) entry.level else mon.level.toInt()
      // How much the monster likes its trainer. Every rule that moves this is the engine's, and
      // there is no event on the wire to recompute it from, so the reported number is taken as it
      // stands. What is bounded is the rise: a fall is the player losing something and is always
      // taken, while a gain is what buys the evolution two lines down, and the window is what stops
      // a packet buying a whole party's worth at once.
      val claimedFriendship =
          if (entry.friendship < 0) mon.friendship else entry.friendship.coerceIn(0, MAX_FRIENDSHIP)
      val friendshipGain = claimedFriendship - mon.friendship
      val friendship =
          if (friendshipGain <= 0 ||
              budget.allow(characterId, GrantBudget.Kind.FRIENDSHIP, friendshipGain))
              claimedFriendship
          else mon.friendship
      // What the monster is carrying. Only the party menu's GIVE and TAKE move it, and each of
      // those moves the bag with a report of its own, so nothing is spent here: the item this
      // names has already been paid for or refunded on that wire, and charging for it again would
      // bill a player for handing their own Leftovers over. What is refused is an id that is not
      // an item, and a key item, which the game never offers a monster to hold.
      val heldItemId = claimedHeldItem(characterId, mon, entry)
      // What the engine holds this monster as now. The client runs the game's own evolution
      // screen, so by the time a report arrives the monster has already become the next species
      // there; nothing else on the wire carries that, and a relog handed back the species it had
      // before the fight. Held to the evolution table and to the level above, which is the one
      // being written rather than the one claimed: a report whose growth the window just refused
      // must not evolve at a level the record is not going to hold either. The friendship it is
      // held to is the one being written for the same reason.
      val dexId = evolvedDexId(characterId, mon, entry, level, friendship)
      // Everything after this reads the species: the experience band and the hit point ceiling are
      // computed from it, and the moveset check asks what it learns. So it is settled here, and a
      // refused claim leaves every one of them reading the stored species.
      val definition = species.get(dexId)
      // Level and experience are one number told two ways, and only the level was ever bounded. A
      // row could sit at the level it started on and put two billion experience behind it, which
      // the next server-run battle reads straight back out as level 100. The band the level names
      // is the whole answer, and passing its top is clamped rather than refused because no honest
      // engine can exceed it and a clamp costs a player nothing they earned.
      val ceiling = definition?.let { xpCeilingFor(it.growthRate, level) }
      val xp = if (growthAllowed) entry.xp else mon.xp
      val cappedXp = if (ceiling != null) xp.coerceAtMost(ceiling) else xp
      if (ceiling != null && xp > ceiling) {
        log.warn {
          "char=$characterId reports monster ${entry.id} at level $level holding $xp xp," +
              " past the $ceiling that level can hold, clamped"
        }
      }
      // A reported moveset is the one thing in this report a fight adds to rather than moves,
      // and it was taken whole. That mattered more than it looks: the in-battle gate decides what
      // a monster may use by reading the stored moveset, so a report that wrote an unlearnable
      // move into the record made every later check agree with it. The level five Explosion that
      // gate was built to refuse could simply be entered through this door instead.
      //
      // What a fight can add is exactly what the species learns by level up at or below the level
      // being reported. Whatever is already on the record stays allowed, because it got there
      // through a check of its own, and pp is held to what the move actually has.
      // Across an evolution both learnsets count. The engine levels the monster up, teaches it
      // what the species it still is learns at that level, and only then evolves it, so a report
      // can honestly carry a move from either side of the change.
      // Everything the species and everything it evolved from learns AT OR BELOW the level, plus
      // what a machine, a tutor or an egg teaches any of them: the same door the offline import
      // keeps. The first shape of this asked for moves learned at exactly the reported level and
      // knew no machines, so a gym fight that gained two levels, or Surf, was refused, the whole
      // moveset thrown away and the player written down as a cheat -- and the reseat that
      // followed took the HM off the engine's copy too. A species no table knows is allowed
      // through and said so: "cannot learn it" and "nothing here knows" are different answers.
      val chain = (withPreEvolutions(dexId) + withPreEvolutions(mon.dexId)).distinct()
      val levelUp =
          chain.flatMap { id -> learnsets.get(id).filter { it.level <= level }.map { it.moveId } }
      val taught = chain.mapNotNull { moveSources.get(it) }
      val hasTable = levelUp.isNotEmpty() || taught.isNotEmpty()
      val learnable = (mon.moves.map { it.id.toInt() } + levelUp).toSet()
      val reportedMoves = entry.moves.filter { it.id != 0 }
      val unlearnable =
          reportedMoves.filter { m ->
            moveRegistry.get(m.id) == null ||
                (hasTable && m.id !in learnable && taught.none { it.teaches(m.id) })
          }
      val moves =
          if (unlearnable.isEmpty()) {
            reportedMoves.map {
              val maxPp = moveRegistry.get(it.id)?.pp ?: it.pp
              PokemonMove(it.id.toShort(), it.pp.coerceIn(0, maxPp).toByte())
            }
          } else {
            violations.record(
                characterId,
                ViolationLog.Kind.ILLEGAL_MOVESET,
                "reports monster ${entry.id} (dex ${mon.dexId}) knowing" +
                    " ${unlearnable.joinToString { "${it.id}" }}, which nothing up to level" +
                    " $level, no machine, no tutor and no egg could have taught it; the stored" +
                    " moveset stands")
            emptyList()
          }
      // The contest half of the same report. All three only ever go up: a Poffin adds to a
      // condition and a contest adds a ribbon, and nothing in the game takes either away. So the
      // stored value is the floor rather than the reported one being taken on trust -- which also
      // makes a report that raced a reseat harmless instead of a regression.
      //
      // Going up was the whole of the check, and up was unbounded: one packet took every condition
      // on every party monster to its ceiling. These are what a link contest scores on, so unlike
      // the rest of this file that is not a player cheating themselves, it is a player beating
      // somebody else. A report may now carry a Poffin's worth per condition, and a window's worth
      // in total.
      val raised =
          ContestConditions(
              cool = raise(mon.conditions.cool, entry.conditions.cool),
              beauty = raise(mon.conditions.beauty, entry.conditions.beauty),
              cute = raise(mon.conditions.cute, entry.conditions.cute),
              smart = raise(mon.conditions.smart, entry.conditions.smart),
              tough = raise(mon.conditions.tough, entry.conditions.tough),
          )
      val raisedSheen = raise(mon.sheen, entry.sheen)
      val points =
          ContestType.entries.sumOf { raised[it] - mon.conditions[it] } + (raisedSheen - mon.sheen)
      val takeContest =
          points <= 0 || budget.allow(characterId, GrantBudget.Kind.CONTEST_POINTS, points)
      val conditions = if (takeContest) raised else mon.conditions
      val sheen = if (takeContest) raisedSheen else mon.sheen
      // A contest awards exactly one ribbon, so exactly one new bit may appear. More than that is
      // not a contest that happened; the ribbon is the rank gate, so a client that could set the
      // mask outright could enter Master rank on a monster that has never competed. Bits outside
      // the twenty that name a contest are dropped before the count, so a mask of all ones reads
      // as the twenty wins it claims rather than as sixty-four.
      //
      // One at a time was still a full set in twenty packets, so a win also spends from the window:
      // no contest this server has ever relayed finishes inside one.
      val claimed = entry.superContestRibbons and SUPER_CONTEST_RIBBON_MASK
      val newRibbons = claimed and mon.superContestRibbons.inv()
      val superContestRibbons =
          when {
            java.lang.Long.bitCount(newRibbons) > 1 -> {
              log.warn {
                "char=$characterId reports monster ${entry.id} winning" +
                    " ${java.lang.Long.bitCount(newRibbons)} ribbons at once, none taken"
              }
              mon.superContestRibbons
            }
            newRibbons == 0L -> mon.superContestRibbons
            !budget.allow(characterId, GrantBudget.Kind.RIBBONS, 1) -> mon.superContestRibbons
            // A rate said how fast the set could be claimed. It never asked whether a contest had
            // happened at all, so a session that had never opened the Hall could still fill the
            // mask, given twenty minutes and nobody to compete against. [ContestService] settles a
            // contest by agreement between every seat, which is the only honest evidence there is
            // that one took place, and it leaves a credit here. A ribbon spends one.
            !ribbonCredits.spend(characterId) -> {
              violations.record(
                  characterId,
                  ViolationLog.Kind.IMPOSSIBLE_MONSTER,
                  "reports a Super Contest ribbon on monster ${entry.id} with no contest settled" +
                      " to pay for it")
              mon.superContestRibbons
            }
            else -> mon.superContestRibbons or newRibbons
          }
      // Whether it is still an egg. The engine owns the whole of a hatch: the record's friendship
      // byte is the egg's remaining cycles, the field's step chain spends one every 255 steps, and
      // the game's own hatch scene clears the bit. So the report is the only thing that says an egg
      // has stopped being one, and without it every egg this server ever gave stayed an egg for
      // good.
      //
      // It falls and never rises. A `true` from a client is ignored rather than written, because
      // there is no scene that turns a monster back into an egg and a record that could be put back
      // into one is a record whose level, moves and catch place a client could reset by hand.
      val isEgg = mon.isEgg && entry.isEgg
      // What the scene left it suffering from. Taken as reported and only masked: nothing here is
      // bought by being ill, and clearing a condition is what the player's own Center does for
      // free, so there is nothing for a budget to hold back. What is refused is a word with bits
      // the engine does not define, which is not a condition it could be handed back.
      val status = entry.status and MON_STATUS_MASK
      val grown =
          mon.copy(
              dexId = dexId,
              level = level.toByte(),
              xp = cappedXp,
              moves = moves.ifEmpty { mon.moves },
              conditions = conditions,
              sheen = sheen,
              superContestRibbons = superContestRibbons,
              friendship = friendship,
              heldItemId = heldItemId,
              isEgg = isEgg,
              status = status,
          )
      // Hit points are the engine's arithmetic, but the ceiling is the server's stat calculation:
      // an hp past the maximum for the level being reported is a monster that cannot be knocked
      // out, which is not something a battle can produce.
      val maxHp = definition?.let { StatCalculator.computeAll(it, grown).hp }
      val hp = entry.hp.coerceIn(0, maxHp ?: entry.hp.coerceAtLeast(0)).toShort()
      characterStore.updatePokemon(characterId, grown.copy(hp = hp))
      said +=
          "${entry.id} lv ${mon.level}->$level xp ${mon.xp}->$cappedXp" +
              " hp ${mon.hp}->$hp pp ${mon.moves.joinToString(",") { "${it.pp}" }}" +
              "->${grown.moves.joinToString(",") { "${it.pp}" }}" +
              (if (dexId != mon.dexId) " dex ${mon.dexId}->$dexId" else "") +
              (if (heldItemId != mon.heldItemId) " item ${mon.heldItemId}->$heldItemId" else "") +
              (if (status != mon.status) " status ${mon.status}->$status" else "") +
              if (mon.isEgg && !isEgg) " hatched" else ""
      if (dexId != mon.dexId ||
          level.toByte() != mon.level ||
          cappedXp != mon.xp ||
          hp != mon.hp ||
          grown.moves != mon.moves ||
          grown.conditions != mon.conditions ||
          grown.sheen != mon.sheen ||
          grown.superContestRibbons != mon.superContestRibbons ||
          grown.friendship != mon.friendship ||
          grown.heldItemId != mon.heldItemId ||
          grown.isEgg != mon.isEgg ||
          grown.status != mon.status)
          moved++
      written++
    }
    if (written > 0) {
      // updatePokemon mutates the memory copy only; without the flush every outcome died with
      // the next server restart, and a rejoin regressed the party to its last durable state.
      characterStore.flushCharacterAsync(characterId)
      // The client rebuilds its fighting party from the container it was last sent, so the
      // recorded outcome has to travel back or the next battle is seated from stale records
      // and this one's gains regress.
      characterStore.getCharacter(characterId)?.let { fresh ->
        session.send(
            PokemonContainerPacket(
                container = PokemonContainer.PARTY,
                hasChange = true,
                delete = false,
                pokemon = fresh.pokemon.filter { it.container == PokemonContainer.PARTY },
            ))
      }
      log.info {
        "Character $characterId recorded a battle outcome for $written monster(s)" +
            (if (moved == 0) " — nothing moved" else "") +
            ": ${said.joinToString("; ")}"
      }
    }
  }

  /**
   * The species [mon] is after the scene the report describes: the one it claims when the evolution
   * table allows it, and the stored one otherwise.
   *
   * A claim is not a request. The engine has already changed the species on its own party by the
   * time this arrives, so refusing one leaves the two halves disagreeing until the next seat, which
   * is the same shape a refused level has and is the price of the engine running the scene.
   *
   * What the table can check is the shape of the evolution and the level it needs; friendship, the
   * held item and the stone that was used are not on the record, so a claim that turns on one of
   * those is allowed. That still bounds the claim to a species this one really becomes: a Magikarp
   * cannot report itself a Dragonite, and it cannot report itself a Gyarados at level 5.
   */
  /** [dexId] and everything it evolved from, which learned what a stage cannot re-learn. */
  private fun withPreEvolutions(dexId: Int): List<Int> {
    val chain = mutableListOf(dexId)
    var frontier = listOf(dexId)
    repeat(EvolutionRegistry.MAX_EVOLUTION_STEPS) {
      frontier = frontier.flatMap { evolutions.preEvolutionsOf(it) }.filter { it !in chain }
      chain += frontier
    }
    return chain
  }

  private fun evolvedDexId(
      characterId: Long,
      mon: Pokemon,
      entry: BattleOutcomeMon,
      level: Int,
      friendship: Int,
  ): Int {
    val claimed = entry.species
    if (claimed == 0 || claimed == mon.dexId) return mon.dexId
    // The reported conditions are not raised yet, and the raise only ever goes up, so the beauty
    // a Feebas is judged on is the better of what it is stored with and what it reports.
    val beauty = maxOf(mon.conditions.beauty, entry.conditions.beauty)
    // The item is the STORED one, not the reported one. The game clears a held item as it evolves
    // on one. A Razor Claw, an Electirizer and a Metal Coat all end with the monster carrying
    // nothing, so the reported item is empty for exactly the evolutions that turn on it. The
    // stored item is what it was holding when the scene ran.
    val heldItem = items.get(mon.heldItemId)
    if (species.get(claimed) == null ||
        !evolutions.isReachable(
            mon.dexId,
            claimed,
            level,
            beauty,
            friendship,
            heldItemId = mon.heldItemId,
            heldItemPreventsEvolution = heldItem?.preventsEvolution ?: false)) {
      violations.record(
          characterId,
          ViolationLog.Kind.IMPOSSIBLE_MONSTER,
          "reports monster ${entry.id} as species $claimed, which a ${mon.dexId} at level" +
              " $level does not become; the stored species stands")
      return mon.dexId
    }
    return claimed
  }

  /**
   * The item [mon] is carrying after the report: what it claims when the claim is an item a monster
   * can hold, and the stored one otherwise.
   *
   * -1 is a client saying nothing, which is what the fused one sends for an item it cannot name on
   * this wire. 0 is a real claim: the monster is carrying nothing, which is where a TAKE leaves it.
   * The bag half of the exchange is [onBagDelta]'s, and it is deliberately not re-derived from
   * this: the client reports both halves, so moving the bag from here as well would move it twice
   * for every GIVE.
   */
  private fun claimedHeldItem(characterId: Long, mon: Pokemon, entry: BattleOutcomeMon): Int {
    val claimed = entry.heldItemId
    if (claimed < 0 || claimed == mon.heldItemId) return mon.heldItemId
    if (claimed == 0) return 0
    // A key item is story progress and one-per-save equipment; the game's own give flow never
    // offers one to a monster, so a report of one held is a client sending numbers rather than
    // recording a scene. An id no registry knows is the same thing said differently.
    if (items.get(claimed) == null || claimed in KEY_ITEM_IDS) {
      violations.record(
          characterId,
          ViolationLog.Kind.FORBIDDEN_ITEM,
          "reports monster ${entry.id} holding $claimed, which is not an item a monster can carry;" +
              " the stored item stands")
      return mon.heldItemId
    }
    return claimed
  }

  /**
   * One contest condition as the report leaves it: never below what is stored, never above the
   * game's own ceiling, and never more than a Poffin above where it started.
   */
  private fun raise(stored: Int, reported: Int): Int =
      maxOf(
          stored,
          reported
              .coerceIn(0, MAX_CONTEST_STAT)
              .coerceAtMost(stored + MAX_CONDITION_GAIN_PER_REPORT))

  /**
   * The most experience a monster at [level] can be holding on [rate]'s curve: everything short of
   * what the next level asks for, or the curve's own total at the cap.
   */
  private fun xpCeilingFor(rate: GrowthRate, level: Int): Int {
    // The curve refuses a level outside its own range, and a throw in here is a disconnect for
    // whoever sent the packet. Every level reaching this is already inside it; the clamp is so
    // that stays true of a stored one nobody has checked lately.
    val safe = level.coerceIn(1, ExpCurves.MAX_LEVEL)
    return if (safe >= ExpCurves.MAX_LEVEL) ExpCurves.totalXpFor(rate, ExpCurves.MAX_LEVEL)
    else ExpCurves.totalXpFor(rate, safe + 1) - 1
  }

  /**
   * The engine consumed or gained an item — a potion drunk, a ball thrown, an item tossed, a
   * script's gift — through a bag this session keeps as a display of ours. The delta is signed; a
   * consume that would take a stack below zero is refused whole, which also throws away a malicious
   * negative flood at the same gate. The answering snapshot is what the display shows.
   */
  suspend fun onBagDelta(event: PacketEvent<BagDeltaPacket>) {
    val session = event.session
    if (session.attributes[CLIENT_RUNS_SCRIPTS] != true) return
    val state = session.attributes[PLAYER_STATE] ?: return
    val characterId = state.characterId ?: return
    val msg = event.packet
    if (msg.delta == 0 || msg.delta !in -99..99) return
    // An id no registry knows is a row the bag would carry and no screen could name. It is also
    // what a client sending numbers rather than items looks like.
    if (items.get(msg.itemId) == null) {
      log.warn { "Character $characterId reports item ${msg.itemId}, which is not an item" }
      return
    }
    // A key item is story progress and one-per-save equipment rather than goods, which is why
    // the broker and the register both wall them off. This wire cannot wall them off the same way,
    // because a scene really does hand one over and this report is how it arrives. What is true of
    // all forty of them is that nobody is given one twice, and nobody is given two at once, so
    // that is what is checked instead: a bicycle already in the bag cannot be gained again, and a
    // report of five Explorer Kits is not a scene.
    if (msg.itemId in KEY_ITEM_IDS && msg.delta > 0) {
      val held = characterStore.getCharacter(characterId)?.items?.get(msg.itemId) ?: 0
      if (msg.delta > 1 || held >= 1) {
        violations.record(
            characterId,
            ViolationLog.Kind.FORBIDDEN_ITEM,
            "reports gaining key item ${msg.itemId} x${msg.delta} while holding $held")
        return
      }
    }
    if (!budget.allow(characterId, GrantBudget.Kind.ITEMS, msg.delta)) {
      violations.record(
          characterId,
          ViolationLog.Kind.PAST_ALLOWANCE,
          "reports gaining item ${msg.itemId} x${msg.delta} past the window's allowance")
      return
    }
    if (!characterStore.addItem(characterId, msg.itemId, msg.delta)) {
      log.warn {
        "Character $characterId reports item ${msg.itemId} x${msg.delta} the bag cannot take"
      }
      return
    }
    log.info {
      "Character $characterId ${if (msg.delta < 0) "consumed" else "gained"} item ${msg.itemId} x${msg.delta}"
    }
    characterStore.getCharacter(characterId)?.let { fresh ->
      session.send(storyItemStacksPacket(fresh.items))
    }
  }

  /**
   * The bag screen registered a key item to Y, or cleared it. A statement like [onBagDelta]'s: the
   * write already landed in the client's save block, so the part here is to record it, and to
   * refuse a value that is not a key item the character holds, which is what a client sending
   * numbers rather than registering things looks like.
   */
  fun onRegisteredItem(event: PacketEvent<RegisteredItemPacket>) {
    val session = event.session
    if (session.attributes[CLIENT_RUNS_SCRIPTS] != true) return
    val characterId = session.attributes[PLAYER_STATE]?.characterId ?: return
    val itemId = event.packet.itemId
    if (itemId != 0) {
      if (itemId !in KEY_ITEM_IDS) {
        log.warn { "Character $characterId registers item $itemId, which is not a key item" }
        return
      }
      if ((characterStore.getCharacter(characterId)?.items?.get(itemId) ?: 0) < 1) {
        log.warn { "Character $characterId registers item $itemId, which they do not hold" }
        return
      }
    }
    characterStore.setRegisteredItem(characterId, itemId.toShort())
  }

  /**
   * The box screen let a monster go. Removed from whichever container holds it; refused when it
   * would empty the party, names a monster this character does not own, or comes while the
   * character is somewhere a monster may not leave the record — in every case the containers are
   * resent so the screen snaps back to the record.
   */
  suspend fun onPokemonRelease(event: PacketEvent<PokemonReleasePacket>) {
    val session = event.session
    if (session.attributes[CLIENT_RUNS_SCRIPTS] != true) return
    val state = session.attributes[PLAYER_STATE] ?: return
    val characterId = state.characterId ?: return
    // A release is the third gesture that takes a monster out of a container, and the other two
    // are already refused here. A battle holds its own copy of the party and writes it back when
    // it ends, so a monster released out from under one is handed straight back; a settlement at a
    // trade table is two single-character writes and a release landing between them leaves the
    // second nothing to give back. `PokemonStorageService.onMove` carries the rest of the
    // reasoning, and `GtlService.onCreateListing` refuses a listing for the same two.
    val busy =
        when {
          battles.byChar(characterId) != null -> "in battle"
          state.atTradeTable -> "at a trade table"
          else -> null
        }
    if (busy != null) {
      log.warn {
        "Character $characterId asked to release monster ${event.packet.monsterId} while $busy"
      }
      reseatContainers(session, characterId)
      return
    }
    val released = characterStore.releasePokemon(characterId, event.packet.monsterId)
    if (released) {
      log.info { "Character $characterId released monster ${event.packet.monsterId}" }
    } else {
      log.warn {
        "Character $characterId asked to release monster ${event.packet.monsterId}," +
            " which is refused"
      }
    }
    reseatContainers(session, characterId)
  }

  /** Both stored containers back onto the screen, whatever the gesture that asked for them did. */
  private fun reseatContainers(session: SessionContext, characterId: Long) {
    characterStore.getCharacter(characterId)?.let { fresh ->
      session.sendContainer(PokemonContainer.PARTY, fresh.pokemon)
      session.sendContainer(PokemonContainer.PC, fresh.pcStorage)
    }
  }

  /**
   * The engine spent or earned cash — a mart purchase or sale through the engine's own shop, a
   * script's reward — against a wallet this session keeps as a display of ours.
   *
   * Applied as a delta on the balance the store holds, inside the store's own update: earnings and
   * spends from two places at once both have to land, and a wallet total worked out here from a
   * balance read a moment ago undoes whatever was spent in between. Earnings are held to
   * [GrantBudget]; spends are not, and a spend the balance cannot cover is refused and corrected on
   * screen. The answering delta is what the display then shows.
   */
  suspend fun onMoneyDelta(event: PacketEvent<MoneyDeltaPacket>) {
    val session = event.session
    if (session.attributes[CLIENT_RUNS_SCRIPTS] != true) return
    val state = session.attributes[PLAYER_STATE] ?: return
    val characterId = state.characterId ?: return
    val msg = event.packet
    if (msg.delta == 0 || msg.delta !in -MONEY_MAX..MONEY_MAX) return
    if (!budget.allow(characterId, GrantBudget.Kind.MONEY, msg.delta)) return
    // Through the store's own delta, never a total computed from a balance read here first: a
    // stale total lands on top of whatever was spent in between and pays the spend back, which is
    // a free guild, a free mart run, and a wallet that grows by standing still.
    if (!characterStore.addMoney(characterId, msg.delta)) {
      log.warn { "Character $characterId reports spending ${-msg.delta} it does not have" }
      characterStore.getCharacter(characterId)?.let {
        session.send(LocalCharacterDeltaPacket(money = it.info.money))
      }
      return
    }
    val after = characterStore.getCharacter(characterId)?.info?.money ?: return
    log.info {
      "Character $characterId ${if (msg.delta < 0) "spent" else "earned"} ${
        if (msg.delta < 0) -msg.delta else msg.delta
      }, now $after"
    }
    session.send(LocalCharacterDeltaPacket(money = after))
  }

  /**
   * A local script's `GivePokemon` succeeded, and the engine's party already carries the monster.
   * Grant the same into the character's own party — the one battles and wild encounters are decided
   * from, so a starter granted only inside the engine left grass that never rolled an encounter.
   * Rolled like a wild monster: IVs and nature from the RNG, moves from the learnset.
   */
  suspend fun onScriptGrant(event: PacketEvent<ScriptGrantPacket>) {
    val session = event.session
    if (session.attributes[CLIENT_RUNS_SCRIPTS] != true) return
    val state = session.attributes[PLAYER_STATE] ?: return
    val characterId = state.characterId ?: return
    val msg = event.packet
    if (msg.level !in 1..100) return
    if (!budget.allow(characterId, GrantBudget.Kind.MONSTERS, 1) ||
        !budget.allow(characterId, GrantBudget.Kind.MONSTERS_HOURLY, 1)) {
      // The report is the only place this monster exists, so a refusal is a monster the player
      // caught and will not find. Said out loud rather than dropped in silence.
      violations.record(
          characterId,
          ViolationLog.Kind.PAST_ALLOWANCE,
          "is past its monster allowance; the grant of dex ${msg.dexId} lv ${msg.level} was" +
              " refused")
      return
    }
    // What the client sends about the individual is a **name** for the capture, not the capture.
    // [ReportedIndividual] carries the whole reasoning: the personality value, the six IVs and the
    // shiny answer are derived from that name, this character, the species and the server's own
    // secret, so a report still says which catch it is talking about and no longer says what was
    // caught. The same name always derives the same monster, which is what the duplicate check
    // below relies on.
    val rolled =
        if (msg.seed != 0) reportedIndividual.forToken(characterId, msg.dexId, msg.seed) else null
    // A report of an individual the character already owns is the same catch told twice, not a
    // second monster: the engine rolls a fresh personality per capture, so a matching seed on a
    // matching species is a duplicate report (a client whose box sync re-swept an unanswered
    // grant did exactly that, one copy per following battle). Refuse it and put the containers
    // back on screen so the reporter converges on the row that already exists.
    if (rolled != null) {
      val stored = characterStore.getCharacter(characterId)
      val twin =
          (stored?.pokemon.orEmpty() + stored?.pcStorage.orEmpty() + stored?.daycare.orEmpty())
              .firstOrNull { it.seed == rolled.seed && it.dexId == msg.dexId }
      if (twin != null) {
        log.warn {
          "char=$characterId re-reported the grant of dex ${msg.dexId} seed ${msg.seed}" +
              " (already monster ${twin.id}); refused"
        }
        session.sendContainer(
            twin.container,
            when (twin.container) {
              PokemonContainer.PC -> stored?.pcStorage
              PokemonContainer.DAYCARE -> stored?.daycare
              else -> stored?.pokemon
            }.orEmpty())
        return
      }
    }
    // Shininess used to be the client's word, and there was no way to check it: the engine rolls
    // it from the personality it is reporting and a trainer id that never reaches this record. Now
    // it is not a word at all, it is the server's own draw from the derivation above, at the odds
    // the games have always used. So a shiny that gets here is a real one and is never downgraded.
    //
    // The count is still kept, because the derivation leaves one way to hunt: take a monster, look
    // at it, release it, report a different name. That costs a slot from the monster allowance
    // every time, which is what makes it slow, and it leaves this trail, which is what makes it
    // visible.
    val shiny = rolled?.isShiny == true
    if (shiny && !budget.allow(characterId, GrantBudget.Kind.SHINY, 1)) {
      violations.record(
          characterId,
          ViolationLog.Kind.PAST_ALLOWANCE,
          "has been handed more shinies than an hour of luck gives (dex ${msg.dexId})")
    }
    val moves = learnsets.initialMoveset(msg.dexId, msg.level).ifEmpty { listOf(TACKLE_ID) }
    val container = if (msg.container == 0) PokemonContainer.PC else PokemonContainer.PARTY
    /*
     * A static site's Pokemon, taken by a character whose story came out of a save file that
     * nobody has replayed, carries the same mark that file's own monsters do.
     *
     * The gap it closes: only the MONSTERS an import brings are marked. Its badges, story flags and
     * Pokedex cross clean, and badges are read here to decide whether a field move may be used --
     * so a half-finished save, eight badges and an uncaught Heatran, would have handed its holder a
     * legendary caught ONLINE, unmarked, and sellable. A finished save cannot do it: its sites are
     * already spent. This is the one road left, and it is one condition wide.
     *
     * The cost is stated rather than hidden: an honest player who came online from their own
     * offline game pays it too, on this one catch, until the play behind their import is replayed
     * -- and a verified import is not marked at all, so the honest road out exists and is the same
     * one the monsters take.
     */
    val fromStaticSite = staticEncounters.claimStaticCatch(characterId, msg.dexId)
    val unearned = fromStaticSite && standsOnUnverifiedImport(characterId)
    if (unearned) {
      log.info {
        "char=$characterId took a static site's dex ${msg.dexId} while standing on an import" +
            " nobody has replayed; it carries the offline mark"
      }
    }
    val granted =
        storyPlayerService.givePokemon(
            session,
            state,
            msg.dexId,
            msg.level,
            moves,
            StoryPlayerService.Grant(
                msg.nickname.trim().take(10),
                msg.hp,
                container,
                msg.slot,
                // A name of zero is a report with no capture behind it, and the ordinary wild
                // roll stands. Anything else is the individual derived above.
                rolled?.let { StoryPlayerService.Individual(it.seed, it.ivBits, shiny) },
                offlineOrigin = unearned,
            ))
    if (granted == null) {
      log.warn {
        "Character ${state.characterId} claims a scripted grant of dex ${msg.dexId}" +
            " lv ${msg.level} that could not be granted"
      }
    } else {
      log.info {
        "Character ${state.characterId} was granted dex ${msg.dexId} lv ${msg.level} by a script"
      }
      // Said at the moment it happens, so the trade window is never where a player finds out.
      if (unearned) session.send(notice(staticSiteMarkedNotice(granted)))
    }
  }

  /**
   * Is this character's story one it brought in from a file, and has nobody replayed the play
   * behind it?
   *
   * The newest import that has not been rolled back is what the character IS: an import replaces
   * the whole of it at once, so the badges and flags standing today are that file's. A verified one
   * is honest play this server checked frame by frame ([ReplayVerdict.VERIFIED]), and there is
   * nothing to hold against it; anything else -- held, refused, never asked about, or a server with
   * no worker at all -- has not been checked, which is the state every import lands in.
   */
  private suspend fun standsOnUnverifiedImport(characterId: Long): Boolean {
    val newest = importRecords.newestStanding(characterId) ?: return false
    return newest.replayVerdict != ReplayVerdict.VERIFIED.name
  }
}

// The fallback a species with no learnset entry can still attack with.
private const val TACKLE_ID = 33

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
