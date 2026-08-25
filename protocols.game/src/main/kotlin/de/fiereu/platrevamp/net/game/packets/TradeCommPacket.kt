package de.fiereu.platrevamp.net.game.packets

import de.fiereu.bytecodec.CodecScope
import de.fiereu.bytecodec.PacketCodec
import de.fiereu.bytecodec.S16LE
import de.fiereu.bytecodec.S8
import de.fiereu.bytecodec.U16LE
import de.fiereu.bytecodec.bytesPrefixed

/**
 * One relayed message of the engine's own trade scene (bidi 0xBF, ours). Two engines run retail's
 * trade table and animation between them the way two linked consoles do, and this is the wire: a
 * comm command's id and body ([channel] 0), or a timing-sync marker ([channel] 1, the sync number
 * in [command]). Neither the server nor this codec reads a body — its meaning belongs to the two
 * engines, exactly as a link battle's blobs do on 0xC7.
 */
data class TradeCommPacket(
    val channel: Byte,
    val command: Short,
    val payload: ByteArray,
) {
  override fun equals(other: Any?): Boolean =
      other is TradeCommPacket &&
          channel == other.channel &&
          command == other.command &&
          payload.contentEquals(other.payload)

  override fun hashCode(): Int =
      (channel.toInt() * 31 + command.toInt()) * 31 + payload.contentHashCode()

  companion object {
    const val CHANNEL_COMMAND: Byte = 0
    const val CHANNEL_SYNC: Byte = 1
  }
}

object TradeCommPacketCodec : PacketCodec<TradeCommPacket>() {
  override fun CodecScope<TradeCommPacket>.body(): TradeCommPacket {
    val channel = field(S8) { it.channel }
    val command = field(S16LE) { it.command }
    val payload = field(bytesPrefixed(U16LE)) { it.payload }
    return TradeCommPacket(channel, command, payload)
  }
}
