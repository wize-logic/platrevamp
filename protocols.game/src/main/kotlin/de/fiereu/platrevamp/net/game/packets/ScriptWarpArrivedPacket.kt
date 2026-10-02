package de.fiereu.platrevamp.net.game.packets

import de.fiereu.bytecodec.CodecScope
import de.fiereu.bytecodec.PacketCodec
import de.fiereu.bytecodec.S16LE
import de.fiereu.bytecodec.S32LE
import de.fiereu.bytecodec.U8

/**
 * The client has already changed map on its own and is saying where it landed.
 *
 * A local script's `warp`, and a door taken with local warps on, both change the map inside the
 * client — the engine's script VM and its own connection table are what run them now. Neither
 * arrives as a request the server may refuse: the destination is built and the player is standing
 * on it by the time this is sent, so the server's part is to move its record of where they are,
 * leave the old map's observers and enter the new one's. It does not answer with a map to load.
 *
 * [mapHeaderId] is the engine's own header id, which splits into the wire's bank/map pair as `bank
 * = header shr 8` and `map = header and 0xFF`. [direction] is the wire facing, the same 0..3
 * [MovementPacket] carries.
 *
 * This packet is not retail's; see `mmo/docs/DIVERGENCE.md`.
 */
data class ScriptWarpArrivedPacket(
    val mapHeaderId: Int,
    val x: Short,
    val y: Short,
    val direction: Int,
)

object ScriptWarpArrivedPacketCodec : PacketCodec<ScriptWarpArrivedPacket>() {
  override fun CodecScope<ScriptWarpArrivedPacket>.body(): ScriptWarpArrivedPacket {
    val mapHeaderId = field(S32LE) { it.mapHeaderId }
    val x = field(S16LE) { it.x }
    val y = field(S16LE) { it.y }
    val direction = field(U8) { it.direction }
    return ScriptWarpArrivedPacket(mapHeaderId, x, y, direction)
  }
}
