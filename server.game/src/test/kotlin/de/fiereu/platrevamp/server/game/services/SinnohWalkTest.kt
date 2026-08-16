package de.fiereu.platrevamp.server.game.services

import de.fiereu.network.PacketEvent
import de.fiereu.platrevamp.common.enums.CharacterGender
import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.common.test.encodeToBytes
import de.fiereu.platrevamp.maps.MapManager
import de.fiereu.platrevamp.net.game.packets.LoadEntityPacketCodec
import de.fiereu.platrevamp.net.game.packets.MovementPacket
import de.fiereu.platrevamp.server.game.storage.CharacterStore
import de.fiereu.platrevamp.server.game.storage.EntityIdService
import de.fiereu.platrevamp.server.game.testsupport.FakeCharacterRepository
import de.fiereu.platrevamp.server.game.testsupport.FakeSession
import de.fiereu.platrevamp.server.game.testsupport.movementService
import io.kotest.core.spec.style.FunSpec
import io.kotest.matchers.ints.shouldBeGreaterThan
import io.kotest.matchers.shouldBe
import kotlinx.coroutines.ExperimentalCoroutinesApi
import kotlinx.coroutines.test.runTest

/**
 * A new Sinnoh character starts in the Twinleaf bedroom (header 415 at (4, 6)). DS header ids in
 * that range live in the low byte as 155-160, which a signed Byte's toInt() turns negative — and
 * LoadEntity's map id is U8, so the packet used to throw instead of placing the player. These are
 * the claims that a joined player can walk: the spawn packet encodes, and each cardinal step off
 * the bed is accepted on the real terrain.
 */
@OptIn(ExperimentalCoroutinesApi::class)
class SinnohWalkTest :
    FunSpec({
      test("LoadEntity for the Twinleaf bedroom encodes") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val created =
              store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH).info

          val packet = MapLoadService(MapManager()).createLoadEntity(created)
          packet.mapId shouldBe 159
          packet.x shouldBe 4
          packet.y shouldBe 6

          val bytes = LoadEntityPacketCodec.encodeToBytes(packet)
          bytes.size shouldBeGreaterThan(0)
        }
      }

      test("a new Sinnoh character can step off the bedroom spawn in every direction") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val created = store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH)
          val charId = created.info.id
          val maps = MapManager()
          val movement = movementService(store, maps)

          val expected =
              mapOf(
                  Direction.UP to (4 to 5),
                  Direction.DOWN to (4 to 7),
                  Direction.LEFT to (3 to 6),
                  Direction.RIGHT to (5 to 6),
              )
          for ((dir, dest) in expected) {
            store.updatePosition(charId, 4.toShort(), 6.toShort(), 1.toByte(), (415 and 0xFF).toByte())
            val session = FakeSession(characterId = charId, regionId = 3, bankId = 1, mapId = 159)
            session.state().x = 4.toShort()
            session.state().y = 6.toShort()

            movement.onMovement(PacketEvent(MovementPacket(4, 6, dir), session))

            val info = store.getCharacter(charId)!!.info
            (info.positionX.toInt() to info.positionY.toInt()) shouldBe dest
          }
        }
      }
    })