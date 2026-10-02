package de.fiereu.platrevamp.net.game.packets

import de.fiereu.bytecodec.*

/**
 * The engine's own arithmetic consumed or gained an item, and this is the record of it.
 *
 * A session's bag is a display of the server's, so the engine's local writes are refused — but a
 * refused write is still the engine saying what a potion drunk, a ball thrown, an item tossed or a
 * script's gift meant to happen. [delta] is signed: negative consumes, positive gains. Shop buys
 * and sells never arrive this way; each is already an RPC of its own.
 *
 * This packet is not retail's; see `mmo/docs/DIVERGENCE.md`.
 */
data class BagDeltaPacket(
    val itemId: Int,
    val delta: Int,
)

object BagDeltaPacketCodec : PacketCodec<BagDeltaPacket>() {
  override fun CodecScope<BagDeltaPacket>.body(): BagDeltaPacket {
    val itemId = field(U16LE) { it.itemId }
    val delta = field(S16LE) { it.delta.toShort() }
    return BagDeltaPacket(itemId, delta.toInt())
  }
}
