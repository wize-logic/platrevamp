package de.fiereu.platrevamp.server.game.script

import de.fiereu.network.PacketEvent
import de.fiereu.platrevamp.common.enums.CharacterGender
import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.common.enums.EncounterMethod
import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.common.enums.TileBehavior
import de.fiereu.platrevamp.maps.MapManager
import de.fiereu.platrevamp.net.game.packets.MovementPacket
import de.fiereu.platrevamp.net.game.packets.dialog.DialogActionPacket
import de.fiereu.platrevamp.net.game.packets.dialog.DialogActionResponsePacket
import de.fiereu.platrevamp.server.game.services.StoryService
import de.fiereu.platrevamp.server.game.session.PENDING_DIALOG
import de.fiereu.platrevamp.server.game.session.PENDING_DIALOG_RESPONSE
import de.fiereu.platrevamp.server.game.session.SCRIPT_SCOPE
import de.fiereu.platrevamp.server.game.storage.CharacterStore
import de.fiereu.platrevamp.server.game.storage.EntityIdService
import de.fiereu.platrevamp.server.game.testsupport.FakeCharacterRepository
import de.fiereu.platrevamp.server.game.testsupport.FakeSession
import de.fiereu.platrevamp.server.game.testsupport.movementService
import de.fiereu.platrevamp.server.game.testsupport.scriptRunner
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars
import io.kotest.core.spec.style.FunSpec
import io.kotest.matchers.ints.shouldBeGreaterThan
import io.kotest.matchers.shouldBe
import kotlin.time.Duration.Companion.seconds
import kotlinx.coroutines.ExperimentalCoroutinesApi
import kotlinx.coroutines.test.TestScope
import kotlinx.coroutines.test.runTest

/**
 * The end of the opening: the first step onto Route 201 runs the scene that puts a Pokemon in the
 * player's party, which is the thing 154 Sinnoh maps of wild tables have been waiting on —
 * `EncounterService` will not roll grass for an empty party.
 *
 * The route's four columns are one coordinate trigger four tiles wide. That width is the reason
 * this test walks all four: with the trigger matched on its north-west corner alone, three of the
 * four ways out of Twinleaf walked straight past the only scene that hands out a starter.
 */
@OptIn(ExperimentalCoroutinesApi::class)
class Route201StarterTest :
    FunSpec({
      val route201 = Triple(3, 1, 86)

      fun TestScope.settle() {
        repeat(4) {
          testScheduler.runCurrent()
          testScheduler.advanceTimeBy(2.seconds)
        }
        testScheduler.runCurrent()
      }

      /** Read every box the scene puts up, answering yes and picking the first Pokemon. */
      fun TestScope.readEverything(session: FakeSession, rounds: Int) {
        repeat(rounds) {
          settle()
          session.attributes[PENDING_DIALOG]?.complete(Unit)
          session.attributes[PENDING_DIALOG_RESPONSE]?.complete(
              DialogActionResponsePacket(id = 0, unk = 1))
          session.attributes.remove(PENDING_DIALOG_RESPONSE)
        }
        settle()
      }

      suspend fun newRoute201Player(
          store: CharacterStore,
          scope: kotlinx.coroutines.CoroutineScope,
          x: Int,
      ): Pair<Long, FakeSession> {
        val charId = store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH).info.id
        store.updatePosition(charId, x.toShort(), 858, 1, (route201.third and 0xFF).toByte())
        val session =
            FakeSession(
                characterId = charId,
                regionId = route201.first,
                bankId = route201.second,
                mapId = route201.third,
            )
        session.attributes[SCRIPT_SCOPE] = scope
        session.state().x = x.toShort()
        session.state().y = 858
        return charId to session
      }

      /**
       * Getting there at all. Twinleaf Town and Route 201 are two stretches of one 960x960 matrix
       * with no warp and no connection between them, so the only thing that says the player has
       * left one for the other is the matrix's own header grid — and nothing read it, which left
       * every Sinnoh overworld map except the one a character logs in on unreachable.
       */
      test("walking north out of Twinleaf Town hands the player to Route 201") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val charId =
              store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH).info.id
          val town = (155 and 0xFF).toByte()
          store.updatePosition(charId, 112, 866, 1, town)
          val session = FakeSession(characterId = charId, regionId = 3, bankId = 1, mapId = 155)
          session.attributes[SCRIPT_SCOPE] = backgroundScope
          session.state().x = 112
          session.state().y = 866
          val movement = movementService(store, MapManager())

          // The town's own guitarist trigger is spent, so the walk north is not interrupted.
          StoryService(store)
              .setVar(charId, SinnohVars.VAR_TWINLEAF_TOWN_GUITARIST_TRIGGER_STATE, 2)

          repeat(3) {
            val at = checkNotNull(store.getCharacter(charId)).info
            movement.onMovement(
                PacketEvent(
                    MovementPacket(at.positionX.toInt(), at.positionY.toInt(), Direction.UP),
                    session))
            settle()
          }

          val info = checkNotNull(store.getCharacter(charId)).info
          info.positionY.toInt() shouldBe 863
          info.positionMapId.toInt() shouldBe 86
          session.state().mapId shouldBe 86
        }
      }

      /**
       * What a party member is for. `EncounterService` refuses to roll grass for an empty party, so
       * until the briefcase handed one over the 154 Sinnoh maps carrying wild tables were dark
       * whatever the player stood on. This is the other half of that claim: Route 201's own tiles
       * really are grass, and its table really is a land table.
       */
      test("Route 201 has tall grass over a land encounter table") {
        val route = checkNotNull(MapManager().getMap(3, 1, 86))
        checkNotNull(route.encounterTable(EncounterMethod.LAND)).slots.size shouldBeGreaterThan 0

        // Route 201 owns the matrix cells the header grid gives it; the grass is inside them.
        val grass =
            (832 until 864).sumOf { y ->
              (96 until 160).count { x ->
                route.terrain?.headerAt(x, y) == 342 &&
                    route.tileAt(x, y)?.behavior == TileBehavior.TALL_GRASS
              }
            }
        grass shouldBeGreaterThan 0
      }

      test("the choose-a-starter scene runs from every column of its four-tile trigger") {
        runTest {
          for (x in 110..113) {
            val store =
                CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
            val (charId, session) = newRoute201Player(store, backgroundScope, x)
            val story = StoryService(store)
            val movement =
                movementService(store, MapManager(), scripts = ScriptRegistry.generated())

            movement.onMovement(PacketEvent(MovementPacket(x, 858, Direction.UP), session))
            readEverything(session, rounds = 40)

            // Rowan has asked, the assistant has arrived and the briefcase is on the ground.
            story.getVar(charId, SinnohVars.VAR_FOLLOWER_RIVAL_STATE) shouldBe 1
            story.isFlagSet(charId, SinnohFlags.FLAG_HIDE_ROUTE_201_BRIEFCASE) shouldBe false
            story.isFlagSet(charId, SinnohFlags.FLAG_HIDE_ROUTE_201_PROF_ROWAN) shouldBe false
            session.sent.filterIsInstance<DialogActionPacket>().size shouldBeGreaterThan 15
          }
        }
      }

      /**
       * Opening the briefcase. The picker is the client's own scene driven over the 0x23 dialog
       * action — a count and that many species ids — so the assertion that it is the Sinnoh one is
       * the three DS species in the packet's detail, and the assertion that it worked is a level 5
       * Turtwig in the party with the two moves it knows at that level.
       */
      test("the briefcase offers the three DS starters and hands the chosen one over") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val (charId, session) = newRoute201Player(store, backgroundScope, 112)
          val maps = MapManager()
          val scripts = ScriptRegistry.generated()
          val runner = scriptRunner(store, maps, scripts = scripts)

          val briefcase = checkNotNull(scripts.forMap(3, 1, 86, "13"))
          runner.runAll(session, session.state(), listOf(briefcase), entityId = -1)
          readEverything(session, rounds = 30)

          val picker =
              session.sent.filterIsInstance<DialogActionPacket>().first {
                it.actionType == 0x23.toByte()
              }
          val detail = picker.detail
          detail[0].toInt() shouldBe 3
          fun speciesAt(slot: Int) =
              (detail[1 + slot * 2].toInt() and 0xFF) or
                  ((detail[2 + slot * 2].toInt() and 0xFF) shl 8)
          speciesAt(0) shouldBe 387 // Turtwig
          speciesAt(1) shouldBe 390 // Chimchar
          speciesAt(2) shouldBe 393 // Piplup

          val party = checkNotNull(store.getCharacter(charId)).pokemon
          party.size shouldBe 1
          party[0].dexId shouldBe 387
          party[0].level.toInt() shouldBe 5
          party[0].moves.map { it.id.toInt() }.filter { it != 0 } shouldBe listOf(33, 110)
        }
      }
    })
