package de.fiereu.platrevamp.server.game.services

import de.fiereu.network.PacketEvent
import de.fiereu.platrevamp.common.enums.CharacterGender
import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.net.game.packets.SelectCharacterPacket
import de.fiereu.platrevamp.server.game.session.PLAYER_STATE
import de.fiereu.platrevamp.server.game.storage.CharacterStore
import de.fiereu.platrevamp.server.game.storage.EntityIdService
import de.fiereu.platrevamp.server.game.testsupport.FakeCharacterRepository
import de.fiereu.platrevamp.server.game.testsupport.FakeSession
import de.fiereu.platrevamp.server.game.testsupport.loginService
import io.kotest.core.spec.style.FunSpec
import io.kotest.matchers.shouldBe
import kotlinx.coroutines.ExperimentalCoroutinesApi
import kotlinx.coroutines.test.runTest

/**
 * One character per session.
 *
 * The way back to the character list is the client's own Logout, which disconnects and comes back;
 * nothing asks for a second character on a live session. Answering one anyway left the first
 * character bound to the session in the registry and loaded in the store, with the session no
 * longer playing it — a character that is online as far as everyone else is concerned, and whose
 * writes belong to nobody.
 */
@OptIn(ExperimentalCoroutinesApi::class)
class CharacterSelectionTest :
    FunSpec({
      test("a session that already has a character refuses a second selection") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val first = store.createCharacter(7, "Lucas", CharacterGender.MALE, Region.SINNOH)
          val second = store.createCharacter(7, "Dawn", CharacterGender.FEMALE, Region.SINNOH)
          val session = FakeSession(characterId = null, userId = 7)
          val service = loginService(store)

          service.onCharacterSelected(PacketEvent(SelectCharacterPacket(first.info.id, 0), session))
          service.onCharacterSelected(
              PacketEvent(SelectCharacterPacket(second.info.id, 0), session))

          session.attributes[PLAYER_STATE]!!.characterId shouldBe first.info.id
        }
      }
    })
