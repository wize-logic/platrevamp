package de.fiereu.platrevamp.server.game.services

import de.fiereu.network.SessionContext
import de.fiereu.platrevamp.maps.NpcDef
import de.fiereu.platrevamp.server.game.battle.BattleInstance
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.session.PLAYER_STATE
import de.fiereu.platrevamp.server.game.session.PlayerState
import de.fiereu.platrevamp.server.game.storage.CharacterStore
import io.github.oshai.kotlinlogging.KotlinLogging
import java.util.concurrent.ConcurrentHashMap
import javax.inject.Inject
import javax.inject.Singleton
import kotlinx.coroutines.ExperimentalCoroutinesApi

private val log = KotlinLogging.logger {}

/**
 * The wild fights HeartGold stages by script: the Red Gyarados, the Lapras under Union Cave, the
 * three Electrodes, the birds, Mewtwo, the Hoenn trio, Suicune -- a person whose script leads up to
 * a `WildBattle` and sets the person's own flag once it is won.
 *
 * A battle is this server's to deal and never the client's to stage, so the porter's fold ends
 * every such scene on the fight's doorstep and the codegen marks the person
 * `static:<species>:<level>` ([PortedTerrainParser]). The press arrives here like any press on a
 * ported person; the fight is a wild battle at the script's own species and level, catchable and
 * escapable as the source's is; and once it is won, or the Pokemon caught, the site is hidden for
 * this character -- the npc's own hide flag, one of the character's story flags -- and taken off
 * the map. The client hides its copy behind a flag of the porter's static band when it sees the
 * same end (platrevamp_static.c), so the two sides agree without a word between them. A lost or fled
 * fight leaves the Pokemon where it stands, which is what the source does for all but the fleeing
 * beasts.
 */
@Singleton
class StaticEncounterService
@Inject
constructor(
    private val npcService: NpcService,
    private val battleService: BattleService,
    private val characterStore: CharacterStore,
) {
  /** A site fight the server dealt: the instance, the person, and where they stand. */
  internal class Running(
      val battle: BattleInstance,
      val session: SessionContext,
      val npc: NpcDef,
      val regionId: Int,
      val bankId: Int,
      val mapId: Int,
  )

  /** The site fights running, by character; a test reads one to end it. */
  internal val running = ConcurrentHashMap<Long, Running>()

  /**
   * The press on a static site. Answers whether the npc was one; a site already won by this
   * character, or a character already fighting, is answered with nothing.
   */
  @OptIn(ExperimentalCoroutinesApi::class)
  fun challenge(
      session: SessionContext,
      state: PlayerState,
      npc: NpcDef,
      regionId: Int,
      bankId: Int,
      mapId: Int,
  ): Boolean {
    val site = siteOf(npc.script) ?: return false
    val charId = state.characterId ?: return true
    if (battleService.inBattle(charId)) return true
    if (npc.hideFlag.isNotEmpty() &&
        characterStore.getCharacter(charId)?.storyFlags?.contains(npc.hideFlag) == true) {
      log.info { "char=$charId presses a static site already won (${npc.hideFlag})" }
      return true
    }
    val (dexId, level) = site
    val battle = battleService.startStaticBattle(session, dexId, level)
    if (battle == null) {
      log.warn { "char=$charId presses a static site and no fight would start: ${npc.script}" }
      return true
    }
    log.info {
      "char=$charId fights the static site at (${npc.x}, ${npc.y}) on $regionId:$bankId:$mapId:" +
          " species $dexId level $level"
    }
    val run = Running(battle, session, npc, regionId, bankId, mapId)
    running[charId] = run
    // A wild fight is fought on the client's engine and the instance here only ever hears RUN
    // at the end of one, so a win arrives as [onWon] before that RUN; a catch is this server's
    // own doing and ends the instance CAUGHT. Both hide the site; anything else leaves it.
    battle.completion.invokeOnCompletion { cause ->
      running.remove(charId)
      if (cause != null) return@invokeOnCompletion
      val result = battle.completion.getCompleted()
      if (result == BattleResult.VICTORY || result == BattleResult.CAUGHT) {
        markDone(charId, run, result.name)
      } else {
        log.info { "char=$charId ends the static site's fight $result" }
      }
    }
    return true
  }

  /**
   * The client says the site's fight ended won, or with the Pokemon caught, on its engine. Only a
   * fight this server dealt and has not seen end counts; the packet names no site, the record does.
   */
  fun onWon(session: SessionContext) {
    val state = session.attributes[PLAYER_STATE] ?: return
    val charId = state.characterId ?: return
    val run = running[charId]
    if (run == null) {
      log.info { "char=$charId reports a static site won with no fight of theirs dealt" }
      return
    }
    markDone(charId, run, "won on the client")
  }

  private fun markDone(charId: Long, run: Running, how: String) {
    val npc = run.npc
    val already =
        npc.hideFlag.isNotEmpty() &&
            characterStore.getCharacter(charId)?.storyFlags?.contains(npc.hideFlag) == true
    if (already) return
    if (npc.hideFlag.isNotEmpty()) characterStore.setStoryFlag(charId, npc.hideFlag)
    npcService.despawnNpc(run.session, run.regionId, run.bankId, run.mapId, npc.entityIdx)
    log.info { "char=$charId ends the static site's fight $how; ${npc.hideFlag} is set" }
  }

  companion object {
    /** The codegen's mark on a static site's script: `static:<species>:<level>`. */
    const val MARK = "static:"

    /** The species and level a mark names, or null for a script that is not one. */
    fun siteOf(script: String): Pair<Int, Int>? {
      if (!script.startsWith(MARK)) return null
      val parts = script.removePrefix(MARK).split(':')
      if (parts.size != 2) return null
      val dexId = parts[0].toIntOrNull() ?: return null
      val level = parts[1].toIntOrNull() ?: return null
      return dexId to level
    }
  }
}
