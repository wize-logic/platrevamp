package de.fiereu.platrevamp.server.game.services

import de.fiereu.network.PacketEvent
import de.fiereu.platrevamp.common.enums.CharacterGender
import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.maps.MapDef
import de.fiereu.platrevamp.maps.MapManager
import de.fiereu.platrevamp.net.game.packets.FaceDirectionPacket
import de.fiereu.platrevamp.net.game.packets.GbaEntityMovePacket
import de.fiereu.platrevamp.net.game.packets.MovementPacket
import de.fiereu.platrevamp.net.game.packets.NpcUpdatePacket
import de.fiereu.platrevamp.server.game.storage.CharacterStore
import de.fiereu.platrevamp.server.game.storage.EntityIdService
import de.fiereu.platrevamp.server.game.testsupport.FakeCharacterRepository
import de.fiereu.platrevamp.server.game.testsupport.FakeSession
import de.fiereu.platrevamp.server.game.testsupport.movementService
import io.kotest.core.spec.style.FunSpec
import io.kotest.matchers.shouldBe
import java.util.Base64
import kotlinx.coroutines.ExperimentalCoroutinesApi
import kotlinx.coroutines.test.runTest

// Our own empty map, so the test does not depend on real tile data.
private const val BANK = 120
private const val MAP = 120
private const val START_X: Short = 2
private const val START_Y: Short = 2

private fun openMapManager(): MapManager {
  val size = 5
  val map =
      MapDef(
          regionId = 1,
          bankId = BANK.toByte(),
          mapId = MAP.toByte(),
          width = size,
          height = size,
          blockData = Base64.getEncoder().encodeToString(ByteArray(size * size * 2)),
          behaviorData = Base64.getEncoder().encodeToString(ByteArray(size * size)),
      )
  return MapManager().also { it.register(map) }
}

@OptIn(ExperimentalCoroutinesApi::class)
class CutsceneMovementLockTest :
    FunSpec({
      suspend fun CharacterStore.playerAt(): Pair<FakeSession, Long> {
        val charId = createCharacter(1, "May", CharacterGender.FEMALE, Region.HOENN).info.id
        updatePosition(charId, START_X, START_Y, BANK.toByte(), MAP.toByte())
        val session = FakeSession(characterId = charId, bankId = BANK, mapId = MAP)
        session.state().x = START_X
        session.state().y = START_Y
        return session to charId
      }

      test("a running script keeps the player on its tile") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val (session, charId) = store.playerAt()
          session.state().inDialog = true

          movementService(store, openMapManager())
              .onMovement(
                  PacketEvent(
                      MovementPacket(START_X.toInt(), START_Y.toInt(), Direction.UP), session))

          val info = store.getCharacter(charId)!!.info
          info.positionX shouldBe START_X
          info.positionY shouldBe START_Y
          // Retail's client sends nothing under the lock, and no echo answers one that arrives: the
          // facing stays the script's and the stepper hears nothing at all.
          session.sent shouldBe emptyList()
          session.state().facingDirection shouldBe Direction.DOWN
        }
      }

      test("a running script blocks turning in place") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val (session, charId) = store.playerAt()
          session.state().inDialog = true

          movementService(store, openMapManager())
              .onFaceDirection(PacketEvent(FaceDirectionPacket(Direction.LEFT), session))

          session.state().facingDirection shouldBe Direction.DOWN
          session.sent shouldBe emptyList()
        }
      }

      test("the player moves again once the script is over") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val (session, charId) = store.playerAt()
          session.state().inDialog = false

          movementService(store, openMapManager())
              .onMovement(
                  PacketEvent(
                      MovementPacket(START_X.toInt(), START_Y.toInt(), Direction.UP), session))

          store.getCharacter(charId)!!.info.positionY shouldBe (START_Y - 1).toShort()
        }
      }
      test("an accepted step is not echoed to the stepper") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val (session, _) = store.playerAt()

          movementService(store, openMapManager())
              .onMovement(
                  PacketEvent(
                      MovementPacket(START_X.toInt(), START_Y.toInt(), Direction.UP), session))

          session.sent shouldBe emptyList()
        }
      }

      test("a step off a map with no neighbour is kept as a turn, with nothing sent back") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val (session, charId) = store.playerAt()
          store.updatePosition(charId, 0, START_Y, BANK.toByte(), MAP.toByte())
          session.state().x = 0

          movementService(store, openMapManager())
              .onMovement(PacketEvent(MovementPacket(0, START_Y.toInt(), Direction.LEFT), session))

          val info = store.getCharacter(charId)!!.info
          info.positionX shouldBe 0.toShort()
          session.state().facingDirection shouldBe Direction.LEFT
          session.sent shouldBe emptyList()
        }
      }

      test("a step from a tile the server does not have the player on is seated hard") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val (session, charId) = store.playerAt()

          movementService(store, openMapManager())
              .onMovement(
                  PacketEvent(
                      MovementPacket(START_X + 1, START_Y.toInt(), Direction.RIGHT), session))

          store.getCharacter(charId)!!.info.positionX shouldBe START_X
          val seat = session.sent.filterIsInstance<NpcUpdatePacket>().single()
          seat.entityId shouldBe charId
          seat.x shouldBe START_X.toInt()
          seat.y shouldBe START_Y.toInt()
          seat.bankId shouldBe BANK
          seat.mapId shouldBe MAP
          session.sent.filterIsInstance<GbaEntityMovePacket>() shouldBe emptyList()
        }
      }

      test("nothing counts how fast steps arrive") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val (session, charId) = store.playerAt()
          store.updatePosition(charId, START_X, 4, BANK.toByte(), MAP.toByte())
          session.state().y = 4
          val movement = movementService(store, openMapManager())

          // Up and down the column a few hundred times inside one instant.
          repeat(300) { i ->
            val y = if (i % 2 == 0) 4 else 3
            val dir = if (i % 2 == 0) Direction.UP else Direction.DOWN
            movement.onMovement(PacketEvent(MovementPacket(START_X.toInt(), y, dir), session))
          }

          store.getCharacter(charId)!!.info.positionY shouldBe 4.toShort()
          session.sent shouldBe emptyList()
        }
      }
    })
