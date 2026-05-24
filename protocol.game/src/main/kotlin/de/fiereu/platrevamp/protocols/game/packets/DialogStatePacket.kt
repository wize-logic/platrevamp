package de.fiereu.platrevamp.protocols.game.packets

import de.fiereu.platrevamp.protocols.PacketDeserializer
import de.fiereu.platrevamp.protocols.PacketSerializer
import io.netty.buffer.ByteBuf

data class DialogStatePacket(val active: Boolean)

class DialogStateSerializer : PacketSerializer<DialogStatePacket> {
  override fun serialize(packet: DialogStatePacket, buffer: ByteBuf) {
    buffer.writeBoolean(packet.active)
  }
}

class DialogStateDeserializer : PacketDeserializer<DialogStatePacket> {
  override fun deserialize(buffer: ByteBuf): DialogStatePacket {
    return DialogStatePacket(buffer.readBoolean())
  }
}
