package de.fiereu.platrevamp.net.game.packets

import de.fiereu.bytecodec.CodecScope
import de.fiereu.bytecodec.PacketCodec
import de.fiereu.bytecodec.S16LE
import de.fiereu.bytecodec.U8
import de.fiereu.platrevamp.common.enums.Direction

/**
 * One step, from the tile it left.
 *
 * [tiles] is how many tiles the step covered. A walk covers one and the captured retail bodies only
 * ever carry one, so it rides in two bits the retail state byte leaves clear and zero still reads
 * as one: nothing that spoke this packet before says anything different now. It is here because a
 * Sinnoh map has moves the GBA-era body has no shape for -- a Distortion World gap is crossed three
 * tiles at a time and a bike ramp throws the rider either one or three, and which of the two is the
 * cycling gear, which is not on the wire. The client knows the count exactly, because the engine
 * hands it the movement action; the server does not trust it, it checks the terrain authorises a
 * step that long (`MapEventLayout.stepLanding`). See mmo/docs/DIVERGENCE.md.
 */
data class MovementPacket(
    val x: Int,
    val y: Int,
    val direction: Direction,
    val running: Boolean = false,
    val tiles: Int = 1,
)

object MovementPacketCodec : PacketCodec<MovementPacket>() {
  override fun CodecScope<MovementPacket>.body(): MovementPacket {
    val x = field(S16LE) { it.x.toShort() }
    val y = field(S16LE) { it.y.toShort() }
    val state =
        field(U8) {
          it.direction.ordinal or
              (if (it.running) 0x80 else 0) or
              (((it.tiles - 1).coerceIn(0, 3)) shl 2)
        }
    val direction = Direction.entries[state and 0x03]
    val running = state and 0x80 != 0
    val tiles = ((state shr 2) and 0x03) + 1
    return MovementPacket(x.toInt(), y.toInt(), direction, running, tiles)
  }
}
