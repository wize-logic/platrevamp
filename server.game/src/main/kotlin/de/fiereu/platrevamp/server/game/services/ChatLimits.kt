package de.fiereu.platrevamp.server.game.services

import io.github.oshai.kotlinlogging.KotlinLogging
import javax.inject.Inject
import javax.inject.Singleton

private val log = KotlinLogging.logger {}

/**
 * The longest line this server passes on, which is `MMO_CHAT_TEXT_MAX`, the client's own ceiling.
 *
 * A line is copied to every session that can hear it, so its length is multiplied before it leaves.
 * The codec reads a null-terminated string with no ceiling of its own, so one full frame is about
 * 32,000 characters and nothing between there and here shortened it. Cut rather than refused: the
 * client cannot exceed this, so a line that does was built by something else, and cutting it costs
 * a real player nothing.
 */
private const val MAX_CHAT_CHARS = 128

/**
 * How long a line may be and how fast one may be sent, for every way of saying something.
 *
 * One object rather than a rule per channel, because there are three ways in and they were not the
 * same: ordinary chat was cut and paced, a `/` command was neither -- it is answered before the
 * pace is consulted, so commands were the one thing on this wire with no rate at all -- and battle
 * chat rides its own packet ([BattleService.onBattleChat]) and had never been through either. A
 * player in a battle could send a full frame of text to their opponent as fast as the socket ran.
 *
 * The bucket is per character rather than per gesture, so the three of them share one allowance and
 * a player cannot get three times the rate by alternating.
 */
@Singleton
class ChatLimits @Inject constructor(private val violations: ViolationLog) {

  /**
   * How fast a player may say things.
   *
   * A line is copied to every session on its channel, so a global one costs the server the number
   * of players online for every packet the sender pays for. That is the largest amplification on
   * this wire. One a second with six in hand is faster than anybody types and far slower than a
   * socket.
   */
  private val pace = PaceLimit(burst = 6.0, perSecond = 1.0)

  /** Whether this character may say something now. A refusal is recorded and nothing is sent. */
  fun allow(characterId: Long): Boolean {
    if (pace.allow(characterId)) return true
    violations.record(
        characterId, ViolationLog.Kind.IMPOSSIBLE_PACE, "is talking faster than anybody types")
    return false
  }

  /** The line, shortened to what a client could have typed. */
  fun cut(characterId: Long?, text: String): String {
    if (text.length <= MAX_CHAT_CHARS) return text
    log.warn { "char=$characterId sent a ${text.length} character line, cut to $MAX_CHAT_CHARS" }
    return text.take(MAX_CHAT_CHARS)
  }
}
