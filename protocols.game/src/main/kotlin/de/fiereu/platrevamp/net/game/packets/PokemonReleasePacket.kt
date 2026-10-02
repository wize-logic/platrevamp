package de.fiereu.platrevamp.net.game.packets

import de.fiereu.bytecodec.*

/**
 * The box screen let this monster go, and this is the record of it.
 *
 * A session's containers are displays of the server's, so a release the engine performed has to
 * reach the record or the next seat resurrects the monster. Like the rest of the local-play block
 * it is a statement, not a request — though the server still refuses one that would empty the
 * party, or a monster this character does not own.
 *
 * This packet is not retail's; see `mmo/docs/DIVERGENCE.md`.
 */
data class PokemonReleasePacket(
    val monsterId: Long,
)

object PokemonReleasePacketCodec : PacketCodec<PokemonReleasePacket>() {
  override fun CodecScope<PokemonReleasePacket>.body(): PokemonReleasePacket {
    val monsterId = field(S64LE) { it.monsterId }
    return PokemonReleasePacket(monsterId)
  }
}
