package de.fiereu.platrevamp.server.game.services

import de.fiereu.network.PacketEvent
import de.fiereu.platrevamp.common.enums.CharacterGender
import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.items.ItemRegistry
import de.fiereu.platrevamp.maps.MapManager
import de.fiereu.platrevamp.moves.MoveRegistry
import de.fiereu.platrevamp.net.game.packets.ClientScriptOwnershipPacket
import de.fiereu.platrevamp.net.game.packets.ScriptFlagEntry
import de.fiereu.platrevamp.net.game.packets.ScriptStatePacket
import de.fiereu.platrevamp.net.game.packets.ScriptVarEntry
import de.fiereu.platrevamp.net.game.packets.ScriptWarpArrivedPacket
import de.fiereu.platrevamp.pokemon.LearnsetRegistry
import de.fiereu.platrevamp.pokemon.SpeciesRegistry
import de.fiereu.platrevamp.server.game.battle.WildMonFactory
import de.fiereu.platrevamp.server.game.session.CLIENT_RUNS_SCRIPTS
import de.fiereu.platrevamp.server.game.session.SessionRegistry
import de.fiereu.platrevamp.server.game.storage.CharacterStore
import de.fiereu.platrevamp.server.game.storage.EntityIdService
import de.fiereu.platrevamp.server.game.testsupport.FakeCharacterRepository
import de.fiereu.platrevamp.server.game.testsupport.FakeSession
import de.fiereu.platrevamp.server.game.world.interest.InterestManager
import de.fiereu.platrevamp.server.game.world.interest.PassThroughInterestPolicy
import io.kotest.core.spec.style.FunSpec
import io.kotest.matchers.shouldBe
import kotlinx.coroutines.ExperimentalCoroutinesApi
import kotlinx.coroutines.test.runTest

/**
 * The record of a scene the client ran.
 *
 * A cutscene is the engine's now, so the only thing that reaches this server is what it changed.
 * The two halves that have to line up are the report (a claim goes into the store) and the seat
 * (the store comes back as the same ids) — a mismatch between them is a character who replays a
 * scene they already finished, which is exactly the failure the old rollback path existed to
 * prevent.
 */
@OptIn(ExperimentalCoroutinesApi::class)
class LocalScriptServiceTest :
    FunSpec({
      fun service(store: CharacterStore, maps: MapManager) =
          LocalScriptService(
              StoryService(store),
              store,
              maps,
              PresenceService(
                  InterestManager(), PassThroughInterestPolicy(), MapLoadService(maps), store),
              StoryPlayerService(
                  store,
                  WildMonFactory(
                      SpeciesRegistry(), MoveRegistry(), LearnsetRegistry(), EntityIdService()),
                  SpeciesRegistry(),
                  MoveRegistry(),
                  ItemRegistry(),
              ),
              LearnsetRegistry(),
              UndergroundTalkService(SessionRegistry()),
          )

      test("a reported flag and var are stored, and seat back as the same ids") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val id = store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH).info.id
          val session = FakeSession(characterId = id, regionId = 3, bankId = 1, mapId = 158)

          service(store, MapManager())
              .onScriptState(
                  PacketEvent(
                      ScriptStatePacket(
                          flags = listOf(ScriptFlagEntry(2408, true)),
                          vars = listOf(ScriptVarEntry(16400, 7)),
                      ),
                      session,
                  ))

          val stored = store.getCharacter(id)!!
          ("sinnoh/vm/flag/2408" in stored.storyFlags) shouldBe true
          stored.storyVars["sinnoh/vm/var/16400"] shouldBe 7

          val seat = StoryClientState.scriptState(3, stored.storyFlags, stored.storyVars)
          seat.flags shouldBe listOf(ScriptFlagEntry(2408, true))
          seat.vars shouldBe listOf(ScriptVarEntry(16400, 7))
        }
      }

      /**
       * A cleared flag has to leave the store, not merely arrive as `on = false`: the seat sends
       * set flags only, because the client clears the whole block before writing one.
       */
      test("a cleared flag is removed, so the seat stops carrying it") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val id = store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH).info.id
          val session = FakeSession(characterId = id, regionId = 3, bankId = 1, mapId = 158)
          val svc = service(store, MapManager())

          svc.onScriptState(
              PacketEvent(
                  ScriptStatePacket(listOf(ScriptFlagEntry(2408, true)), emptyList()), session))
          svc.onScriptState(
              PacketEvent(
                  ScriptStatePacket(listOf(ScriptFlagEntry(2408, false)), emptyList()), session))

          val stored = store.getCharacter(id)!!
          ("sinnoh/vm/flag/2408" in stored.storyFlags) shouldBe false
          StoryClientState.scriptState(3, stored.storyFlags, stored.storyVars).flags shouldBe
              emptyList()
        }
      }

      /**
       * The two id spaces share one store and must not read each other. The ported Kotlin corpus
       * writes `sinnoh/FLAG_NAME`; the engine's VM writes numbers. A seat that picked up a named
       * key would hand the client a flag id it invented.
       */
      test("the seat ignores the named GBA-derived keys beside it") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val id = store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH).info.id
          val story = StoryService(store)
          story.setFlag(id, "sinnoh/FLAG_ADVENTURE_STARTED")
          story.setVar(id, "sinnoh/VAR_SOMETHING", 4)

          val stored = store.getCharacter(id)!!
          val seat = StoryClientState.scriptState(3, stored.storyFlags, stored.storyVars)
          seat.flags shouldBe emptyList()
          seat.vars shouldBe emptyList()
        }
      }

      /** And the other way: a region that is not the character's owns none of these keys. */
      test("the seat does not leak one region's vm state into another") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val id = store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH).info.id
          val session = FakeSession(characterId = id, regionId = 3, bankId = 1, mapId = 158)
          service(store, MapManager())
              .onScriptState(
                  PacketEvent(
                      ScriptStatePacket(listOf(ScriptFlagEntry(2408, true)), emptyList()), session))

          val stored = store.getCharacter(id)!!
          StoryClientState.scriptState(1, stored.storyFlags, stored.storyVars).flags shouldBe
              emptyList()
        }
      }

      /** A zero var is absent from the store, and an absent var must not seat as a stale value. */
      test("a var back at zero leaves the seat rather than seating its old value") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val id = store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH).info.id
          val session = FakeSession(characterId = id, regionId = 3, bankId = 1, mapId = 158)
          val svc = service(store, MapManager())

          svc.onScriptState(
              PacketEvent(
                  ScriptStatePacket(emptyList(), listOf(ScriptVarEntry(16400, 7))), session))
          svc.onScriptState(
              PacketEvent(
                  ScriptStatePacket(emptyList(), listOf(ScriptVarEntry(16400, 0))), session))

          val stored = store.getCharacter(id)!!
          StoryClientState.scriptState(3, stored.storyVars.keys, stored.storyVars).vars shouldBe
              emptyList()
        }
      }

      /**
       * The declaration that keeps one scene from being run twice. It arrives before the request
       * that starts a map's entry script, and a session that never sends it leaves the scripts to
       * the server — which is what the headless CLI, with no engine and no VM, has to have.
       */
      test("a session's script ownership is recorded, and defaults to the server's") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val id = store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH).info.id
          val session = FakeSession(characterId = id, regionId = 3, bankId = 1, mapId = 158)
          val svc = service(store, MapManager())

          session.attributes[CLIENT_RUNS_SCRIPTS] shouldBe null

          svc.onScriptOwnership(PacketEvent(ClientScriptOwnershipPacket(true), session))
          session.attributes[CLIENT_RUNS_SCRIPTS] shouldBe true

          svc.onScriptOwnership(PacketEvent(ClientScriptOwnershipPacket(false), session))
          session.attributes[CLIENT_RUNS_SCRIPTS] shouldBe false
        }
      }

      /**
       * A destination this server cannot draw is refused rather than written: a position on a map
       * that does not exist is one nobody can be seen on, and it would strand the character there
       * across a relog.
       */
      test("a warp arrival on a map the server does not have is refused") {
        runTest {
          val store = CharacterStore(FakeCharacterRepository(), EntityIdService(), backgroundScope)
          val id = store.createCharacter(1, "Lucas", CharacterGender.MALE, Region.SINNOH).info.id
          val before = store.getCharacter(id)!!.info
          val session = FakeSession(characterId = id, regionId = 3, bankId = 1, mapId = 158)

          service(store, MapManager())
              .onScriptWarpArrived(
                  PacketEvent(
                      ScriptWarpArrivedPacket(0x7FFF, 4, 6, Direction.DOWN.ordinal), session))

          val after = store.getCharacter(id)!!.info
          after.positionBankId shouldBe before.positionBankId
          after.positionMapId shouldBe before.positionMapId
          after.positionX shouldBe before.positionX
          after.positionY shouldBe before.positionY
        }
      }
    })
