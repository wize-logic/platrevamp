package de.fiereu.platrevamp.net.game.packets

import de.fiereu.bytecodec.Bool
import de.fiereu.bytecodec.CodecScope
import de.fiereu.bytecodec.PacketCodec

/**
 * Who runs a field script for this session.
 *
 * The fused client carries the game's own script VM and runs a map's entry, on-frame and coordinate
 * scripts itself; the headless CLI has no engine and therefore no VM, so for it the server's own
 * ported corpus is still the only thing that can run a cutscene. Both connect to the same server,
 * so neither an environment variable nor a build flag can answer this — the session has to say.
 *
 * Sent once, immediately in front of [RequestPlayerPacket], because that request is what makes the
 * server start the map's entry script. Ordered on the same stream, so there is no window in which
 * both halves would run one scene. A session that never sends it is one whose scripts the server
 * owns, which keeps every existing client working unchanged.
 *
 * This packet is not retail's; see `mmo/docs/DIVERGENCE.md`.
 */
data class ClientScriptOwnershipPacket(val clientRunsFieldScripts: Boolean)

object ClientScriptOwnershipPacketCodec : PacketCodec<ClientScriptOwnershipPacket>() {
  override fun CodecScope<ClientScriptOwnershipPacket>.body(): ClientScriptOwnershipPacket {
    val runs = field(Bool) { it.clientRunsFieldScripts }
    return ClientScriptOwnershipPacket(runs)
  }
}
