package de.fiereu.platrevamp.server.game.services

import de.fiereu.network.PacketEvent
import de.fiereu.platrevamp.common.enums.CharacterGender
import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.maps.MapManager
import de.fiereu.platrevamp.net.game.packets.TileInteractPacket
import de.fiereu.platrevamp.net.game.packets.dialog.DialogActionPacket
import de.fiereu.platrevamp.server.game.script.ScriptRegistry
import de.fiereu.platrevamp.server.game.session.SCRIPT_SCOPE
import de.fiereu.platrevamp.server.game.storage.CharacterStore
import de.fiereu.platrevamp.server.game.storage.EntityIdService
import de.fiereu.platrevamp.server.game.testsupport.FakeCharacterRepository
import de.fiereu.platrevamp.server.game.testsupport.FakeSession
import de.fiereu.platrevamp.server.game.testsupport.scriptRunner
import de.fiereu.platrevamp.server.game.testsupport.trainerSightService
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars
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
        )
      }

      /**
       * A Sinnoh townsperson with a one-line ported script, faced from the tile below her. Nothing
       * about the press names her: the server derives the tile from a position and a facing it
       * already owns, and finds who is standing on it.
       */
      test("facing a Sinnoh npc and pressing A opens its dialog") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val charId =
              store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH).info.id
          // The collector stands at (108, 889) in Twinleaf Town; this is the tile below him.
          store.updatePosition(charId, 108, 890, 1, (155 and 0xFF).toByte(), Direction.UP)
          val session = FakeSession(characterId = charId, regionId = 3, bankId = 1, mapId = 155)
          session.attributes[SCRIPT_SCOPE] = backgroundScope
          session.state().x = 108
          session.state().y = 890
          session.state().facingDirection = Direction.UP

          interactions(store, backgroundScope)
              .onTileInteract(PacketEvent(TileInteractPacket(), session))
          settle()

          val boxes = session.sent.filterIsInstance<DialogActionPacket>()
          boxes.size shouldBe 1
          // The collector's own line: "Technology just blows me away!"
          boxes.single().textId shouldBe 0x322A000B
          // The box points at the person, not at nobody the way a sign does.
          (boxes.single().entityId > 0) shouldBe true
        }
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
       * The same press in Hoenn, which is the half of this that was never a Sinnoh problem: a GBA
       * npc script is a label rather than a number, and 3,714 of them were already ported and
       * already unreachable.
       */
      test("facing a Hoenn npc and pressing A opens its dialog") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val charId =
              store.createCharacter(1, "Brendan", CharacterGender.MALE, Region.HOENN).info.id
          // The boy in Littleroot Town stands at (14, 17).
          store.updatePosition(charId, 14, 18, 50, 9, Direction.UP)
          val session = FakeSession(characterId = charId, regionId = 1, bankId = 50, mapId = 9)
          session.attributes[SCRIPT_SCOPE] = backgroundScope
          session.state().x = 14
          session.state().y = 18
          session.state().facingDirection = Direction.UP

          interactions(store, backgroundScope)
              .onTileInteract(PacketEvent(TileInteractPacket(), session))
          settle()

          session.sent.filterIsInstance<DialogActionPacket>().size shouldBe 1
        }
      }

      /**
       * Coming home from the first battle, mom is by the stairs rather than in the kitchen — an
       * ON_TRANSITION `SetObjectEventPos`, which the decomp runs before the map's objects exist and
       * is therefore a placement rule. Read only by the script that names it, the person would be
       * drawn on one tile and only answer on another.
       */
      test("a story-placed npc answers where the story put her") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val charId =
              store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH).info.id
          StoryService(store).setVar(charId, SinnohVars.VAR_PLAYER_HOUSE_STATE, 3)
          // Mom's map tile is (7, 8); the walk home puts her at (2, 4). This faces (2, 4).
          store.updatePosition(charId, 2, 5, 1, (158 and 0xFF).toByte(), Direction.UP)
          val session = FakeSession(characterId = charId, regionId = 3, bankId = 1, mapId = 158)
          session.attributes[SCRIPT_SCOPE] = backgroundScope
          session.state().x = 2
          session.state().y = 5
          session.state().facingDirection = Direction.UP

          interactions(store, backgroundScope)
              .onTileInteract(PacketEvent(TileInteractPacket(), session))
          settle()

          session.sent.filterIsInstance<DialogActionPacket>().size shouldBe 1
        }
      }

      /** And a sign still answers, because a person answering first must not shadow one. */
      test("a sign with nobody on it still answers") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val charId =
              store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH).info.id
          // The bedroom's Wii, bg event 1 of the player's house 2F, at (5, 4).
          store.updatePosition(charId, 5, 5, 1, (159 and 0xFF).toByte(), Direction.UP)
          val session = FakeSession(characterId = charId, regionId = 3, bankId = 1, mapId = 159)
          session.attributes[SCRIPT_SCOPE] = backgroundScope
          session.state().x = 5
          session.state().y = 5
          session.state().facingDirection = Direction.UP

          interactions(store, backgroundScope)
              .onTileInteract(PacketEvent(TileInteractPacket(), session))
          settle()

          val boxes = session.sent.filterIsInstance<DialogActionPacket>()
          boxes.size shouldBe 1
          // A sign has no speaker.
          boxes.single().entityId shouldBe -1L
        }
      }
    })
