package de.fiereu.platrevamp.server.game.services

import io.kotest.core.spec.style.FunSpec
import io.kotest.matchers.shouldBe
import java.time.Duration

/**
 * The world's clock can be moved, and the rules for moving it are the ones a tester would be caught
 * out by: an hour that has already been today means tomorrow, and a move is on top of wherever the
 * world already stands rather than from the host's own time.
 */
class WorldClockTest :
    FunSpec({
      test("a fresh clock is the host's own") {
        val clock = WorldClock()
        clock.offset shouldBe Duration.ZERO
        clock.now().hour shouldBe clock.realNow().hour
      }

      test("a shift stacks on the one before it") {
        val clock = WorldClock()
        clock.shift(Duration.ofHours(2))
        clock.shift(Duration.ofMinutes(30))
        clock.offset shouldBe Duration.ofMinutes(150)
      }

      test("an hour asked for is the next one of that name, never one that has been") {
        val clock = WorldClock()
        val hour = (clock.now().hour + 3) % 24

        clock.setTimeOfDay(hour, 0)
        clock.now().hour shouldBe hour
        // Ask again for the hour it is standing on and the world goes round to tomorrow's, which
        // is what a tester at 23:00 asking for 23:00 means, and never yesterday.
        val before = clock.now()
        clock.setTimeOfDay(hour, 0)
        clock.now().hour shouldBe hour
        clock.now().dayOfYear shouldBe before.plusDays(1).dayOfYear
      }

      test("real puts it back on the host's clock") {
        val clock = WorldClock()
        clock.shift(Duration.ofHours(7))
        clock.toReal()
        clock.offset shouldBe Duration.ZERO
      }

      test("the six bytes the client is seated with follow the offset") {
        val clock = WorldClock()
        clock.setTimeOfDay(4, 30)
        val b = clock.clockBytes()
        b.size shouldBe 6
        b[3].toInt() shouldBe 4
        b[4].toInt() shouldBe 30
      }
    })
