package de.fiereu.platrevamp.protocols.game.packets

import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.protocols.PacketDeserializer
import de.fiereu.platrevamp.protocols.PacketSerializer
import io.netty.buffer.ByteBuf

data class FaceDirectionPacket(
    val direction: Direction,
)

class FaceDirectionSerializer : PacketSerializer<FaceDirectionPacket> {
  override fun serialize(packet: FaceDirectionPacket, buffer: ByteBuf) {
    buffer.writeByte(packet.direction.ordinal)
  }
}

class FaceDirectionDeserializer : PacketDeserializer<FaceDirectionPacket> {
  override fun deserialize(buffer: ByteBuf): FaceDirectionPacket {
    val direction = Direction.entries[buffer.readByte().toInt()]
    return FaceDirectionPacket(direction)
  }
}
