package de.fiereu.platrevamp.net.game.packets

import de.fiereu.bytecodec.*

/**
 * The engine's own arithmetic spent or earned cash, and this is the record of it.
 *
 * A session's wallet is a display of the server's, and with the field scripts local, a mart's clerk
 * is the engine's own shop: its purchase takes the money through `TrainerInfo_TakeMoney` and its
 * sale pays through `TrainerInfo_GiveMoney`, neither of which the server would otherwise hear.
 * [delta] is signed: negative spends, positive earns. The server-shop RPC flow never arrives this
 * way; it pays inside its own exchange.
 *
 * This packet is not retail's; see `mmo/docs/DIVERGENCE.md`.
 */
data class MoneyDeltaPacket(
    val delta: Int,
)

object MoneyDeltaPacketCodec : PacketCodec<MoneyDeltaPacket>() {
  override fun CodecScope<MoneyDeltaPacket>.body(): MoneyDeltaPacket {
    val delta = field(S32LE) { it.delta }
    return MoneyDeltaPacket(delta)
  }
}
