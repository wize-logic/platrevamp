package de.fiereu.platrevamp.server.login.protocol.login.ext

import de.fiereu.platrevamp.common.enums.LoginState
import de.fiereu.platrevamp.protocols.tls.packets.JoinGameServerPacket
import de.fiereu.platrevamp.protocols.tls.packets.builders.AuthedPacketBuilder
import de.fiereu.platrevamp.protocols.tls.packets.builders.GameServerNodesPacketBuilder
import de.fiereu.platrevamp.server.protocol.PacketEvent
import de.fiereu.platrevamp.server.protocol.respond

fun PacketEvent<JoinGameServerPacket>.respondWithErrorState(state: LoginState) {
  this.respond(GameServerNodesPacketBuilder.forState(state))
}

fun PacketEvent<JoinGameServerPacket>.respondForAuthedUser(
    userId: Int,
    sessionToken: ByteArray
): AuthedPacketBuilder {
  return GameServerNodesPacketBuilder.forAuthedUser(
      userId = userId, sessionToken = sessionToken, gameServerId = this.packet.gameServerId)
}

fun AuthedPacketBuilder.respondTo(event: PacketEvent<*>) {
  event.respond(this.build())
}
