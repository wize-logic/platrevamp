package de.fiereu.platrevamp.net.game.packets

import de.fiereu.bytecodec.*

/**
 * Opcode 0x11 (s2c). Seats a whole pose on one entity at once. The client drops whatever walk that
 * entity had queued and places it, so this is a teleport rather than a step — it is how a script
 * repositions an NPC, and the only packet that moves the player without a step of their own.
 *
 * The last two bytes are not a direction pair: [movementMode] is the same move-speed byte a step
 * carries, and [heading] is packed, with the direction in its low two bits and a flag at bit 3.
 */
data class NpcUpdatePacket(
    val entityId: Long,
    val regionId: Int,
    val bankId: Int,
    val mapId: Int,
    val x: Int,
    val y: Int,
    val movementMode: Int,
    val heading: Int,
)

object NpcUpdatePacketCodec : PacketCodec<NpcUpdatePacket>() {
  override fun CodecScope<NpcUpdatePacket>.body(): NpcUpdatePacket {
    val entityId = field(S64LE) { it.entityId }
    val regionId = field(U8) { it.regionId }
    val bankId = field(U8) { it.bankId }
    val mapId = field(U8) { it.mapId }
    val x = field(U16LE) { it.x }
    val y = field(U16LE) { it.y }
    val movementMode = field(U8) { it.movementMode }
    val heading = field(U8) { it.heading }
    return NpcUpdatePacket(entityId, regionId, bankId, mapId, x, y, movementMode, heading)
  }
}
