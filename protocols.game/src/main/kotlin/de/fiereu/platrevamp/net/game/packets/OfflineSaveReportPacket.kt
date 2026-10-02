package de.fiereu.platrevamp.net.game.packets

import de.fiereu.bytecodec.*

/**
 * One piece of a blob a client is offering about its offline play.
 *
 * A whole character is far larger than one packet: six in the party, up to eighteen boxes of
 * thirty, a bag of a thousand lines and the engine's own save blocks. So the report is one blob cut
 * into pieces, each piece numbered, and the last one saying so. The server holds the pieces for one
 * session, joins them when the last arrives, and reads the blob out of the result.
 *
 * **Two blobs share this channel and neither needs an opcode of its own**: the save report itself,
 * and the chain of session records offered as evidence for it. Each opens with a length-prefixed
 * four-byte magic of its own -- `OMIR` and `OMCH` -- so the far end knows which it has joined
 * before it reads a field of either, and a blob that names itself something else is refused rather
 * than read as the wrong one. Spending a second opcode on the discriminator would have spent one of
 * the last ids either table leaves free, to say something the bytes already say.
 *
 * The pieces are numbered rather than merely ordered because the join must be refused rather than
 * silently mis-assembled if one is lost: a report assembled out of order is a character.
 *
 * This packet is not retail's. 31914 has no offline play at all -- its save is the server's record
 * and there is nothing to bring anywhere -- so there is no shape to follow here; see
 * `mmo/docs/DIVERGENCE.md`.
 */
data class OfflineSaveReportPacket(
    /** 0 for the first piece, then one up. */
    val sequence: Int,
    /** True on the piece that completes the report. */
    val last: Boolean,
    val chunk: ByteArray,
) {
  override fun equals(other: Any?): Boolean =
      other is OfflineSaveReportPacket &&
          sequence == other.sequence &&
          last == other.last &&
          chunk.contentEquals(other.chunk)

  override fun hashCode(): Int = (sequence * 31 + last.hashCode()) * 31 + chunk.contentHashCode()
}

object OfflineSaveReportPacketCodec : PacketCodec<OfflineSaveReportPacket>() {
  override fun CodecScope<OfflineSaveReportPacket>.body(): OfflineSaveReportPacket {
    val sequence = field(U16LE) { it.sequence }
    val last = field(Bool) { it.last }
    val chunk = field(bytesPrefixed(U16LE)) { it.chunk }
    return OfflineSaveReportPacket(sequence, last, chunk)
  }
}
