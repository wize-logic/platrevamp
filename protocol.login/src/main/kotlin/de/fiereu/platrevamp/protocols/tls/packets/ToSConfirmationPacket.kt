package de.fiereu.platrevamp.protocols.tls.packets

import de.fiereu.platrevamp.protocols.PacketDeserializer
import de.fiereu.platrevamp.protocols.PacketSerializer
import io.netty.buffer.ByteBuf

data class ToSConfirmationPacket(
  val confirmationKey: Byte
)

class ToSConfirmationPacketSerializer : PacketSerializer<ToSConfirmationPacket> {
  override fun serialize(packet: ToSConfirmationPacket, buffer: ByteBuf) {
    buffer.writeByte(packet.confirmationKey.toInt())
  }
}

class ToSConfirmationPacketDeserializer : PacketDeserializer<ToSConfirmationPacket> {
  override fun deserialize(buffer: ByteBuf): ToSConfirmationPacket {
    val confirmationKey = buffer.readByte()
    return ToSConfirmationPacket(confirmationKey)
  }
}