package de.fiereu.platrevamp.server.game.matchmaking

import de.fiereu.platrevamp.common.pvp.Clause
import de.fiereu.platrevamp.common.pvp.ClauseSite
import de.fiereu.platrevamp.common.pvp.MatchmakingQueue
import de.fiereu.platrevamp.common.pvp.TierGroup

/** One clause as a queue sets it. [value] is the number the four that take one are given. */
data class ClauseSetting(val clause: Clause, val value: Int = 0) {
  init {
    require(clause.takesNumber || value == 0) { "$clause takes no number, but was given $value" }
  }
}

/**
 * What a queue checks a party against.
 *
 * These are **ours**. The specification holds a format table server-side and its client never sees
 * one, so there is nothing to port: what each queue bans, at what level and in what party shape is
 * a decision this project makes and writes down. The shapes are the specification's -- a check
 * group and a clause list -- so a measured table can replace these without moving anything else.
 *
 * They are Kotlin rather than a data file on purpose, for now: the tier table has to move without a
 * release because it is watched and argued about, and a queue's clause list is neither. That
 * changes the day the queue is something an operator configures.
 */
data class QueueRules(
    val queue: MatchmakingQueue,
    val checkGroup: TierGroup,
    val clauses: List<ClauseSetting>,
    /**
     * Whether a party holding a monster brought in from an offline save may enter.
     *
     * Ours, and not a [Clause]: the competitive wire numbers exactly thirteen clauses and names
     * each one out of a string table the client already holds, so a fourteenth would be a byte and
     * two sentences invented for a client that cannot render either. It rides here instead, on by
     * default for every ranked queue and off for every unranked one, because a ranked result moves
     * a rating that everybody else is measured against while an unranked one is two people agreeing
     * to a battle.
     */
    val noOfflineOrigin: Boolean = queue.ranked,
) {
  /** The clauses this queue expects the team check to answer for. */
  val teamClauses: List<ClauseSetting>
    get() = clauses.filter { it.clause.enforcedBy == ClauseSite.TEAM }

  companion object {
    /** The clauses every competitive queue here runs, before its own tiering. */
    private val STANDARD =
        listOf(
            ClauseSetting(Clause.EVASION),
            ClauseSetting(Clause.SLEEP),
            ClauseSetting(Clause.OHKO),
            ClauseSetting(Clause.UNIQUE_SPECIES),
            ClauseSetting(Clause.EXACT_PARTY_SIZE, 6),
            ClauseSetting(Clause.MAXIMUM_LEVEL, 50),
            ClauseSetting(Clause.MINIMUM_LEVEL, 50),
        )

    private fun standing(queue: MatchmakingQueue, group: TierGroup) =
        QueueRules(queue, group, STANDARD)

    /**
     * The queues this server will open, and what each one is.
     *
     * **Only the unranked half.** A ranked queue owes its players two things this server does not
     * have: a rating that a finished match moves, and a Battle Point fee that is taken from a
     * selected participant and given back when a round fails to pair them. Opening one before
     * either exists would be a queue that says it is ranked and is not, so the ranked ten stay
     * closed until they are both there.
     *
     * Randoms hands the player a team rather than taking theirs, so it waits for the rental step,
     * and the seasonal queues wait for a season.
     */
    val ALL: List<QueueRules> =
        listOf(
            standing(MatchmakingQueue.OVER_USED, TierGroup.OVER_USED),
            standing(MatchmakingQueue.UNDER_USED, TierGroup.UNDER_USED),
            standing(MatchmakingQueue.NEVER_USED, TierGroup.NEVER_USED),
            standing(MatchmakingQueue.DOUBLES_OFFICIAL, TierGroup.DOUBLES_OFFICIAL),
        )

    fun of(queue: MatchmakingQueue): QueueRules? = ALL.firstOrNull { it.queue == queue }
  }
}
