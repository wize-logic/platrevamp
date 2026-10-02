package de.fiereu.platrevamp.net.game.packets

import de.fiereu.bytecodec.CodecScope
import de.fiereu.bytecodec.PacketCodec
import de.fiereu.bytecodec.S32LE
import de.fiereu.bytecodec.S8
import de.fiereu.bytecodec.U16LE
import de.fiereu.bytecodec.U8
import de.fiereu.bytecodec.bytesPrefixed

/**
 * A link Super Contest: the queue that fills one, and the engine traffic that runs it.
 *
 * A Super Contest against the game's own rivals needs no network at all — the contest system runs
 * out of two overlays and never touches the comm layer unless `isLinkContest` is set. The link mode
 * is the one that does, and what it wants is a group of two to four consoles that can broadcast
 * fourteen commands to each other and step through a shared barrier. This server is that group.
 *
 * The pattern is the Underground's and the link battle's: **this server decides the pairing and
 * then relays without reading**. [KIND_DATA] carries one of the contest's own comm commands whole,
 * id byte and body, and nothing here looks inside one. What the server does own is who is in the
 * contest, which seat each player holds, and — when it is over — whether everyone agrees on who
 * won.
 *
 * **Two opcodes, one packet.** c2s rides `0xC6` and s2c rides `0xCC`, because no single id is free
 * in both directions of both tables any more; `RegisteredItem` already splits the same way. Both
 * are free in both tables, and neither is in retail's `s2c 06 / E0–EF` entity-update family.
 * `mmo/docs/DIVERGENCE.md` carries the row.
 *
 * @param kind which of the eight below.
 * @param sessionId the contest this belongs to. 0 before a seat exists.
 * @param seat which of the up-to-four places this is about: the sender on the way up, the sender
 *   stamped by the server on the way down, and the recipient's own on a [KIND_SEAT]. -1 where the
 *   kind names no seat. A four-party relay cannot infer this the way a two-party one can, which is
 *   why it is a field rather than something the receiver works out.
 * @param payload the kind's own bytes; see each constant.
 */
data class ContestCommPacket(
    val kind: Int,
    val sessionId: Int,
    val seat: Int,
    val payload: ByteArray,
) {
  override fun equals(other: Any?): Boolean =
      other is ContestCommPacket &&
          kind == other.kind &&
          sessionId == other.sessionId &&
          seat == other.seat &&
          payload.contentEquals(other.payload)

  override fun hashCode(): Int =
      ((kind * 31 + sessionId) * 31 + seat) * 31 + payload.contentHashCode()

  companion object {
    /**
     * c2s: put me in the queue for a link contest. `payload[0]` is the contest rank, `payload[1]`
     * the contest type and `payload[2]` the party slot of the Pokemon being entered — the same
     * three the registration desk asks for before an official contest. The rank and type have to
     * match for two players to be in the same contest, so the queue is keyed by the pair.
     */
    const val KIND_QUEUE = 0

    /**
     * bidi: this player is not in the queue.
     *
     * c2s it is the player taking themselves out. s2c it is this server refusing the request or
     * dropping it, and it has to be sent: the client puts itself in the queue optimistically and
     * the Contest Hall's script then waits on the answer, so a refusal that says nothing leaves a
     * player standing at the desk forever. No payload either way; the reason, where there is one a
     * player can act on, goes as an ordinary notice beside it.
     */
    const val KIND_CANCEL = 1

    /**
     * s2c: still waiting. `payload[0]` is how many are in this queue so far and `payload[1]` how
     * many the contest will start with at most, so a screen can say "1 of 4" rather than nothing.
     */
    const val KIND_WAITING = 2

    /**
     * s2c: the contest is starting and this is your place in it. [seat] is this player's own net
     * id. The payload is the rank, the type, the number of human seats, and then one entry per seat
     * in seat order: a flags byte ([SEAT_STORY_CLEARED], [SEAT_NATIONAL_DEX]), a gender byte, and a
     * UTF-16 null-terminated trainer name.
     *
     * The engine fills the remaining places with its own rivals — `Contest_SetUpLinkContest` sets
     * `npcCount = 4 - connectionCount` — so two and three are as valid as four and a queue need not
     * hold anyone waiting for a fourth.
     */
    const val KIND_SEAT = 3

    /**
     * bidi: one of the contest's own comm commands, relayed verbatim. `payload[0]` is the command
     * id (22–37, the table `CommCmd_Init` registers for a contest) and the rest is its body.
     * Neither side of this server reads them.
     *
     * The engine's own ceiling on one of these is 1024 bytes: it asserts that and reassembles into
     * a per-seat buffer of exactly that width. The widest real one is the recorded Chatot cry at
     * 1,005.
     */
    const val KIND_DATA = 4

    /**
     * bidi: a `CommTiming` barrier. `payload[0]` is the sync number. A contest steps through
     * numbers 0, 2, 3, 4, 5–18 and 19–26; a barrier passes when every seated player has announced
     * the same one, which is why this is relayed rather than answered.
     */
    const val KIND_SYNC = 5

    /**
     * bidi: a player is out. c2s when this client leaves a contest that has not finished; s2c to
     * everyone else, with [seat] naming who. The engine's own answer to a console that went away is
     * `CommSys_IsPlayerConnected` turning false for it, so that is what this becomes.
     */
    const val KIND_LEAVE = 6

    /**
     * c2s: what this client computed. The payload is one byte per human seat, in seat order: that
     * seat's placement, 0 for the winner.
     *
     * Every client runs the whole contest from the same relayed inputs, so all of them arrive at
     * the same answer or none of them is right. The server takes the vector only when every human
     * participant reports the same one, and writes nothing at all when they disagree — a
     * disagreement means the engines were not in the same contest, and guessing which one to
     * believe is worse than recording neither.
     */
    const val KIND_RESULT = 7

    /** [KIND_SEAT] flags: this seat's player has finished the main story. */
    const val SEAT_STORY_CLEARED = 0x01

    /** [KIND_SEAT] flags: this seat's player has the National Dex. */
    const val SEAT_NATIONAL_DEX = 0x02

    /** The engine's own number of contestants, human and rival together. */
    const val CONTEST_PARTICIPANTS = 4

    /** The engine's own ceiling on one relayed command, asserted in `sub_02095B04`. */
    const val MAX_DATA_BYTES = 1024
  }
}

object ContestCommPacketCodec : PacketCodec<ContestCommPacket>() {
  override fun CodecScope<ContestCommPacket>.body(): ContestCommPacket {
    val kind = field(U8) { it.kind }
    val sessionId = field(S32LE) { it.sessionId }
    val seat = field(S8) { it.seat.toByte() }
    val payload = field(bytesPrefixed(U16LE)) { it.payload }
    return ContestCommPacket(kind, sessionId, seat.toInt(), payload)
  }
}
