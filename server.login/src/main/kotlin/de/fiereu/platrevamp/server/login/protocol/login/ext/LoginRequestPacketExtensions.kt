package de.fiereu.platrevamp.server.login.protocol.login.ext

import de.fiereu.platrevamp.common.enums.LoginState
import de.fiereu.platrevamp.protocols.tls.packets.LoginRequestPacket
import de.fiereu.platrevamp.protocols.tls.packets.builders.LoginResponsePacketBuilder
import de.fiereu.platrevamp.server.protocol.PacketEvent
import de.fiereu.platrevamp.server.protocol.respond
import java.time.LocalDateTime

fun PacketEvent<LoginRequestPacket>.respondWithState(state: LoginState) {
  this.respond(LoginResponsePacketBuilder.withState(state))
}

fun PacketEvent<LoginRequestPacket>.respondWithRateLimit(
    state: LoginState,
    ratelimitEnd: LocalDateTime
) {
  this.respond(LoginResponsePacketBuilder.withRateLimit(state, ratelimitEnd))
}
