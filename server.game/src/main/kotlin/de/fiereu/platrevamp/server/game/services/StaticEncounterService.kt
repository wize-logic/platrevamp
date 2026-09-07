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
 * The wild fights a script stages, in both cartridges.
 *
 * HeartGold's are the Red Gyarados, the Lapras under Union Cave, the three Electrodes, the birds,
 * Mewtwo, the Hoenn trio and Suicune; this game's own are the lake trio, the creation trio,
 * Heatran, Regigigas, Darkrai, the Regis, the Valley Windworks Drifloon, the Old Chateau's Rotom
 * and the Hallowed Tower's Spiritomb. Each is a person or a sign whose script leads up to a wild
 * battle and sets the game's own flag once it is won.
 *
 * A battle is this server's to deal and never the client's to compute. On a ported map the fold
 * ends the scene on the fight's doorstep; on this game's own maps the scene is the engine's and the
 * client asks across at the command that would have computed the battle. Either way the codegen
 * marks the person or the sign `static:<species>:<level>` ([PortedTerrainParser],
 * [PlatinumNdsParser]) -- or the MAP, for the two of this game's whose scene nobody on the map
 * stands for; the press arrives here like any other; and the fight is a wild battle at the script's
 * own species and level, catchable and escapable as the source's is.
 *
 * Once it is won, or the Pokemon caught, a person is hidden for this character -- the npc's own
 * hide flag, one of the character's story flags -- and taken off the map, and the client hides its
 * copy when it sees the same end (platrevamp_static.c), so the two sides agree without a word between
 * them. A sign has nothing to hide here: its scene is the client's own and the flags that scene
 * sets are the record. A lost or fled fight leaves the Pokemon where it stands, which is what both
 * sources do for all but the fleeing beasts.
 */
@Singleton
class StaticEncounterService
@Inject
constructor(
    private val npcService: NpcService,
    private val battleService: BattleService,
    private val characterStore: CharacterStore,
) {
  /**
   * A site fight the server dealt: the instance, the person, and where they stand. [npc] is null
   * for a site that is scenery rather than a person -- the orbs on the Spear Pillar, the Old
   * Chateau's television, the Hallowed Tower -- which has no hide flag here and nothing to despawn.
   */
  internal class Running(
      val battle: BattleInstance,
      val session: SessionContext,
      val npc: NpcDef?,
      val regionId: Int,
      val bankId: Int,
      val mapId: Int,
      val dexId: Int,
  )

  /** The site fights running, by character; a test reads one to end it. */
  internal val running = ConcurrentHashMap<Long, Running>()

  /**
   * A site's Pokemon this character is fighting for, held until the grant that reports catching it.
   *
   * The catch itself never arrives here: the ball is thrown on the client's engine and the monster
   * reaches this server as an ordinary grant report ([LocalScriptService]), which names a species
   * and a level and nothing about where it came from. This is the other half of that sentence, and
   * it exists so one door can ask whether a catch was one of these -- see [claimStaticCatch].
   *
   * Set when the fight is dealt rather than when it ends, because the two arrive in either order:
   * the grant is the client's word and the instance ending is this server's own, and neither waits
   * for the other.
   */
  internal class Claim(val dexId: Int, val at: Long = System.currentTimeMillis())

  /**
   * The claims standing, by character. Internal for the same reason [running] is: a test sets one.
   */
  internal val claims = ConcurrentHashMap<Long, Claim>()

  /**
   * Was this character's catch of [dexId] the one from a static site? True once per fight, and then
   * the claim is spent.
   *
   * WHAT IT IS FOR. Everything an import brings except the monsters crosses unmarked -- badges,
   * story flags, the Pokedex -- and badges open real map here. So a save carrying eight badges and
   * an uncaught Heatran hands its holder a legendary they can catch ONLINE, where nothing marks it
   * and the market takes it. A save whose story is finished is no use for that: its sites are spent
   * and [deal] turns them away. The half-finished one is the whole of the hole, and this is the
   * question that closes it.
   *
   * The species has to match: a claim is spent by the catch it was made for, never by the next
   * Bidoof. A fight that ended any other way clears it, and one nobody ever finished ages out, so a
   * claim can only ever mark the catch it belongs to.
   */
  fun claimStaticCatch(charId: Long, dexId: Int, now: Long = System.currentTimeMillis()): Boolean {
    val claim = claims[charId] ?: return false
    if (now - claim.at > CLAIM_WINDOW_MS) {
      claims.remove(charId)
      return false
    }
    if (claim.dexId != dexId) return false
    claims.remove(charId)
    return true
  }

  /**
   * The press on a static site. Answers whether the npc was one; a site already won by this
   * character, or a character already fighting, is answered with nothing.
   */
  fun challenge(
      session: SessionContext,
      state: PlayerState,
      npc: NpcDef,
      regionId: Int,
      bankId: Int,
      mapId: Int,
  ): Boolean = deal(session, state, npc.script, npc, regionId, bankId, mapId)

  /**
   * The press on a site that is not a person: a sign, or the map itself.
   *
   * A bg event carries the same mark a person does -- the orbs on the Spear Pillar, the Old
   * Chateau's television, the Hallowed Tower. A map carries one when its scripts stage a fight that
   * neither a person nor a sign on it carries, which is the Hall of Origin's Arceus (a coord event
   * the player walks onto) and the Distortion World's Giratina (a map with no event table at all).
   * Either way the only difference from a person is that there is nothing to hide: the scene is the
   * client's own, its script sets the game's own flags on a win, and those flags are the record.
   */
  fun challengeScenery(
      session: SessionContext,
      state: PlayerState,
      script: String,
      regionId: Int,
      bankId: Int,
      mapId: Int,
  ): Boolean = deal(session, state, script, null, regionId, bankId, mapId)

  @OptIn(ExperimentalCoroutinesApi::class)
  private fun deal(
      session: SessionContext,
      state: PlayerState,
      script: String,
      npc: NpcDef?,
      regionId: Int,
      bankId: Int,
      mapId: Int,
  ): Boolean {
    val site = siteOf(script) ?: return false
    val charId = state.characterId ?: return true
    if (battleService.inBattle(charId)) return true
    val hideFlag = npc?.hideFlag.orEmpty()
    if (hideFlag.isNotEmpty() &&
        characterStore.getCharacter(charId)?.storyFlags?.contains(hideFlag) == true) {
      log.info { "char=$charId presses a static site already won ($hideFlag)" }
      return true
    }
    val (dexId, level) = site
    val battle = battleService.startStaticBattle(session, dexId, level)
    if (battle == null) {
      log.warn { "char=$charId presses a static site and no fight would start: $script" }
      return true
    }
    log.info {
      "char=$charId fights the static site on $regionId:$bankId:$mapId: species $dexId level $level"
    }
    val run = Running(battle, session, npc, regionId, bankId, mapId, dexId)
    running[charId] = run
    claims[charId] = Claim(dexId)
    // A wild fight is fought on the client's engine and the instance here only ever hears RUN
    // at the end of one, so a win arrives as [onWon] before that RUN; a catch is this server's
    // own doing and ends the instance CAUGHT. Both hide the site; anything else leaves it.
    battle.completion.invokeOnCompletion { cause ->
      running.remove(charId)
      if (cause != null) return@invokeOnCompletion
      val result = battle.completion.getCompleted()
      // The claim outlives a catch and dies with anything else. A fight that was won, fled or lost
      // put no monster in a ball, so nothing after it is a static site's catch.
      if (result == BattleResult.CAUGHT) {
        claims[charId] = Claim(run.dexId)
      } else {
        claims.remove(charId)
      }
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
    if (npc == null || npc.hideFlag.isEmpty()) {
      log.info { "char=$charId ends the static site's fight $how" }
      return
    }
    if (characterStore.getCharacter(charId)?.storyFlags?.contains(npc.hideFlag) == true) return
    characterStore.setStoryFlag(charId, npc.hideFlag)
    npcService.despawnNpc(run.session, run.regionId, run.bankId, run.mapId, npc.entityIdx)
    log.info { "char=$charId ends the static site's fight $how; ${npc.hideFlag} is set" }
  }

  companion object {
    /**
     * How long a claim stands. Generous, because it covers a whole wild fight and the report that
     * follows it, and bounded because a claim nobody spent must not still be standing when the same
     * species is caught somewhere else hours later.
     */
    const val CLAIM_WINDOW_MS = 30 * 60 * 1000L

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
