package de.fiereu.platrevamp.server.game.matchmaking

import io.github.oshai.kotlinlogging.KotlinLogging
import javax.inject.Inject
import javax.inject.Singleton
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch

private val log = KotlinLogging.logger {}

/** How often every open queue tries to pair what is waiting in it. */
private const val ROUND_INTERVAL_MS = 30_000L

/**
 * The clock behind the queue.
 *
 * It is a class of its own rather than a loop inside the service so that the service has no clock
 * at all: a round is something that is done to it, which is what makes it testable without fake
 * time. Nothing here decides anything -- it only says when.
 *
 * The interval is short by the specification's standards, whose rounds are described in minutes and
 * hours. Thirty seconds is a number for a server with a handful of players on it, and it is the
 * first thing to move when that stops being true.
 */
@Singleton
class MatchmakingRounds
@Inject
constructor(
    private val service: MatchmakingService,
    private val scope: CoroutineScope,
) {
  private var started = false

  /** Idempotent: a second call does not start a second loop. */
  fun start() {
    if (started) return
    started = true
    scope.launch {
      log.info { "Matchmaking rounds every ${ROUND_INTERVAL_MS / 1000}s" }
      while (isActive) {
        delay(ROUND_INTERVAL_MS)
        try {
          val made = service.runAllRounds()
          if (made > 0) log.info { "Matchmaking round made $made match(es)" }
        } catch (e: Exception) {
          // A round that throws must not take the timer down with it; the next one is 30s away.
          log.error(e) { "Matchmaking round failed" }
        }
      }
    }
  }
}
