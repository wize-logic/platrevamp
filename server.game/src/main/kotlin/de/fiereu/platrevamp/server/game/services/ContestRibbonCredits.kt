package de.fiereu.platrevamp.server.game.services

import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.atomic.AtomicInteger
import javax.inject.Inject
import javax.inject.Singleton

/**
 * Contests this character has actually finished and not yet been paid a ribbon for.
 *
 * The ribbon is the rank gate: the party menu refuses a rank above the count of that type's
 * ribbons, so the mask is the one contest value that buys entry to something rather than merely
 * describing a monster. It reaches this server on the battle outcome report like everything else
 * the client's own engine writes, and until now the only thing standing behind it was a rate: one
 * new bit per report, four a minute. That bounds how fast a client can claim the set. It does not
 * ask whether a contest happened at all, so a session that never opened the Contest Hall could
 * still fill the mask, given twenty minutes and nobody to compete against.
 *
 * [ContestService] already knows the answer, and knows it the only honest way there is. Every seat
 * computes the whole contest from the same relayed inputs, and the placements are taken only when
 * every seat that did not walk out reports the same vector. That agreement is the event. This is
 * the note it leaves: one credit per seat when a contest settles, spent by the first new ribbon
 * that turns up afterwards.
 *
 * Kept in memory rather than in a row, because a credit is worth one report that follows within the
 * same play. A restart that loses one costs a player the ribbon for a contest they finished, which
 * is the same thing a disconnect between the last round and the award costs them today.
 */
@Singleton
class ContestRibbonCredits @Inject constructor() {

  private val credits = ConcurrentHashMap<Long, AtomicInteger>()

  /** A contest settled with this character in a seat. */
  fun award(characterId: Long) {
    credits.computeIfAbsent(characterId) { AtomicInteger() }.incrementAndGet()
  }

  /**
   * Spends one credit, answering whether there was one.
   *
   * A character with none has not finished a contest since the last ribbon it was paid, so the
   * ribbon being reported is one no contest produced.
   */
  fun spend(characterId: Long): Boolean {
    val held = credits[characterId] ?: return false
    while (true) {
      val current = held.get()
      if (current <= 0) return false
      if (held.compareAndSet(current, current - 1)) return true
    }
  }

  /** What this character is owed, for the log line that says why a ribbon was refused. */
  fun held(characterId: Long): Int = credits[characterId]?.get() ?: 0

  /** Nothing is owed to a character that has left. */
  fun forget(characterId: Long) {
    credits.remove(characterId)
  }
}
