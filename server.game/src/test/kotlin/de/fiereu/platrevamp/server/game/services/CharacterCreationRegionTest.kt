package de.fiereu.platrevamp.server.game.services

import de.fiereu.network.PacketEvent
import de.fiereu.platrevamp.common.enums.CharacterGender
import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.net.game.codecs.SkinSet
import de.fiereu.platrevamp.net.game.packets.CharactersListPacket
import de.fiereu.platrevamp.net.game.packets.CreateCharacterPacket
import de.fiereu.platrevamp.server.game.session.PLAYER_STATE
import de.fiereu.platrevamp.server.game.session.PlayerState
import de.fiereu.platrevamp.server.game.storage.CharacterStore
import de.fiereu.platrevamp.server.game.storage.EntityIdService
import de.fiereu.platrevamp.server.game.testsupport.FakeCharacterRepository
import de.fiereu.platrevamp.server.game.testsupport.FakeSession
import de.fiereu.platrevamp.server.game.testsupport.loginService
import io.kotest.core.spec.style.FunSpec
import io.kotest.matchers.collections.shouldBeEmpty
import io.kotest.matchers.shouldBe
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.ExperimentalCoroutinesApi
import kotlinx.coroutines.test.runTest

private const val USER = 7

private fun session(): FakeSession {
  val session = FakeSession()
  session.attributes[PLAYER_STATE] = PlayerState(userId = USER)
  return session
}

private fun creation(name: String, region: Region) =
    CreateCharacterPacket(name, CharacterGender.MALE.wireValue, region.wireValue, SkinSet())

/**
 * A character may only be made where somebody could play it. The client offers Sinnoh and greys the
 * rest out, and this is the same rule on the other side of the connection — a captured retail
 * session creates a Hoenn character, so nothing in the protocol forbids it and the refusal has to
 * be ours.
 */
@OptIn(ExperimentalCoroutinesApi::class)
class CharacterCreationRegionTest :
    FunSpec({
      fun store(scope: CoroutineScope) =
          CharacterStore(FakeCharacterRepository(), EntityIdService(), scope)

      test("a Sinnoh character is created") {
        runTest {
          val store = store(backgroundScope)
          val session = session()

          loginService(store)
              .onCreateCharacter(PacketEvent(creation("Lucas", Region.SINNOH), session))

          val characters = store.getCharactersByUser(USER)
          characters.size shouldBe 1
          characters.single().info.positionRegionId shouldBe Region.SINNOH.wireValue
          (session.sent.last() as CharactersListPacket).characters.size shouldBe 1
        }
      }

      test("a character in a region no client can draw is refused") {
        runTest {
          val store = store(backgroundScope)
          val service = loginService(store)

          for (region in Region.entries.filterNot { it.creatable }) {
            val session = session()

            service.onCreateCharacter(PacketEvent(creation("Brendan", region), session))

            store.getCharactersByUser(USER).shouldBeEmpty()
            // The reply is still the character list: the packet carries no field for a reason, so
            // the player is told by the client, which never offered the region in the first place.
            (session.sent.last() as CharactersListPacket).characters.shouldBeEmpty()
          }
        }
      }
    })
