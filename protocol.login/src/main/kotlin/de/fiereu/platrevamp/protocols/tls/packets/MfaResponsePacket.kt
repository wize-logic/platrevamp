package de.fiereu.platrevamp.protocols.tls.packets

import de.fiereu.platrevamp.protocols.PacketDeserializer
import de.fiereu.platrevamp.protocols.PacketSerializer
import de.fiereu.platrevamp.protocols.readUtf16LE
import de.fiereu.platrevamp.protocols.writeUtf16LE
import io.netty.buffer.ByteBuf

data class MfaResponsePacket(
  val mfaCode: String
)

class MfaResponsePacketSerializer : PacketSerializer<MfaResponsePacket> {
  override fun serialize(packet: MfaResponsePacket, buffer: ByteBuf) {
    buffer.writeUtf16LE(packet.mfaCode)
  }
}

class MfaResponsePacketDeserializer : PacketDeserializer<MfaResponsePacket> {
  override fun deserialize(buffer: ByteBuf): MfaResponsePacket {
    val mfaCode = buffer.readUtf16LE()
    return MfaResponsePacket(mfaCode)
  }
}