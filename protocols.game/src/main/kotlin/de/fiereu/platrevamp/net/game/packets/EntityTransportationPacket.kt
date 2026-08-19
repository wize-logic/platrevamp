package de.fiereu.platrevamp.net.game.packets

import de.fiereu.bytecodec.CodecScope
import de.fiereu.bytecodec.PacketCodec
import de.fiereu.bytecodec.S64LE
import de.fiereu.bytecodec.S8

/**
 * What an entity is riding, sent when it changes. This is the same byte `LoadEntity` carries as
 * `transportation` on a spawn, so a player who is already surfing when someone walks up to them is
 * drawn on the water by the spawn, and one who mounts while they watch is drawn by this.
 *
 * Read out of the 31914 client rather than invented: opcode 0x28 is `f/OJ0`, whose two fields are
 * an entity id and one byte, and whose handler is `tS1.D40(byte, entityId)` — which assigns the
 * byte to `ti.aU1`, the field `LoadEntity` fills from its own `transportation`. The bits are the
 * predicates that read it there:
 * * [TRANSPORTATION_SURFING] — `ti.J10()`. The client picks the mounted sprite set (`E41.KK1`
 *   returns base + 2), steps at 100ms a tile instead of 250, and starts the region's surfing music.
 *   It also sets and clears this bit itself from the tile the entity stands on, which is how retail
 *   keeps a peer's mount right without a packet per step.
 * * [TRANSPORTATION_BIKE] — `ti.U7()`, sprite set + 1 and the fastest step (75ms, 125 in region 3).
 * * [TRANSPORTATION_DIVING] — `ti.Y3()`, the mounted sprite at 300ms a tile, which the client sets
 *   itself on an underwater map. Nothing here sends it; it is named because it shares the byte.
 *
 * Only the surfing bit is ours to send today (SETTLED §96): the server owns the tile, the party and
 * the badge, so it decides and tells, and 0x02 and 0x10 stay the client's own business until a bike
 * and a dive have a server behind them.
 */
data class EntityTransportationPacket(
    val entityId: Long,
    val transportation: Byte,
)

const val TRANSPORTATION_NONE: Byte = 0x00
const val TRANSPORTATION_SURFING: Byte = 0x01
const val TRANSPORTATION_BIKE: Byte = 0x02
const val TRANSPORTATION_DIVING: Byte = 0x10

object EntityTransportationPacketCodec : PacketCodec<EntityTransportationPacket>() {
  override fun CodecScope<EntityTransportationPacket>.body(): EntityTransportationPacket {
    val entityId = field(S64LE) { it.entityId }
    val transportation = field(S8) { it.transportation }
    return EntityTransportationPacket(entityId, transportation)
  }
}
