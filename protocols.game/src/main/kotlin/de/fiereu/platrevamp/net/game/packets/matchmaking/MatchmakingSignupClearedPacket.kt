package de.fiereu.platrevamp.net.game.packets.matchmaking

import de.fiereu.bytecodec.CodecScope
import de.fiereu.bytecodec.PacketCodec
import de.fiereu.bytecodec.reserved

/**
 * The standing signup is gone: the window drops back to its idle state.
 *
 * One byte, which the window reads and does not use. This is s2c 0x49, bound as a move-selection
 * cancel until the group was read against the window that actually receives it.
 */
data class MatchmakingSignupClearedPacket(
    val unit: Unit = Unit,
)

object MatchmakingSignupClearedPacketCodec : PacketCodec<MatchmakingSignupClearedPacket>() {
  override fun CodecScope<MatchmakingSignupClearedPacket>.body(): MatchmakingSignupClearedPacket {
    reserved(byte = 0)
    return MatchmakingSignupClearedPacket()
  }
}
