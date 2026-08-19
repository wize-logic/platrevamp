package de.fiereu.platrevamp.server.game.script

import de.fiereu.platrevamp.common.enums.CharacterGender
import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.common.enums.TimeOfDay
import de.fiereu.platrevamp.maps.MapManager
import de.fiereu.platrevamp.net.game.packets.LocalPlayerStatePacket
import de.fiereu.platrevamp.net.game.packets.PokedexSpeciesUnlockPacket
import de.fiereu.platrevamp.server.game.script.generated.sinnoh.ValleyWindworksOutside_OnTransition
import de.fiereu.platrevamp.server.game.services.DialogService
import de.fiereu.platrevamp.server.game.services.NpcService
import de.fiereu.platrevamp.server.game.services.ScriptMovementService
import de.fiereu.platrevamp.server.game.services.StoryService
import de.fiereu.platrevamp.server.game.services.WorldStateService
import de.fiereu.platrevamp.server.game.storage.CharacterStore
import de.fiereu.platrevamp.server.game.storage.EntityIdService
import de.fiereu.platrevamp.server.game.testsupport.FakeCharacterRepository
import de.fiereu.platrevamp.server.game.testsupport.FakeSession
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars
import io.kotest.core.spec.style.FunSpec
import io.kotest.matchers.collections.shouldContain
import io.kotest.matchers.shouldBe
import java.time.Clock
import java.time.Instant
import java.time.ZoneOffset
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.ExperimentalCoroutinesApi
import kotlinx.coroutines.test.runTest

/**
 * The counters a story branches on. An empty save takes the "none of it" arm; these claims are
 * that a seen table, a badge count, the server clock and the game-completed flag pick the other
 * one.
 */
@OptIn(ExperimentalCoroutinesApi::class)
class StoryCountersTest :
    FunSpec({
      test("an empty save is zero seen, zero badges, no national dex, no league, not completed") {
        runTest {
          val ctx = context(this)
          ctx.localDexSeenCount() shouldBe 0
          ctx.isLocalDexCompleted() shouldBe false
          ctx.countBadgesAcquired() shouldBe 0
          ctx.isNationalDexEnabled() shouldBe false
          ctx.leagueVictories() shouldBe 0
          ctx.isGameCompleted() shouldBe false
        }
      }

      test("seeing a Sinnoh species counts; a national-only species does not") {
        runTest {
          val session = FakeSession(characterId = 0, regionId = 3)
          val (ctx, _) = contextWith(this, session)
          ctx.setSpeciesSeen(TURTWIG)
          ctx.localDexSeenCount() shouldBe 1
          ctx.setSpeciesSeen(MEWTWO)
          ctx.localDexSeenCount() shouldBe 1
          session.sent.filterIsInstance<PokedexSpeciesUnlockPacket>().map { it.speciesId } shouldBe
              listOf(TURTWIG.toShort(), MEWTWO.toShort())
        }
      }

      test("seeing every Sinnoh-dex species completes the local dex") {
        runTest {
          val ctx = context(this)
          for (species in SinnohDex.localSpecies()) {
            ctx.setSpeciesSeen(species)
          }
          ctx.localDexSeenCount() shouldBe SinnohDex.LOCAL_GOAL
          ctx.isLocalDexCompleted() shouldBe true
        }
      }

      test("the player-state burst carries the seen list") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val charId =
              store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH).info.id
          val session = FakeSession(characterId = charId, regionId = 3)
          val ctx = contextFor(store, session)
          ctx.setSpeciesSeen(TURTWIG)
          WorldStateService().send(session, store.getCharacter(charId)!!)
          session.sent.filterIsInstance<LocalPlayerStatePacket>().last().pokedexSeen shouldContain
              TURTWIG.toShort()
        }
      }

      test("a badge increments the count the president reads") {
        runTest {
          val ctx = context(this)
          ctx.countBadgesAcquired() shouldBe 0
          ctx.giveBadge(Badge.COAL)
          ctx.countBadgesAcquired() shouldBe 1
        }
      }

      test("Friday after the building is cleared shows the Drifloon") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val charId =
              store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH).info.id
          val story = StoryService(store)
          story.setVar(charId, SinnohVars.VAR_VALLEY_WINDWORKS_STATE, 2)
          val friday = FakeSession(characterId = charId, regionId = 3)
          ValleyWindworksOutside_OnTransition.run(contextFor(store, friday, FRIDAY_NOON))
          story.isFlagSet(charId, SinnohFlags.FLAG_HIDE_VALLEY_WINDWORKS_OUTSIDE_DRIFLOON) shouldBe
              false
        }
      }

      test("a weekday keeps the Drifloon hidden") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val charId =
              store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH).info.id
          StoryService(store).setVar(charId, SinnohVars.VAR_VALLEY_WINDWORKS_STATE, 2)
          val thursday = FakeSession(characterId = charId, regionId = 3)
          ValleyWindworksOutside_OnTransition.run(contextFor(store, thursday, THURSDAY_NOON))
          StoryService(store)
              .isFlagSet(charId, SinnohFlags.FLAG_HIDE_VALLEY_WINDWORKS_OUTSIDE_DRIFLOON) shouldBe
              true
        }
      }

      test("the server clock names morning, night and Friday") {
        runTest {
          context(this, morningClock()).timeOfDay() shouldBe TimeOfDay.MORNING
          context(this, nightClock()).timeOfDay() shouldBe TimeOfDay.NIGHT
          context(this, FRIDAY_NOON).dayOfWeek() shouldBe Weekday.FRIDAY
        }
      }

      test("the game-completed flag is the CheckGameCompleted accessor") {
        runTest {
          val ctx = context(this)
          ctx.isGameCompleted() shouldBe false
          ctx.setFlag(SinnohFlags.FLAG_GAME_COMPLETED)
          ctx.isGameCompleted() shouldBe true
        }
      }

      test("Oak's national-dex flag is SetNationalDexEnabled") {
        runTest {
          val ctx = context(this)
          ctx.isNationalDexEnabled() shouldBe false
          ctx.setNationalDexEnabled()
          ctx.isNationalDexEnabled() shouldBe true
        }
      }
    })

private suspend fun context(scope: CoroutineScope, clock: Clock = Clock.systemUTC()): ScriptContext {
  val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), scope)
  val charId = store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH).info.id
  return contextFor(store, FakeSession(characterId = charId, regionId = 3), clock)
}

private suspend fun contextWith(
    scope: CoroutineScope,
    session: FakeSession,
    clock: Clock = Clock.systemUTC(),
): Pair<ScriptContext, CharacterStore> {
  val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), scope)
  val charId = store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH).info.id
  session.state().characterId = charId
  return contextFor(store, session, clock) to store
}

private fun contextFor(
    store: CharacterStore,
    session: FakeSession,
    clock: Clock = Clock.systemUTC(),
): ScriptContext {
  val maps = MapManager()
  return ScriptContext(
      session,
      session.state(),
      entityId = -1,
      DialogService(),
      StoryService(store),
      ScriptMovementService(maps, NpcService(maps, store), store),
      characters = store,
      clock = clock,
  )
}

private const val TURTWIG = 387
private const val MEWTWO = 150

/** 2026-08-21 is a Friday. */
private val FRIDAY_NOON: Clock = Clock.fixed(Instant.parse("2026-08-21T12:00:00Z"), ZoneOffset.UTC)

/** 2026-08-20 is a Thursday. */
private val THURSDAY_NOON: Clock =
    Clock.fixed(Instant.parse("2026-08-20T12:00:00Z"), ZoneOffset.UTC)

private fun morningClock(): Clock =
    Clock.fixed(Instant.parse("2026-08-21T05:00:00Z"), ZoneOffset.UTC)

private fun nightClock(): Clock =
    Clock.fixed(Instant.parse("2026-08-21T21:00:00Z"), ZoneOffset.UTC)
