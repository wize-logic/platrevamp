package de.fiereu.platrevamp.net.game.packets

import de.fiereu.bytecodec.CodecScope
import de.fiereu.bytecodec.PacketCodec
import de.fiereu.bytecodec.S32LE
import de.fiereu.bytecodec.U8
import de.fiereu.bytecodec.Utf16LeNullTerminated
import de.fiereu.bytecodec.listPrefixed
import de.fiereu.platrevamp.common.Pokemon
import de.fiereu.platrevamp.net.game.codecs.DefaultSkinSetCodec
import de.fiereu.platrevamp.net.game.codecs.PokemonCodec
import de.fiereu.platrevamp.net.game.codecs.SkinSet

/**
 * Seat a native Platinum link battle between two players.
 *
 * This is not a retail packet. 31914 has no link battle: its PvP is one server-side simulation
 * streamed to two presenters, so nothing on that wire says "you are net id 1, here is the party you
 * are fighting". The engine this client is built on does have one, and it is the fight the engine
 * itself computes, so the traffic runs the other way -- the server hands both halves the seed of a
 * link and then relays the engine's own messages between them (see [LinkBattleDataPacket]).
 * DIVERGENCE.md carries the row.
 *
 * [netId] is the engine's network id, and it decides which side runs the simulation: net id 0 is
 * the battle's server. [party] is *the other player's* party as this server holds it; each client
 * seats its own from the mirror it already has. Both sides build the same two parties from the same
 * records, because the seat is derived from each monster's server id rather than rolled.
 */
data class LinkBattleOpenPacket(
    val battleId: Int,
    val netId: Int,
    val peerName: String,
    /**
     * [de.fiereu.platrevamp.common.enums.CharacterGender]'s wire value: the sprite the other side
     * is drawn as. Each client draws its own from its own save, so only the opponent's travels.
     */
    val peerGender: Int,
    val party: List<Pokemon>,
    /**
     * The other player's cosmetic slots, the same set [LoadEntityPacket] carries. The client
     * resolves them to the body it walks them as, and draws that body's trainer class across the
     * battle -- so a duel shows the person you saw on the map rather than the game's own player.
     *
     * It sits after [party] rather than beside [peerGender], where it belongs, because this field
     * arrived after the packet shipped: a client built before it stops reading at the end of the
     * party and plays the duel with the old sprite, where an insert further up would have left it
     * reading a party out of the middle of a skin block.
     */
    val peerSkin: SkinSet = SkinSet(),
)

object LinkBattleOpenPacketCodec : PacketCodec<LinkBattleOpenPacket>() {
  override fun CodecScope<LinkBattleOpenPacket>.body(): LinkBattleOpenPacket {
    val battleId = field(S32LE) { it.battleId }
    val netId = field(U8) { it.netId }
    val peerName = field(Utf16LeNullTerminated) { it.peerName }
    val peerGender = field(U8) { it.peerGender }
    val party = field(PokemonCodec.listPrefixed(U8), LinkBattleOpenPacket::party)
    val peerSkin = field(DefaultSkinSetCodec, LinkBattleOpenPacket::peerSkin)
    return LinkBattleOpenPacket(battleId, netId, peerName, peerGender, party, peerSkin)
  }
}
