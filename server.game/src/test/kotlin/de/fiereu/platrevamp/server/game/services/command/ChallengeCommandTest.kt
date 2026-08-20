package de.fiereu.platrevamp.server.game.services.command

import de.fiereu.platrevamp.common.Pokemon
import de.fiereu.platrevamp.common.PokemonMove
import de.fiereu.platrevamp.common.enums.CharacterGender
import de.fiereu.platrevamp.common.enums.EVs
import de.fiereu.platrevamp.common.enums.IVs
import de.fiereu.platrevamp.common.enums.PokemonContainer
import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.items.ItemRegistry
import de.fiereu.platrevamp.maps.MapManager
import de.fiereu.platrevamp.moves.MoveRegistry
import de.fiereu.platrevamp.net.game.packets.ChatMessagePacket
import de.fiereu.platrevamp.net.game.packets.battle.BattleFieldStatePacket
import de.fiereu.platrevamp.pokemon.LearnsetRegistry
import de.fiereu.platrevamp.pokemon.SpeciesRegistry
import de.fiereu.platrevamp.server.game.battle.BattlePacketEmitter
import de.fiereu.platrevamp.server.game.battle.BattleRegistry
import de.fiereu.platrevamp.server.game.battle.BattleRewards
import de.fiereu.platrevamp.server.game.battle.MoveLearner
import de.fiereu.platrevamp.server.game.battle.TurnEngine
import de.fiereu.platrevamp.server.game.battle.WildMonFactory
import de.fiereu.platrevamp.server.game.services.BattleService
import de.fiereu.platrevamp.server.game.session.SessionRegistry
import de.fiereu.platrevamp.server.game.storage.CharacterStore
import de.fiereu.platrevamp.server.game.storage.EntityIdService
import de.fiereu.platrevamp.server.game.testsupport.FakeCharacterRepository
import de.fiereu.platrevamp.server.game.testsupport.FakeSession
import de.fiereu.platrevamp.server.game.testsupport.blackoutService
import de.fiereu.platrevamp.server.game.testsupport.scriptRunner
import de.fiereu.platrevamp.server.game.world.interest.InterestManager
import de.fiereu.platrevamp.trainer.TrainerRegistry
import de.fiereu.platrevamp.typechart.TypeChart
import io.kotest.core.spec.style.FunSpec
import io.kotest.matchers.collections.shouldNotBeEmpty
import io.kotest.matchers.nulls.shouldBeNull
import io.kotest.matchers.nulls.shouldNotBeNull
import io.kotest.matchers.shouldBe
import io.kotest.matchers.string.shouldContain
import java.time.LocalDateTime
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.ExperimentalCoroutinesApi
import kotlinx.coroutines.test.runTest

private const val TACKLE: Short = 33

private fun starter(ownerId: Long): Pokemon =
    Pokemon(
        id = EntityIdService().newMonsterId(),
        ownerId = ownerId,
        container = PokemonContainer.PARTY,
        containerSlot = 0,
        dexId = 1,
        seed = 0,
        ot = "Ash",
        nickname = "",
        level = 50,
        hp = 999,
        xp = 0,
        eVs = EVs(),
        iVs = IVs(),
        moves =
            listOf(
                PokemonMove(TACKLE, 35), PokemonMove(0, 0), PokemonMove(0, 0), PokemonMove(0, 0)),
        isShiny = false,
        hasHiddenAbility = false,
        isAlpha = false,
        isSecret = false,
        isFatefulEncounter = false,
        isRaidEncounter = false,
        caughtAt = LocalDateTime.now(),
    )

private class ChallengeFixture(scope: CoroutineScope) {
  val repo = FakeCharacterRepository()
  val store = CharacterStore(repo, EntityIdService(), scope)
  val sessions = SessionRegistry()
  val interestManager = InterestManager()
  val registry = BattleRegistry()
  val mapManager = MapManager()
  val battles: BattleService =
      BattleService(
          characterStore = store,
          battles = registry,
          engine = TurnEngine(MoveRegistry(), TypeChart()),
          wildMons =
              WildMonFactory(
                  SpeciesRegistry(), MoveRegistry(), LearnsetRegistry(), EntityIdService()),
          emitter = BattlePacketEmitter(interestManager),
          rewards = BattleRewards(),
          moveLearner = MoveLearner(LearnsetRegistry(), MoveRegistry()),
          interestManager = interestManager,
          speciesRegistry = SpeciesRegistry(),
          moveRegistry = MoveRegistry(),
          trainers = TrainerRegistry(),
          items = ItemRegistry(),
          blackout =
              blackoutService(store) { scriptRunner(store, mapManager, interestManager, battles) },
      )
  val command = ChallengeCommand(battles, sessions, store)

  suspend fun seated(name: String, userId: Int): Pair<FakeSession, Long> {
    val created = store.createCharacter(userId, name, CharacterGender.MALE, Region.HOENN)
    store.addPokemon(created.info.id, starter(created.info.id))
    val session = FakeSession(created.info.id)
    sessions.bindCharacter(session, created.info.id)
    return session to created.info.id
  }
}

private fun FakeSession.replies() = sent.filterIsInstance<ChatMessagePacket>().map { it.message }

@OptIn(ExperimentalCoroutinesApi::class)
class ChallengeCommandTest :
    FunSpec({
      test("a challenge on the same map starts the fight") {
        runTest {
          val fx = ChallengeFixture(backgroundScope)
          val (ash, ashId) = fx.seated("Ash", 1)
          val (misty, mistyId) = fx.seated("Misty", 2)
          val service = ChatCommandService(fx.store, setOf(fx.command))

          service.tryHandle(ash, "/challenge Misty") shouldBe true

          fx.registry.byChar(ashId).shouldNotBeNull()
          fx.registry.byChar(mistyId).shouldNotBeNull()
          ash.sent.filterIsInstance<BattleFieldStatePacket>().shouldNotBeEmpty()
          misty.sent.filterIsInstance<BattleFieldStatePacket>().shouldNotBeEmpty()
        }
      }

      test("a missing player is refused") {
        runTest {
          val fx = ChallengeFixture(backgroundScope)
          val (ash, ashId) = fx.seated("Ash", 1)
          val service = ChatCommandService(fx.store, setOf(fx.command))

          service.tryHandle(ash, "/challenge Nobody") shouldBe true

          fx.registry.byChar(ashId).shouldBeNull()
          ash.replies().single() shouldContain "not in the world"
        }
      }

      test("a player on another map is too far") {
        runTest {
          val fx = ChallengeFixture(backgroundScope)
          val (ash, ashId) = fx.seated("Ash", 1)
          val created = fx.store.createCharacter(2, "Misty", CharacterGender.FEMALE, Region.HOENN)
          fx.store.addPokemon(created.info.id, starter(created.info.id))
          val misty = FakeSession(created.info.id, bankId = 50, mapId = 16)
          fx.sessions.bindCharacter(misty, created.info.id)
          val service = ChatCommandService(fx.store, setOf(fx.command))

          service.tryHandle(ash, "/challenge Misty") shouldBe true

          fx.registry.byChar(ashId).shouldBeNull()
          ash.replies().single() shouldContain "too far"
        }
      }
    })
