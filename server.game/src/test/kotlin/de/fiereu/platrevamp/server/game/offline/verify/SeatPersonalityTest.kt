package de.fiereu.platrevamp.server.game.offline.verify

import io.kotest.core.spec.style.FunSpec
import io.kotest.matchers.shouldBe

/**
 * The five values the C computed (`platrevamp_mon_personality`, compiled and run on 2026-09-04), the
 * last of them the live Turtwig whose export read MISMATCH until the server derived it this way.
 */
class SeatPersonalityTest :
    FunSpec({
      test("is the seat's rule, value for value") {
        SeatPersonality.of(1, 0) shouldBe 0xbc2ba888.toInt()
        SeatPersonality.of(1, 24) shouldBe 0xbc2ba8a0.toInt()
        SeatPersonality.of(-5, 7) shouldBe 0x69a696b0.toInt()
        SeatPersonality.of(Long.MAX_VALUE, 13) shouldBe 0xfa6d3d17.toInt()
        SeatPersonality.of(2337109610640293888L, 6) shouldBe 0x01aca2b0
      }

      test("the nature sits in the low residue, and a nature out of range reads as the first") {
        for (n in 0 until 25) (SeatPersonality.of(42, n).toUInt() % 25u).toInt() shouldBe n
        SeatPersonality.of(42, 25) shouldBe SeatPersonality.of(42, 0)
        SeatPersonality.of(42, -1) shouldBe SeatPersonality.of(42, 0)
      }
    })
