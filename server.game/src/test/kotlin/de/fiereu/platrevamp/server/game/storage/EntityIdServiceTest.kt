package de.fiereu.platrevamp.server.game.storage

import io.kotest.core.spec.style.FunSpec
import io.kotest.matchers.shouldBe

class EntityIdServiceTest :
    FunSpec({
      val service = EntityIdService()

      test("character ids carry the character tag") {
        val id = service.newCharacterId()
        (id and 0xFFFF) shouldBe CHARACTER_ID_TAG
      }

      test("monster ids carry the monster tag") {
        val id = service.newMonsterId()
        (id and 0xFFFF) shouldBe MONSTER_ID_TAG
      }

      test("ids are positive") { repeat(100) { (service.newCharacterId() > 0) shouldBe true } }

      test("a burst of ids has no duplicates") {
        val ids = (1..200).map { service.newMonsterId() }
        ids.toSet().size shouldBe ids.size
      }

      /**
       * The server builds one of these, but a test builds one per monster, and the counter that
       * separates two ids made in the same millisecond is eight bits wide. Held per instance it
       * started at an independent random offset, so two services collided about once in 256: two
       * monsters in one party answering to the same id, which is a trade that will not settle. Two
       * hundred instances in one burst is a collision at better than even odds if the counter is
       * ever made per instance again.
       */
      test("two services in one process never hand out the same id") {
        val ids = (1..200).map { EntityIdService().newMonsterId() }
        ids.toSet().size shouldBe ids.size
      }
    })
