package de.fiereu.platrevamp.server.game.script

import de.fiereu.network.PacketEvent
import de.fiereu.platrevamp.common.enums.CharacterGender
import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.maps.MapManager
import de.fiereu.platrevamp.net.game.packets.MovementPacket
import de.fiereu.platrevamp.net.game.packets.NpcSpawnPacket
import de.fiereu.platrevamp.net.game.packets.dialog.DialogActionPacket
import de.fiereu.platrevamp.server.game.services.MapEntryScripts
import de.fiereu.platrevamp.server.game.services.StoryService
import de.fiereu.platrevamp.server.game.session.PENDING_DIALOG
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
 * The first story event in Sinnoh, and the first one this server has ever run: the player steps off
 * their bed and the rival lets himself in. Every one of the four tiles around the bed is its own
 * coordinate trigger, and each ends the same way — the rival back behind his hide flag and
 * `VAR_PLAYER_HOUSE_RIVAL_STATE` at 1, which is what stops all four firing again.
 */
@OptIn(ExperimentalCoroutinesApi::class)
class TwinleafBedroomRivalTest :
    FunSpec({
      val bedroom = Triple(3, 1, 159)

      /** Run everything the scene has ready, including the waits between its steps. */
      fun TestScope.settle() {
        repeat(4) {
          testScheduler.runCurrent()
          testScheduler.advanceTimeBy(2.seconds)
        }
        testScheduler.runCurrent()
      }

      test("every way off the bed runs the rival scene once and retires the trigger") {
        val exits =
            mapOf(
                Direction.UP to (4 to 5),
                Direction.LEFT to (3 to 6),
                Direction.RIGHT to (5 to 6),
                Direction.DOWN to (4 to 7),
            )
        runTest {
          for ((dir, dest) in exits) {
            val store =
                CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
            val charId =
                store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH).info.id
            val story = StoryService(store)
            val movement =
                movementService(store, MapManager(), scripts = ScriptRegistry.generated())
            val session =
                FakeSession(
                    characterId = charId,
                    regionId = bedroom.first,
                    bankId = bedroom.second,
                    mapId = bedroom.third,
                )
            session.attributes[SCRIPT_SCOPE] = backgroundScope
            session.state().x = 4
            session.state().y = 6

            // The opening hides him; the scene is what puts him in the room.
            story.isFlagSet(
                charId, SinnohFlags.FLAG_HIDE_TWINLEAF_TOWN_PLAYER_HOUSE_2F_RIVAL) shouldBe true

            movement.onMovement(PacketEvent(MovementPacket(4, 6, dir), session))
            // Five lines, each waiting on the player to read it, with walking in between. The
            // scene runs on the session's own scope, which is background work here: virtual time
            // has to be pushed by hand, since idleness is judged on the foreground only.
            repeat(12) {
              settle()
              session.attributes[PENDING_DIALOG]?.complete(Unit)
            }
            settle()

            println("DBG sent=" + session.sent.map { it::class.simpleName })
            println(
                "DBG reg=" +
                    (ScriptRegistry.generated().forMap(3, 1, 159, "7") != null) +
                    " pos=" +
                    store.getCharacter(charId)!!.info.let {
                      "\${it.positionBankId}:\${it.positionMapId}:\${it.positionX},\${it.positionY}"
                    } +
                    " dialog=" +
                    session.state().inDialog)
            val info = store.getCharacter(charId)!!.info
            (info.positionX.toInt() to info.positionY.toInt()) shouldBe dest
            session.sent.filterIsInstance<NpcSpawnPacket>().size shouldBe 1
            session.sent.filterIsInstance<DialogActionPacket>().size shouldBeGreaterThan 4
            story.getVar(charId, SinnohVars.VAR_PLAYER_HOUSE_RIVAL_STATE) shouldBe 1
            story.isFlagSet(
                charId, SinnohFlags.FLAG_HIDE_TWINLEAF_TOWN_PLAYER_HOUSE_2F_RIVAL) shouldBe true

            // The trigger is spent: the var no longer matches the value the tile asks for.
            session.state().inDialog shouldBe false
            val again = session.sent.size
            movement.onMovement(PacketEvent(MovementPacket(dest.first, dest.second, dir), session))
            settle()
            session.sent.filterIsInstance<NpcSpawnPacket>().size shouldBe 1
            (session.sent.size >= again) shouldBe true
          }
        }
      }
      /**
       * The next link: downstairs, mom gets off the couch to say the rival has already gone. It is
       * a frame script rather than a trigger — the map runs it on arrival while the house state is
       * still 0 — and it is the first entry script of any kind this server has run.
       */
      test("coming downstairs runs the frame script mom is waiting behind") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val charId =
              store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH).info.id
          val story = StoryService(store)
          val maps = MapManager()
          val scripts = ScriptRegistry.generated()
          val entry =
              MapEntryScripts(scripts, story)
                  .onEntry(
                      FakeSession(characterId = charId, regionId = 3, bankId = 1, mapId = 158)
                          .state(),
                      maps.getMap(3, 1, 158)!!,
                  )

          // Both: the map's on-transition script and the frame row that matches a fresh character.
          entry.size shouldBe 2

          val session = FakeSession(characterId = charId, regionId = 3, bankId = 1, mapId = 158)
          session.attributes[SCRIPT_SCOPE] = backgroundScope
          store.updatePosition(charId, 4, 8, 1, (414 and 0xFF).toByte())

          val runner = scriptRunner(store, maps, scripts = scripts)
          runner.runAll(session, session.state(), entry, entityId = -1)
          repeat(6) {
            settle()
            session.attributes[PENDING_DIALOG]?.complete(Unit)
          }
          settle()

          story.isFlagSet(charId, SinnohFlags.FLAG_TALKED_TO_MOM) shouldBe true
          story.getVar(charId, SinnohVars.VAR_PLAYER_HOUSE_STATE) shouldBe 1
          session.sent.filterIsInstance<DialogActionPacket>().size shouldBeGreaterThan 0
        }
      }
    })
