package de.fiereu.platrevamp.net.game.packets.matchmaking

import de.fiereu.bytecodec.*

/**
 * What a signup was answered with.
 *
 * A negative leading count means the answer is about one tournament, whose id follows; otherwise
 * that many queue bytes follow, and they are the queues the player is now in. [outcome] is the
 * refusal code, and only a violated-clause outcome carries [clause] after it.
 *
 * The value in the middle fills the blank in the two sentences that have one -- a badge count and a
 * restriction's duration.
 *
 * This is s2c 0x48, which was bound as a battle action result until the group was read against the
 * window that actually receives it. The clause byte used to be read on outcome 0 rather than on the
 * clause outcome, so an accepted signup consumed a byte that was not there and a refused one lost
 * the clause it was refused for.
 */
data class MatchmakingSignupResultPacket(
    val queueCount: Byte,
    val queues: List<Byte>,
    val tournamentId: Long,
    val value: Int,
    val outcome: Byte,
    val clause: Byte?,
) {
  companion object {
    /** The one outcome whose body carries a clause; retail's own `PA0` byte for it. */
    const val OUTCOME_CLAUSE_VIOLATED: Int = 5
  }
}

object MatchmakingSignupResultPacketCodec : PacketCodec<MatchmakingSignupResultPacket>() {
  override fun CodecScope<MatchmakingSignupResultPacket>.body(): MatchmakingSignupResultPacket {
    val queueCount = field(S8) { it.queueCount }
    val queues = ArrayList<Byte>()
    var tournamentId = 0L
    if (queueCount < 0) {
      tournamentId = field(S64LE) { it.tournamentId }
    } else {
      repeat(queueCount.toInt()) { i -> queues.add(field(S8) { p -> p.queues[i] }) }
    }
    val value = field(S32LE) { it.value }
    val outcome = field(S8) { it.outcome }
    val clause =
        if (outcome.toInt() == MatchmakingSignupResultPacket.OUTCOME_CLAUSE_VIOLATED)
            field(S8) { it.clause!! }
        else null
    return MatchmakingSignupResultPacket(queueCount, queues, tournamentId, value, outcome, clause)
  }
}
