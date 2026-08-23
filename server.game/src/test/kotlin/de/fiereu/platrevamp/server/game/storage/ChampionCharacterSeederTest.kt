package de.fiereu.platrevamp.server.game.storage

import de.fiereu.platrevamp.common.CharacterPermissions
import de.fiereu.platrevamp.common.MAX_PARTY_SIZE
import de.fiereu.platrevamp.common.enums.MAX_IV
import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.common.hasPermission
import de.fiereu.platrevamp.items.ItemRegistry
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.moves.MoveRegistry
import de.fiereu.platrevamp.pokemon.LearnsetRegistry
import de.fiereu.platrevamp.pokemon.SpeciesRegistry
import de.fiereu.platrevamp.server.game.battle.StatCalculator
import de.fiereu.platrevamp.server.game.battle.WildMonFactory
import de.fiereu.platrevamp.server.game.config.ConfigLoader
import de.fiereu.platrevamp.server.game.script.Badge
import de.fiereu.platrevamp.server.game.testsupport.FakeCharacterRepository
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import io.kotest.core.spec.style.FunSpec
import io.kotest.matchers.collections.shouldBeEmpty
import io.kotest.matchers.collections.shouldContainAll
import io.kotest.matchers.shouldBe
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.ExperimentalCoroutinesApi
import kotlinx.coroutines.test.runTest

private const val SINNOH = "sinnoh"

@OptIn(ExperimentalCoroutinesApi::class)
class ChampionCharacterSeederTest :
    FunSpec({
      val loaded = ConfigLoader.load()
      val config = loaded.copy(db = loaded.db.copy(seedDev = true))
      val species = SpeciesRegistry()
      val moves = MoveRegistry()
      val items = ItemRegistry()

      fun seeder(store: CharacterStore, seedDev: Boolean = true) =
          ChampionCharacterSeeder(
              store,
              WildMonFactory(species, moves, LearnsetRegistry(), EntityIdService()),
              species,
              moves,
              items,
              if (seedDev) config else loaded,
          )

      fun store(scope: CoroutineScope) =
          CharacterStore(FakeCharacterRepository(), EntityIdService(), scope)

      test("the shipped config does not seed, whatever the caller does") {
        runTest {
          val store = store(backgroundScope)

          seeder(store, seedDev = false).seed()

          store.getCharactersByUser(1).shouldBeEmpty()
          store.getCharactersByUser(2).shouldBeEmpty()
        }
      }

      test("seeds one finished character on each dev account") {
        runTest {
          val store = store(backgroundScope)

          seeder(store).seed()

          store.getCharactersByUser(1).map { it.info.name } shouldBe listOf("Lauren")
          store.getCharactersByUser(2).map { it.info.name } shouldBe listOf("Nathan")
        }
      }

      test("running twice does not add a second pair") {
        runTest {
          val store = store(backgroundScope)
          val seeder = seeder(store)

          seeder.seed()
          seeder.seed()

          store.getCharactersByUser(1).size shouldBe 1
          store.getCharactersByUser(2).size shouldBe 1
        }
      }

      test("carries the badges, the league win and a complete Sinnoh dex") {
        runTest {
          val store = store(backgroundScope)

          seeder(store).seed()
          val champion = store.getCharactersByUser(2).single()

          champion.storyFlags shouldContainAll Badge.entries.map { it.keyIn(SINNOH) }
          champion.storyFlags shouldContainAll
              listOf(
                  SinnohFlags.FLAG_GAME_COMPLETED,
                  SinnohFlags.FLAG_DEFEATED_TRAINER_CHAMPION_CYNTHIA,
                  "$SINNOH/NATIONAL_DEX_OBTAINED",
              )
          champion.storyVars["$SINNOH/LEAGUE_VICTORIES"] shouldBe 1
          champion.storyFlags.count { it.startsWith("$SINNOH/DEX_CAUGHT_") } shouldBe 210
        }
      }

      test("seats the same story for the client's own script VM") {
        runTest {
          val store = store(backgroundScope)

          seeder(store).seed()
          val champion = store.getCharactersByUser(2).single()
          val seated = champion.storyFlags.filter { it.startsWith("$SINNOH/vm/flag/") }

          // The seat is absolute, so it has to hold the opening's hide flags as well as the win.
          seated shouldContainAll
              listOf(
                  "$SINNOH/vm/flag/${SinnohFlags.numericId(SinnohFlags.FLAG_GAME_COMPLETED)}",
                  "$SINNOH/vm/flag/" +
                      SinnohFlags.numericId(SinnohFlags.FLAG_HIDE_TWINLEAF_TOWN_RIVAL),
              )
          seated.size shouldBe SinnohFlags.initiallySet.size + COMPLETION_FLAGS
          champion.storyVars.keys.count { it.startsWith("$SINNOH/vm/var/") } shouldBe 3
        }
      }

      test("carries a trained party of six and the Explorer Kit") {
        runTest {
          val store = store(backgroundScope)

          seeder(store).seed()
          val champion = store.getCharactersByUser(1).single()

          champion.items shouldBe mapOf(items.idOf(Items.EXPLORER_KIT) to 1)
          champion.pokemon.size shouldBe MAX_PARTY_SIZE
          champion.pokemon.forEachIndexed { slot, mon ->
            mon.ownerId shouldBe champion.info.id
            mon.containerSlot shouldBe slot.toShort()
            mon.ot shouldBe champion.info.name
            mon.level shouldBe 100
            mon.iVs.total shouldBe MAX_IV * 6
            mon.eVs.total shouldBe 510
            mon.moves.none { it.id.toInt() == 0 } shouldBe true
            // Full hp for the IVs it actually has, not the ones the factory rolled.
            mon.hp shouldBe StatCalculator.computeAll(species.get(mon.dexId)!!, mon).hp.toShort()
          }
        }
      }

      test("stands outside the house rather than on the opening's bedroom tile") {
        runTest {
          val store = store(backgroundScope)

          seeder(store).seed()
          val champion = store.getCharactersByUser(1).single()
          val respawn = champion.info.lastHealLocation!!

          champion.info.positionRegionId shouldBe Region.SINNOH.wireValue
          champion.info.positionBankId shouldBe respawn.bankId
          champion.info.positionMapId shouldBe respawn.mapId
          champion.info.positionX shouldBe respawn.x
          champion.info.positionY shouldBe respawn.y
          champion.info.hasPermission(CharacterPermissions.DEVELOPER) shouldBe true
        }
      }
    })

/** How many flags [de.fiereu.platrevamp.server.game.script.SinnohCompletion] adds to the opening's. */
private const val COMPLETION_FLAGS = 25
