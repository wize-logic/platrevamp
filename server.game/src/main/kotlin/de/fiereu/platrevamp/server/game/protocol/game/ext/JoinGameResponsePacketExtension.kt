package de.fiereu.platrevamp.server.game.protocol.game.ext

import de.fiereu.platrevamp.protocols.game.packets.JoinGamePacket
import de.fiereu.platrevamp.protocols.game.packets.builders.JoinResponsePacketBuilder
import de.fiereu.platrevamp.server.protocol.PacketEvent
import de.fiereu.platrevamp.server.protocol.respond

fun PacketEvent<JoinGamePacket>.reject() {
  this.respond(JoinResponsePacketBuilder.reject())
}

fun PacketEvent<JoinGamePacket>.accept() = JoinResponsePacketBuilder.accept()

fun JoinResponsePacketBuilder.buildAndRespond(event: PacketEvent<JoinGamePacket>) {
  event.respond(this.build())
}
