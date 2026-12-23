package de.fiereu.platrevamp.server.game.services

import de.fiereu.platrevamp.net.game.packets.ContestCommPacket
import de.fiereu.platrevamp.net.game.packets.LinkBattleDataPacket
import de.fiereu.platrevamp.net.game.packets.TradeCommPacket

/**
 * What one player's engine may say to another's through this server.
 *
 * The relays carry the engine's own bytes and do not interpret them, but the receiving engine takes
 * array indexes, a copy length and a row of a function table straight off them, the way one DS
 * trusted another. So the shape is checked before a message is passed on. The client holds what it
 * receives to the same rules (`mmo/src/linkmsg.c`); this keeps a forged message from reaching one
 * that is older than that check.
 */

/** `BattleMessageInfo`: recipient, battler, and a little-endian 16-bit body size. */
private const val LINK_HEADER_BYTES = 4
private const val LINK_BODY_MAX = 255
private const val LINK_TO_SERVER = 0
private const val LINK_TO_CLIENT = 1
private const val LINK_TO_QUEUE = 2
/** A duel is one against one. */
private const val LINK_BATTLERS = 2
/** One past the last row of the engine's `sBattleCommands`. */
private const val LINK_COMMANDS = 67

/** The first command id a scene registers; those below it are the DS session's own. */
private const val FIRST_SCENE_COMMAND = 22
/** The last of the fourteen-odd commands a contest registers. */
private const val LAST_CONTEST_COMMAND = 37

private fun ByteArray.u8(index: Int): Int = this[index].toInt() and 0xFF

/** Whether [packet] is something net id [from] could have sent in a duel. */
internal fun linkBattleDataIsSound(packet: LinkBattleDataPacket, from: Int): Boolean =
    when (packet.kind) {
      LinkBattleDataPacket.KIND_MESSAGE -> linkMessageIsSound(packet.payload, from)
      LinkBattleDataPacket.KIND_SYNC -> packet.payload.size == 1
      LinkBattleDataPacket.KIND_ENDWAIT -> packet.payload.isEmpty()
      else -> false
    }

private fun linkMessageIsSound(message: ByteArray, from: Int): Boolean {
  val size = message.size - LINK_HEADER_BYTES
  if (size !in 1..LINK_BODY_MAX) return false
  if (message.u8(2) or (message.u8(3) shl 8) != size) return false
  if (message.u8(1) >= LINK_BATTLERS) return false
  val command = message.u8(LINK_HEADER_BYTES)
  return when (message.u8(0)) {
    LINK_TO_SERVER -> true
    // Only the side that computes the fight has commands to give.
    LINK_TO_CLIENT -> from == 0 && command < LINK_COMMANDS
    LINK_TO_QUEUE -> size >= 2 && command != 0 && message.u8(LINK_HEADER_BYTES + 1) == from
    else -> false
  }
}

internal fun tradeCommIsSound(packet: TradeCommPacket): Boolean =
    when (packet.channel) {
      TradeCommPacket.CHANNEL_COMMAND -> packet.command in FIRST_SCENE_COMMAND..0xFF
      TradeCommPacket.CHANNEL_SYNC -> packet.command in 0..0xFF
      else -> false
    }

internal fun contestCommIsSound(packet: ContestCommPacket): Boolean =
    when (packet.kind) {
      ContestCommPacket.KIND_DATA ->
          packet.payload.isNotEmpty() &&
              packet.payload.u8(0) in FIRST_SCENE_COMMAND..LAST_CONTEST_COMMAND
      else -> true
    }
