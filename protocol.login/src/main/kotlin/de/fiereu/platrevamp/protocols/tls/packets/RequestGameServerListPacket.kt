package de.fiereu.platrevamp.protocols.tls.packets

import de.fiereu.platrevamp.protocols.PacketDeserializer
import de.fiereu.platrevamp.protocols.PacketSerializer
import io.netty.buffer.ByteBuf

class RequestGameServerListPacket

class RequestGameServerListPacketSerializer : PacketSerializer<RequestGameServerListPacket> {
  override fun serialize(packet: RequestGameServerListPacket, buffer: ByteBuf) {
    // No data to serialize
  }
}

class RequestGameServerListPacketDeserializer : PacketDeserializer<RequestGameServerListPacket> {
  override fun deserialize(buffer: ByteBuf): RequestGameServerListPacket {
    // No data to deserialize
    return RequestGameServerListPacket()
  }
}
