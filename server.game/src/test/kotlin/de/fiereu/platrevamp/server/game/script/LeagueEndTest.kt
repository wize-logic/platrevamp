package de.fiereu.platrevamp.server.game.script

import de.fiereu.platrevamp.common.Pokemon
import de.fiereu.platrevamp.common.enums.CharacterGender
import de.fiereu.platrevamp.common.enums.EVs
import de.fiereu.platrevamp.common.enums.IVs
import de.fiereu.platrevamp.common.enums.PokemonContainer
import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.items.ItemRegistry
import de.fiereu.platrevamp.maps.MapManager
import de.fiereu.platrevamp.moves.MoveRegistry
import de.fiereu.platrevamp.pokemon.LearnsetRegistry
import de.fiereu.platrevamp.pokemon.SpeciesRegistry
import de.fiereu.platrevamp.server.game.battle.WildMonFactory
import de.fiereu.platrevamp.server.game.script.generated.sinnoh.PokemonLeagueNorthPokecenter1F_OnTransition
import de.fiereu.platrevamp.server.game.services.DialogService
import de.fiereu.platrevamp.server.game.services.NpcService
import de.fiereu.platrevamp.server.game.services.ScriptMovementService
import de.fiereu.platrevamp.server.game.services.StoryPlayerService
import de.fiereu.platrevamp.server.game.services.StoryService
import de.fiereu.platrevamp.server.game.storage.CharacterStore
import de.fiereu.platrevamp.server.game.storage.EntityIdService
import de.fiereu.platrevamp.server.game.testsupport.FakeCharacterRepository
import de.fiereu.platrevamp.server.game.testsupport.FakeSession
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import io.kotest.core.spec.style.FunSpec
import io.kotest.matchers.shouldBe
import java.time.LocalDateTime
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.ExperimentalCoroutinesApi
import kotlinx.coroutines.test.runTest

/**
 * What "the end" writes, and that the League re-runs. `hasTwoAliveMons` is the double-battle
 * door, not the five rooms; `clearGame` is the morning after.
 */
@OptIn(ExperimentalCoroutinesApi::class)
class LeagueEndTest :
    FunSpec({
      test("an empty party is not two alive mons") {
        runTest {
          val ctx = context(this)
          ctx.hasTwoAliveMons() shouldBe false
        }
      }

      test("one living mon is not enough; a fainted partner does not count") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val charId =
              store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH).info.id
          store.addPokemon(charId, testMon(charId, slot = 0, hp = 20))
          store.addPokemon(charId, testMon(charId, slot = 1, hp = 0))
          val ctx = contextFor(store, FakeSession(characterId = charId, regionId = 3))
          ctx.hasTwoAliveMons() shouldBe false
        }
      }

      test("an egg does not count as alive") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val charId =
              store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH).info.id
          store.addPokemon(charId, testMon(charId, slot = 0, hp = 20))
          store.addPokemon(charId, testMon(charId, slot = 1, hp = 20, egg = true))
          val ctx = contextFor(store, FakeSession(characterId = charId, regionId = 3))
          ctx.hasTwoAliveMons() shouldBe false
        }
      }

      test("two living mons open the double-battle door") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val charId =
              store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH).info.id
          store.addPokemon(charId, testMon(charId, slot = 0, hp = 20))
          store.addPokemon(charId, testMon(charId, slot = 1, hp = 12))
          val ctx = contextFor(store, FakeSession(characterId = charId, regionId = 3))
          ctx.hasTwoAliveMons() shouldBe true
        }
      }

      test("clearGame sets completed, increments victories, opens the club and heals") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val charId =
              store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH).info.id
          store.addPokemon(charId, testMon(charId, slot = 0, hp = 0))
          val session = FakeSession(characterId = charId, regionId = 3)
          val ctx = contextFor(store, session)
          ctx.isGameCompleted() shouldBe false
          ctx.leagueVictories() shouldBe 0
          ctx.clearGame()
          ctx.isGameCompleted() shouldBe true
          ctx.leagueVictories() shouldBe 1
          ctx.isFlagSet(SinnohFlags.FLAG_COMMUNICATION_CLUB_ACCESSIBLE) shouldBe true
          store.getCharacter(charId)!!.pokemon.single().hp.toInt() shouldBe 20
          ctx.clearGame()
          ctx.leagueVictories() shouldBe 2
        }
      }

      test("entering the League Pokecenter resets the five rooms") {
        runTest {
          val ctx = context(this)
          ctx.setFlag(SinnohFlags.FLAG_DEFEATED_AARON)
          ctx.setFlag(SinnohFlags.FLAG_DEFEATED_BERTHA)
          ctx.setFlag(SinnohFlags.FLAG_DEFEATED_FLINT)
          ctx.setFlag(SinnohFlags.FLAG_DEFEATED_LUCIAN)
          PokemonLeagueNorthPokecenter1F_OnTransition.run(ctx)
          ctx.isFlagSet(SinnohFlags.FLAG_DEFEATED_AARON) shouldBe false
          ctx.isFlagSet(SinnohFlags.FLAG_DEFEATED_BERTHA) shouldBe false
          ctx.isFlagSet(SinnohFlags.FLAG_DEFEATED_FLINT) shouldBe false
          ctx.isFlagSet(SinnohFlags.FLAG_DEFEATED_LUCIAN) shouldBe false
          ctx.isFlagSet(SinnohFlags.FLAG_HIDE_POKEMON_LEAGUE_AARON_ROOM_ENTRANCE_DOOR) shouldBe true
          ctx.isFlagSet(SinnohFlags.FLAG_HIDE_POKEMON_LEAGUE_AARON_ROOM_EXIT_DOOR) shouldBe false
        }
      }
    })

private suspend fun context(scope: CoroutineScope): ScriptContext {
  val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), scope)
  val charId = store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH).info.id
  return contextFor(store, FakeSession(characterId = charId, regionId = 3))
}

private fun contextFor(store: CharacterStore, session: FakeSession): ScriptContext {
  val maps = MapManager()
  val species = SpeciesRegistry()
  val moves = MoveRegistry()
  return ScriptContext(
      session,
      session.state(),
      entityId = -1,
      DialogService(),
      StoryService(store),
      ScriptMovementService(maps, NpcService(maps, store), store),
      characters = store,
      player =
          StoryPlayerService(
              store,
              WildMonFactory(species, moves, LearnsetRegistry(), EntityIdService()),
              species,
              moves,
              ItemRegistry(),
          ),
  )
}

private fun testMon(ownerId: Long, slot: Int, hp: Short, egg: Boolean = false): Pokemon =
    Pokemon(
        id = EntityIdService().newMonsterId(),
        ownerId = ownerId,
        container = PokemonContainer.PARTY,
        containerSlot = slot.toShort(),
        dexId = 387,
        seed = 0,
        ot = "Lucas",
        nickname = "",
        level = 5,
        hp = hp,
        xp = 0,
        eVs = EVs(),
        iVs = IVs(),
        moves = listOf(),
        isShiny = false,
        hasHiddenAbility = false,
        isAlpha = false,
        isSecret = false,
        isFatefulEncounter = false,
        isRaidEncounter = false,
        caughtAt = LocalDateTime.now(),
        isEgg = egg,
    )
