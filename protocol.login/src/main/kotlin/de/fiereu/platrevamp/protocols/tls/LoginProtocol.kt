package de.fiereu.platrevamp.protocols.tls

import de.fiereu.platrevamp.protocols.Protocol
import de.fiereu.platrevamp.protocols.incomingPacket
import de.fiereu.platrevamp.protocols.outgoingPacket
import de.fiereu.platrevamp.protocols.tls.packets.GameServerNodesPacket
import de.fiereu.platrevamp.protocols.tls.packets.GameServerNodesPacketDeserializer
import de.fiereu.platrevamp.protocols.tls.packets.GameServerNodesPacketSerializer
import de.fiereu.platrevamp.protocols.tls.packets.JoinGameServerPacket
import de.fiereu.platrevamp.protocols.tls.packets.JoinGameServerPacketDeserializer
import de.fiereu.platrevamp.protocols.tls.packets.JoinGameServerPacketSerializer
import de.fiereu.platrevamp.protocols.tls.packets.LoginRequestPacket
import de.fiereu.platrevamp.protocols.tls.packets.LoginRequestPacketDeserializer
import de.fiereu.platrevamp.protocols.tls.packets.LoginRequestPacketSerializer
import de.fiereu.platrevamp.protocols.tls.packets.LoginResponsePacket
import de.fiereu.platrevamp.protocols.tls.packets.LoginResponsePacketDeserializer
import de.fiereu.platrevamp.protocols.tls.packets.LoginResponsePacketSerializer
import de.fiereu.platrevamp.protocols.tls.packets.RequestGameServerListPacket
import de.fiereu.platrevamp.protocols.tls.packets.RequestGameServerListPacketDeserializer
import de.fiereu.platrevamp.protocols.tls.packets.RequestGameServerListPacketSerializer
import de.fiereu.platrevamp.protocols.tls.packets.GameServerListPacket
import de.fiereu.platrevamp.protocols.tls.packets.GameServerListPacketDeserializer
import de.fiereu.platrevamp.protocols.tls.packets.GameServerListPacketSerializer
import de.fiereu.platrevamp.protocols.tls.packets.ToSConfirmationPacket
import de.fiereu.platrevamp.protocols.tls.packets.ToSConfirmationPacketDeserializer
import de.fiereu.platrevamp.protocols.tls.packets.ToSConfirmationPacketSerializer
import de.fiereu.platrevamp.protocols.tls.packets.LoginKickPacket
import de.fiereu.platrevamp.protocols.tls.packets.LoginKickPacketDeserializer
import de.fiereu.platrevamp.protocols.tls.packets.LoginKickPacketSerializer
import de.fiereu.platrevamp.protocols.tls.packets.SentCredentialsPacket
import de.fiereu.platrevamp.protocols.tls.packets.SentCredentialsPacketDeserializer
import de.fiereu.platrevamp.protocols.tls.packets.SentCredentialsPacketSerializer
import de.fiereu.platrevamp.protocols.tls.packets.MfaChallengePacket
import de.fiereu.platrevamp.protocols.tls.packets.MfaChallengePacketDeserializer
import de.fiereu.platrevamp.protocols.tls.packets.MfaChallengePacketSerializer
import de.fiereu.platrevamp.protocols.tls.packets.MfaResponsePacket
import de.fiereu.platrevamp.protocols.tls.packets.MfaResponsePacketDeserializer
import de.fiereu.platrevamp.protocols.tls.packets.MfaResponsePacketSerializer
import de.fiereu.platrevamp.protocols.tls.packets.ToSPacket
import de.fiereu.platrevamp.protocols.tls.packets.ToSPacketDeserializer
import de.fiereu.platrevamp.protocols.tls.packets.ToSPacketSerializer
import de.fiereu.platrevamp.protocols.tls.packets.ExistingSessionPacket
import de.fiereu.platrevamp.protocols.tls.packets.SentExistingSessionPacketDeserializer
import de.fiereu.platrevamp.protocols.tls.packets.SentExistingSessionPacketSerializer

/**
 * Login Protocol implementation. This protocol handles the login process after the TLS handshake is
 * complete.
 */
abstract class LoginProtocol() : Protocol() {
  override val async: Boolean
    get() = true
}

class LoginServerProtocol() : LoginProtocol() {
  init {
    outgoingPacket(0x01u, LoginResponsePacket::class, LoginResponsePacketSerializer())
    incomingPacket(0x02u, RequestGameServerListPacketDeserializer())
    incomingPacket(0x03u, JoinGameServerPacketDeserializer())
    outgoingPacket(0x03u, GameServerNodesPacket::class, GameServerNodesPacketSerializer())
    incomingPacket(0x04u, ToSConfirmationPacketDeserializer())
    outgoingPacket(0x05u, LoginKickPacket::class, LoginKickPacketSerializer())
    outgoingPacket(0x07u, SentCredentialsPacket::class, SentCredentialsPacketSerializer())
    outgoingPacket(0x08u, MfaChallengePacket::class, MfaChallengePacketSerializer())
    incomingPacket(0x08u, MfaResponsePacketDeserializer())
    incomingPacket(0x11u, LoginRequestPacketDeserializer())
    outgoingPacket(0x14u, ToSPacket::class, ToSPacketSerializer())
    outgoingPacket(0x22u, GameServerListPacket::class, GameServerListPacketSerializer())
    outgoingPacket(0x26u, ExistingSessionPacket::class, SentExistingSessionPacketSerializer())
  }
}

class LoginClientProtocol() : LoginProtocol() {
  init {
    incomingPacket(0x01u, LoginResponsePacketDeserializer())
    outgoingPacket(0x02u, RequestGameServerListPacket::class, RequestGameServerListPacketSerializer())
    outgoingPacket(0x03u, JoinGameServerPacket::class, JoinGameServerPacketSerializer())
    incomingPacket(0x03u, GameServerNodesPacketDeserializer())
    outgoingPacket(0x04u, ToSConfirmationPacket::class, ToSConfirmationPacketSerializer())
    incomingPacket(0x05u, LoginKickPacketDeserializer())
    incomingPacket(0x07u, SentCredentialsPacketDeserializer())
    incomingPacket(0x08u, MfaChallengePacketDeserializer())
    outgoingPacket(0x08u, MfaResponsePacket::class, MfaResponsePacketSerializer())
    outgoingPacket(0x11u, LoginRequestPacket::class, LoginRequestPacketSerializer())
    incomingPacket(0x14u, ToSPacketDeserializer())
    incomingPacket(0x22u, GameServerListPacketDeserializer())
    incomingPacket(0x26u, SentExistingSessionPacketDeserializer())
  }
}
