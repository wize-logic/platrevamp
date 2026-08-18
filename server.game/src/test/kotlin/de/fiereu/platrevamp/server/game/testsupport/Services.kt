package de.fiereu.platrevamp.server.game.testsupport

import de.fiereu.platrevamp.common.auth.SessionTokenVerifier
import de.fiereu.platrevamp.items.ItemRegistry
import de.fiereu.platrevamp.maps.MapManager
import de.fiereu.platrevamp.moves.MoveRegistry
import de.fiereu.platrevamp.pokemon.LearnsetRegistry
import de.fiereu.platrevamp.pokemon.SpeciesRegistry
import de.fiereu.platrevamp.server.game.battle.BattlePacketEmitter
import de.fiereu.platrevamp.server.game.battle.BattleRegistry
import de.fiereu.platrevamp.server.game.battle.BattleRewards
import de.fiereu.platrevamp.server.game.battle.MoveLearner
import de.fiereu.platrevamp.server.game.battle.TurnEngine
import de.fiereu.platrevamp.server.game.battle.WildMonFactory
import de.fiereu.platrevamp.server.game.script.ScriptRegistry
import de.fiereu.platrevamp.server.game.script.ScriptRunner
import de.fiereu.platrevamp.server.game.services.BattleService
import de.fiereu.platrevamp.server.game.services.BlackoutService
import de.fiereu.platrevamp.server.game.services.DialogService
import de.fiereu.platrevamp.server.game.services.EncounterService
import de.fiereu.platrevamp.server.game.services.GuildService
import de.fiereu.platrevamp.server.game.services.LoginService
import de.fiereu.platrevamp.server.game.services.MailService
import de.fiereu.platrevamp.server.game.services.MapEntryScripts
import de.fiereu.platrevamp.server.game.services.MapLoadService
import de.fiereu.platrevamp.server.game.services.MapScriptService
import de.fiereu.platrevamp.server.game.services.MovementService
import de.fiereu.platrevamp.server.game.services.MultiplayerService
import de.fiereu.platrevamp.server.game.services.NpcService
import de.fiereu.platrevamp.server.game.services.PresenceService
import de.fiereu.platrevamp.server.game.services.ScriptMovementService
import de.fiereu.platrevamp.server.game.services.ScriptWarpService
import de.fiereu.platrevamp.server.game.services.ShopService
import de.fiereu.platrevamp.server.game.services.SocialService
import de.fiereu.platrevamp.server.game.services.StoryPlayerService
import de.fiereu.platrevamp.server.game.services.StoryService
import de.fiereu.platrevamp.server.game.services.WarpService
import de.fiereu.platrevamp.server.game.services.WorldStateService
import de.fiereu.platrevamp.server.game.session.SessionRegistry
import de.fiereu.platrevamp.server.game.storage.CharacterStore
import de.fiereu.platrevamp.server.game.storage.EntityIdService
import de.fiereu.platrevamp.server.game.storage.GuildStore
import de.fiereu.platrevamp.server.game.storage.MailStore
import de.fiereu.platrevamp.server.game.storage.SocialStore
import de.fiereu.platrevamp.server.game.world.interest.InterestManager
import de.fiereu.platrevamp.server.game.world.interest.PassThroughInterestPolicy
import de.fiereu.platrevamp.trainer.TrainerRegistry
import de.fiereu.platrevamp.typechart.TypeChart
import javax.inject.Provider

/**
 * A real [MovementService] with every collaborator built for real, since none of them are worth
 * faking. Pass a [mapManager] that already holds the maps the test walks on.
 */
fun movementService(
    store: CharacterStore,
    mapManager: MapManager = MapManager(),
): MovementService {
  val mapLoad = MapLoadService(mapManager)
  val interest = InterestManager()
  val presence = PresenceService(interest, PassThroughInterestPolicy(), mapLoad, store)
  val npcs = NpcService(mapManager, store)
  val story = StoryService(store)
  val battles = battleService(store, interest, mapManager)
  val entryScripts = MapEntryScripts(ScriptRegistry(emptyMap()), story)
  return MovementService(
      WarpService(mapLoad, mapManager, store, presence),
      mapLoad,
      npcs,
      presence,
      mapManager,
      store,
      EncounterService(store, battles),
      MapScriptService(
          entryScripts,
          scriptRunner(store, mapManager, interest, battles),
          blackoutService(store) { scriptRunner(store, mapManager, interest, battles) },
      ),
  )
}

/**
 * A real [LoginService], with every collaborator built for real. The character-list and
 * character-creation handlers touch only the store and the session, so nothing here is faked; the
 * token secret is any non-empty one, since a join is not what this builds.
 */
fun loginService(
    store: CharacterStore,
    mapManager: MapManager = MapManager(),
): LoginService {
  val mapLoad = MapLoadService(mapManager)
  val interest = InterestManager()
  val presence = PresenceService(interest, PassThroughInterestPolicy(), mapLoad, store)
  val sessions = SessionRegistry()
  val story = StoryService(store)
  return LoginService(
      mapLoad,
      NpcService(mapManager, store),
      MultiplayerService(sessions),
      SocialService(SocialStore(), sessions, store),
      GuildService(GuildStore(), store, sessions),
      MailService(MailStore(), store, sessions),
      sessions,
      mapManager,
      store,
      presence,
      MapScriptService(
          MapEntryScripts(ScriptRegistry(emptyMap()), story),
          scriptRunner(store, mapManager, interest),
          blackoutService(store) { scriptRunner(store, mapManager, interest) },
      ),
      SessionTokenVerifier("a test secret".toByteArray()),
      WorldStateService(),
  )
}

/**
 * A real [BlackoutService]. The runner is passed as a factory because the script it launches can
 * start a battle, and the battle service that ends one holds this.
 */
fun blackoutService(store: CharacterStore, runner: () -> ScriptRunner): BlackoutService =
    BlackoutService(store, Provider { runner() })

/**
 * A real [ScriptRunner]. It launches on whatever scope the session carries under SCRIPT_SCOPE, so
 * put the test's own scope there to be able to step a script.
 */
fun scriptRunner(
    store: CharacterStore,
    mapManager: MapManager = MapManager(),
    interest: InterestManager = InterestManager(),
    battles: BattleService = battleService(store, interest),
): ScriptRunner {
  val mapLoad = MapLoadService(mapManager)
  val presence = PresenceService(interest, PassThroughInterestPolicy(), mapLoad, store)
  val npcs = NpcService(mapManager, store)
  val story = StoryService(store)
  val species = SpeciesRegistry()
  val moves = MoveRegistry()
  val wildMons = WildMonFactory(species, moves, LearnsetRegistry(), EntityIdService())
  val items = ItemRegistry()
  return ScriptRunner(
      DialogService(),
      story,
      ScriptMovementService(mapManager, npcs, store),
      ScriptWarpService(mapManager, mapLoad, store, presence),
      StoryPlayerService(store, wildMons, species, moves, items),
      battles,
      store,
      mapManager,
      MapEntryScripts(ScriptRegistry(emptyMap()), story),
      ShopService(store, items),
  )
}

private fun battleService(
    store: CharacterStore,
    interest: InterestManager,
    mapManager: MapManager = MapManager(),
): BattleService {
  val species = SpeciesRegistry()
  val moves = MoveRegistry()
  lateinit var battles: BattleService
  val blackout = blackoutService(store) { scriptRunner(store, mapManager, interest, battles) }
  battles =
      BattleService(
          characterStore = store,
          battles = BattleRegistry(),
          engine = TurnEngine(moves, TypeChart()),
          wildMons = WildMonFactory(species, moves, LearnsetRegistry(), EntityIdService()),
          emitter = BattlePacketEmitter(interest),
          rewards = BattleRewards(),
          moveLearner = MoveLearner(LearnsetRegistry(), moves),
          interestManager = interest,
          speciesRegistry = species,
          moveRegistry = moves,
          trainers = TrainerRegistry(),
          items = ItemRegistry(),
          blackout = blackout,
      )
  return battles
}
