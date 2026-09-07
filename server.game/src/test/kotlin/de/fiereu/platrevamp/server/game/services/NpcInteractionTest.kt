package de.fiereu.platrevamp.server.game.services

import de.fiereu.network.PacketEvent
import de.fiereu.platrevamp.common.enums.CharacterGender
import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.items.ItemRegistry
import de.fiereu.platrevamp.maps.MapManager
import de.fiereu.platrevamp.net.game.packets.ShopCatalogPacket
import de.fiereu.platrevamp.net.game.packets.TileInteractPacket
import de.fiereu.platrevamp.net.game.packets.dialog.DialogActionPacket
import de.fiereu.platrevamp.server.game.script.ScriptRegistry
import de.fiereu.platrevamp.server.game.session.SCRIPT_SCOPE
import de.fiereu.platrevamp.server.game.storage.CharacterStore
import de.fiereu.platrevamp.server.game.storage.EntityIdService
import de.fiereu.platrevamp.server.game.storage.InMemoryOfflineItemRepository
import de.fiereu.platrevamp.server.game.testsupport.FakeCharacterRepository
import de.fiereu.platrevamp.server.game.testsupport.FakeSession
import de.fiereu.platrevamp.server.game.testsupport.scriptRunner
import de.fiereu.platrevamp.server.game.testsupport.staticEncounterService
import de.fiereu.platrevamp.server.game.testsupport.trainerSightService
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import io.kotest.core.spec.style.FunSpec
import io.kotest.matchers.shouldBe
import kotlin.time.Duration.Companion.seconds
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.ExperimentalCoroutinesApi
import kotlinx.coroutines.test.TestScope
import kotlinx.coroutines.test.runTest

/**
 * Pressing A while facing a person. The A-press patch sends `TileInteract` for every press without
 * waiting for the engine to resolve what is in front of the player, and this handler only ever
 * searched a map's bg events — so signs worked and people never had, in any region. That is why the
 * 3,714 npc scripts ported for Hoenn and Kanto had never once been reachable from a window.
 */
@OptIn(ExperimentalCoroutinesApi::class)
class NpcInteractionTest :
    FunSpec({
      fun TestScope.settle() {
        repeat(3) {
          testScheduler.runCurrent()
          testScheduler.advanceTimeBy(2.seconds)
        }
        testScheduler.runCurrent()
      }

      fun interactions(store: CharacterStore, scope: CoroutineScope): InteractionService {
        val maps = MapManager()
        val scripts = ScriptRegistry.generated()
        return InteractionService(
            NpcService(maps, store),
            maps,
            store,
            scripts,
            scriptRunner(store, maps, scripts = scripts),
            trainerSightService(store, maps, scripts = scripts),
            ViolationLog(),
            ShopService(store, ItemRegistry(), InMemoryOfflineItemRepository()),
            ItemRegistry(),
            staticEncounterService(store, maps),
        )
      }

      /**
       * The story's own cast stays silent while it is hidden. The rival's hide flag is one of the
       * 112 a new Sinnoh character carries, and his tile is his own front door.
       */
      test("a hidden npc does not answer the tile it stands on") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val charId =
              store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH).info.id
          StoryService(store).isFlagSet(charId, SinnohFlags.FLAG_HIDE_TWINLEAF_TOWN_RIVAL) shouldBe
              true
          // The rival's object sits at (105, 875); this is the tile below it.
          store.updatePosition(charId, 105, 876, 1, (155 and 0xFF).toByte(), Direction.UP)
          val session = FakeSession(characterId = charId, regionId = 3, bankId = 1, mapId = 155)
          session.attributes[SCRIPT_SCOPE] = backgroundScope
          session.state().x = 105
          session.state().y = 876
          session.state().facingDirection = Direction.UP

          interactions(store, backgroundScope)
              .onTileInteract(PacketEvent(TileInteractPacket(), session))
          settle()

          session.sent.filterIsInstance<DialogActionPacket>() shouldBe emptyList()
        }
      }

      /**
       * A clerk stands behind a counter, and the engine talks across it: when the tile faced is a
       * TABLE, the person is looked for one tile further on. Until 2026-09-02 this server looked
       * only one tile ahead, so every ported clerk's press (the client sends it at the mart
       * command) found nobody and opened nothing. Goldenrod's Department Store 2F: the clerk at
       * (23, 7), the counter at (22, 7), the player at (21, 7) facing it.
       */
      test("a clerk behind a counter opens the shelf") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val charId =
              store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH).info.id
          store.updatePosition(charId, 21, 7, 3, 18, Direction.RIGHT)
          val session = FakeSession(characterId = charId, regionId = 3, bankId = 3, mapId = 18)
          session.attributes[SCRIPT_SCOPE] = backgroundScope
          session.state().x = 21
          session.state().y = 7
          session.state().facingDirection = Direction.RIGHT

          interactions(store, backgroundScope)
              .onTileInteract(PacketEvent(TileInteractPacket(), session))
          settle()

          session.sent.filterIsInstance<ShopCatalogPacket>().size shouldBe 1
        }
      }

      /** And a sign still answers, because a person answering first must not shadow one. */
    })
