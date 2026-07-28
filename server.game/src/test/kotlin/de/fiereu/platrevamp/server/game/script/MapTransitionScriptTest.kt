package de.fiereu.platrevamp.server.game.script

import de.fiereu.platrevamp.maps.MapManager
import de.fiereu.platrevamp.server.game.script.generated.hoenn.LittlerootTown_OnTransition
import de.fiereu.platrevamp.server.game.services.DialogService
import de.fiereu.platrevamp.server.game.services.NpcService
import de.fiereu.platrevamp.server.game.services.ScriptMovementService
import de.fiereu.platrevamp.server.game.services.StoryService
import de.fiereu.platrevamp.server.game.session.PLAYER_STATE
import de.fiereu.platrevamp.server.game.storage.CharacterStore
import de.fiereu.platrevamp.server.game.storage.EntityIdService
import de.fiereu.platrevamp.server.game.testsupport.FakeCharacterRepository
import de.fiereu.platrevamp.server.game.testsupport.FakeSession
import de.fiereu.platrevamp.story.generated.hoenn.HoennFlags
import io.kotest.core.spec.style.FunSpec
import io.kotest.matchers.shouldBe
import kotlinx.coroutines.ExperimentalCoroutinesApi
import kotlinx.coroutines.test.runTest

@OptIn(ExperimentalCoroutinesApi::class)
class MapTransitionScriptTest :
    FunSpec({
      test("Littleroot on-transition sets the visited flag on the player") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val charId = store.createCharacter(1, "Ash").info.id
          val story = StoryService(store)

          val session = FakeSession(characterId = charId)
          val state = session.attributes[PLAYER_STATE]!!
          val mapManager = MapManager()
          val movement = ScriptMovementService(mapManager, NpcService(mapManager), store)
          val ctx = ScriptContext(session, state, entityId = -1, DialogService(), story, movement)

          LittlerootTown_OnTransition.run(ctx)

          story.isFlagSet(charId, HoennFlags.FLAG_VISITED_LITTLEROOT_TOWN) shouldBe true
        }
      }
    })
