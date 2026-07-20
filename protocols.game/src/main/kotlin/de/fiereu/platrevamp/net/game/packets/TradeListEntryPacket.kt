package de.fiereu.platrevamp.net.game.packets

import de.fiereu.bytecodec.CodecScope
import de.fiereu.bytecodec.PacketCodec
import de.fiereu.platrevamp.common.Pokemon
import de.fiereu.platrevamp.net.game.codecs.PokemonCodec

data class TradeListEntryPacket(
    val pokemon: Pokemon,
)

object TradeListEntryPacketCodec : PacketCodec<TradeListEntryPacket>() {
  override fun CodecScope<TradeListEntryPacket>.body(): TradeListEntryPacket {
    val pokemon = field(PokemonCodec) { it.pokemon }
    return TradeListEntryPacket(pokemon)
  }
}
