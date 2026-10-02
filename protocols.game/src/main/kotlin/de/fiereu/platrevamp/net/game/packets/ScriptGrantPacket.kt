package de.fiereu.platrevamp.net.game.packets

import de.fiereu.bytecodec.*

/**
 * A local script gave the player a Pokemon — or a ball caught one — and this is the record of it.
 *
 * The client's own script VM runs the field scenes now, and a scene's `GivePokemon` puts the
 * monster straight into the engine's party — a working copy the server never sees. But battles and
 * wild encounters are decided from the party the *server* holds, so a starter granted only locally
 * left the character unable to meet a wild Pokemon at all. Like the rest of the 0xCB block this is
 * a record, not a request: the engine's party already carries the monster by the time this is sent.
 *
 * [dexId] is the species' dex id, [level] the level it was granted at, and [nickname] is the name
 * its trainer typed — empty for the species name, carried for a capture whose naming screen the
 * engine already showed. The individual the engine rolled is carried too ([seed], [ivBits],
 * [isShiny]): the server used to re-roll it, so a caught monster's nature, its IVs and — once in
 * several thousand — its shininess were thrown away between the ball landing and the record
 * reaching the database. The moveset is still the server's, from the learnset. The seed is also the
 * report's identity: a grant naming an individual its character already owns is the same catch told
 * twice and is refused, not stored again.
 *
 * This packet is not retail's; see `mmo/docs/DIVERGENCE.md`.
 */
data class ScriptGrantPacket(
    val dexId: Int,
    val level: Int,
    /** Current HP; -1 means full. A capture arrives with its battle damage. */
    val hp: Int,
    /** The PokemonMovePacket's container ids: 0 = the PC, 1 = the party. */
    val container: Int,
    /** Where in the container; -1 appends. A box catch names the engine's slot. */
    val slot: Int,
    /**
     * The engine's personality value, which is what its nature is read out of. 0 = not reported.
     */
    val seed: Int,
    /** The six IVs, packed five bits each in the order `PokemonCodec` packs them. */
    val ivBits: Int,
    val isShiny: Boolean,
    val nickname: String,
)

object ScriptGrantPacketCodec : PacketCodec<ScriptGrantPacket>() {
  override fun CodecScope<ScriptGrantPacket>.body(): ScriptGrantPacket {
    val dexId = field(U16LE) { it.dexId }
    val level = field(U8) { it.level }
    val hp = field(S16LE) { it.hp.toShort() }
    val container = field(U8) { it.container }
    val slot = field(S16LE) { it.slot.toShort() }
    val seed = field(S32LE) { it.seed }
    val ivBits = field(S32LE) { it.ivBits }
    val shiny = field(U8) { if (it.isShiny) 1 else 0 }
    val nickname = field(Utf16LeNullTerminated) { it.nickname }
    return ScriptGrantPacket(
        dexId, level, hp.toInt(), container, slot.toInt(), seed, ivBits, shiny != 0, nickname)
  }
}
