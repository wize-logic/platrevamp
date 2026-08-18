package de.fiereu.platrevamp.net.game.packets

import de.fiereu.bytecodec.CodecScope
import de.fiereu.bytecodec.PacketCodec
import de.fiereu.bytecodec.S64LE

/** 31914 `f/f4.d02`: the mail id of the row that was opened. */
data class MailDetailRequestPacket(
    val mailId: Long,
)

object MailDetailRequestPacketCodec : PacketCodec<MailDetailRequestPacket>() {
  override fun CodecScope<MailDetailRequestPacket>.body(): MailDetailRequestPacket {
    val mailId = field(S64LE) { it.mailId }
    return MailDetailRequestPacket(mailId)
  }
}
