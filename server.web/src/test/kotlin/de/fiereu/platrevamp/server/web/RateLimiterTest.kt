package de.fiereu.platrevamp.server.web

import io.kotest.core.spec.style.FunSpec
import io.kotest.matchers.shouldBe
import java.time.Duration

class RateLimiterTest :
    FunSpec({
      test("the window rolls over and the caller starts again") {
        var now = 0L
        val limiter = RateLimiter(2, Duration.ofHours(1), clock = { now })

        limiter.allow("a") shouldBe true
        limiter.allow("a") shouldBe true
        limiter.allow("a") shouldBe false

        now += Duration.ofHours(1).toNanos()
        limiter.allow("a") shouldBe true
      }

      test("keys are counted apart") {
        val limiter = RateLimiter(1, clock = { 0 })

        limiter.allow("a") shouldBe true
        limiter.allow("b") shouldBe true
        limiter.allow("a") shouldBe false
      }
    })
