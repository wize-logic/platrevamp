package de.fiereu.platrevamp.net.game.packets

import de.fiereu.bytecodec.CodecScope
import de.fiereu.bytecodec.PacketCodec
import de.fiereu.platrevamp.common.Pokemon
import de.fiereu.platrevamp.net.game.codecs.PokemonCodec

data class SocialListEntryAddPacket(
    val pokemon: Pokemon,
)

object SocialListEntryAddPacketCodec : PacketCodec<SocialListEntryAddPacket>() {
  override fun CodecScope<SocialListEntryAddPacket>.body(): SocialListEntryAddPacket {
    val pokemon = field(PokemonCodec) { it.pokemon }
    return SocialListEntryAddPacket(pokemon)
  }
}
