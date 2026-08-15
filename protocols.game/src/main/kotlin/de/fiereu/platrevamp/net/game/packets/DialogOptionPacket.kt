package de.fiereu.platrevamp.net.game.packets

import de.fiereu.bytecodec.CodecScope
import de.fiereu.bytecodec.PacketCodec
import de.fiereu.bytecodec.S32LE
import de.fiereu.bytecodec.S64LE
import de.fiereu.bytecodec.U16LE

/**
 * Sent when the player picks a target for an item chosen from the bag outside battle -- the party
 * member the item is being used on.
 *
 * Decoded from a capture of "use a Potion on the starter":
 * `26 | 9913 | 00c00a0fef290120 | 01 00 ff 00` -- item 0x1399 (5017, POTION) and the target's
 * stored monster id, fourteen body bytes in all.
 *
 * The trailing word is not understood yet -- one sample, holding 0x00ff0001 -- so it is carried
 * verbatim rather than guessed at, which keeps the packet round-tripping byte-for-byte until
 * more samples (other item kinds, other targets) say what it means.
 */
data class DialogOptionPacket(
    val itemId: Int,
    val targetEntityId: Long,
    val trailer: Int = TRAILER_SAMPLE,
) {
  companion object {
    /** The only value observed so far, from the Potion capture. */
    const val TRAILER_SAMPLE: Int = 0x00FF0001
  }
}

object DialogOptionPacketCodec : PacketCodec<DialogOptionPacket>() {
  override fun CodecScope<DialogOptionPacket>.body(): DialogOptionPacket {
    val itemId = field(U16LE) { it.itemId }
    val targetEntityId = field(S64LE) { it.targetEntityId }
    val trailer = field(S32LE) { it.trailer }
    return DialogOptionPacket(itemId, targetEntityId, trailer)
  }
}
