package de.fiereu.platrevamp.server.game.services

import java.util.concurrent.ConcurrentHashMap

/**
 * How often one character may do a thing whose honest rate the game itself decides.
 *
 * [GrantBudget] bounds how much a client may claim. This bounds how *fast* it may act, which is a
 * different question and had no answer anywhere above the socket. The pipeline's own limiter holds
 * a session to a few hundred frames a second, and that is the right ceiling for a flood: it is set
 * far above play so an honest burst is never dropped. It is also tens of times faster than the game
 * moves a player, so everything paced by an animation on the client, a step, a battle, was free to
 * arrive as fast as a socket allows.
 *
 * A token bucket per character, with the same shape the network layer uses and one deliberate
 * difference: an empty bucket refuses rather than waits, because the caller is a game rule and the
 * honest answer to "you cannot have walked that fast" is to not move, not to move late.
 *
 * The rates are set from the client's own timings with room over them. Refusing an honest action
 * costs a player a step they took, so the burst is sized to swallow a few seconds of a connection
 * delivering late and all at once, which is what a hiccup looks like from here.
 *
 * Keyed per character rather than per session, for the reason [GrantBudget] is: reconnecting must
 * not hand back a fresh allowance.
 */
class PaceLimit(
    private val burst: Double,
    private val perSecond: Double,
    private val clock: () -> Long = System::nanoTime,
) {

  private data class Bucket(val tokens: Double, val at: Long)

  private val buckets = ConcurrentHashMap<Long, Bucket>()

  /**
   * Spends one token, answering whether there was one.
   *
   * A refusal costs nothing. Deducting anyway would push the bucket below empty and make the next
   * token take longer than the rate says it should, so a client that asked once too often would
   * keep paying for it, and a stream of refusals would hold somebody out indefinitely. The bucket
   * only ever moves down when a caller was actually let through.
   */
  fun allow(characterId: Long): Boolean {
    val now = clock()
    var allowed = false
    buckets.compute(characterId) { _, current ->
      val available =
          if (current == null) burst
          else {
            val elapsed = (now - current.at).coerceAtLeast(0L) / NANOS_PER_SECOND
            (current.tokens + elapsed * perSecond).coerceAtMost(burst)
          }
      allowed = available >= 1.0
      Bucket(if (allowed) available - 1.0 else available, now)
    }
    prune(now)
    return allowed
  }

  /** Drops the bucket for a character that has left, so the table follows the players. */
  fun forget(characterId: Long) {
    buckets.remove(characterId)
  }

  /**
   * A full bucket is indistinguishable from no bucket, so a character that has been quiet for long
   * enough to refill is dropped rather than kept.
   */
  private fun prune(now: Long) {
    if (buckets.size < PRUNE_THRESHOLD) return
    val full = burst / perSecond
    buckets.entries.removeIf { (now - it.value.at) / NANOS_PER_SECOND >= full }
  }

  private companion object {
    const val NANOS_PER_SECOND = 1_000_000_000.0
    const val PRUNE_THRESHOLD = 1024
  }
}
