package de.fiereu.platrevamp.server.game.storage

import de.fiereu.platrevamp.common.CharacterPermissions
import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.common.hasPermission
import de.fiereu.platrevamp.server.game.config.ConfigLoader
import de.fiereu.platrevamp.server.game.testsupport.FakeCharacterRepository
import io.kotest.core.spec.style.FunSpec
import io.kotest.matchers.collections.shouldBeEmpty
import io.kotest.matchers.shouldBe
import kotlinx.coroutines.ExperimentalCoroutinesApi
import kotlinx.coroutines.test.runTest

@OptIn(ExperimentalCoroutinesApi::class)
class DevCharacterSeederTest :
    FunSpec({
      val loaded = ConfigLoader.load()
      val config = loaded.copy(db = loaded.db.copy(seedDev = true))

      test("the shipped config does not seed, whatever the caller does") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)

          DevCharacterSeeder(store, loaded).seed()

          store.getCharactersByUser(1).shouldBeEmpty()
        }
      }

      val creatable = Region.entries.filter { it.creatable }

      test("seeds one developer character per creatable region on its new game start") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)

          DevCharacterSeeder(store, config).seed()

          val seeded = store.getCharactersByUser(1)
          seeded.size shouldBe creatable.size
          creatable.forEach { region ->
            val start = NewGameStarts.forRegion(region, female = false)
            val character = seeded.single { it.info.positionRegionId == region.wireValue }
            character.info.positionBankId shouldBe start.bankId
            character.info.positionMapId shouldBe start.mapId
            character.info.positionX shouldBe start.x
            character.info.positionY shouldBe start.y
            character.storyFlags shouldBe start.storyFlags
            character.info.hasPermission(CharacterPermissions.DEVELOPER) shouldBe true
          }
        }
      }

      test("seeds nothing in a region no client can draw") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)

          DevCharacterSeeder(store, config).seed()

          val seeded = store.getCharactersByUser(1)
          seeded.map { Region.byWireValue(it.info.positionRegionId) } shouldBe listOf(Region.SINNOH)
        }
      }

      test("running twice does not add a second set") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val seeder = DevCharacterSeeder(store, config)

          seeder.seed()
          seeder.seed()

          store.getCharactersByUser(1).size shouldBe creatable.size
        }
      }
    })
