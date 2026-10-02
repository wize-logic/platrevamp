package de.fiereu.platrevamp.net.game.packets

import de.fiereu.bytecodec.CodecScope
import de.fiereu.bytecodec.PacketCodec
import de.fiereu.bytecodec.U16LE

/**
 * The Y-registered key item, [itemId] 0 for none.
 *
 * The register itself is the engine's own bag screen; this is the record and the seat of it, which
 * is why the same body runs both ways on two ids:
 * - **c2s (0xDC)** reports what the bag screen just registered, a statement like
 *   [BagDeltaPacket]'s: the write has already landed in the client's save block and nothing is
 *   awaited.
 * - **s2c (0xDD)** is the seat at join, absolute like the script state's: what the server holds is
 *   what the character has, none included.
 *
 * This packet is not retail's; see `mmo/docs/DIVERGENCE.md`. Two ids rather than one because no id
 * is free in both directions of both tables any more (SURFACES.md, "The declared gaps").
 */
data class RegisteredItemPacket(
    val itemId: Int,
)

object RegisteredItemPacketCodec : PacketCodec<RegisteredItemPacket>() {
  override fun CodecScope<RegisteredItemPacket>.body(): RegisteredItemPacket {
    val itemId = field(U16LE) { it.itemId }
    return RegisteredItemPacket(itemId)
  }
}
