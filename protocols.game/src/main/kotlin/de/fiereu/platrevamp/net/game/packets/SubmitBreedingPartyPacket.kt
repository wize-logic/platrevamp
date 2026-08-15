package de.fiereu.platrevamp.net.game.packets

import de.fiereu.bytecodec.*

private val BreedingPartyEntityIds: Codec<List<Long>> =
    object : Codec<List<Long>> {
      override fun read(buf: ReadBuffer): List<Long> {
        val count = (buf.remaining() - 2) / 8
        val result = ArrayList<Long>(count)
        repeat(count) {
          var v = 0L
          for (i in 0 until 8) {
            v = v or ((buf.readByte().toLong() and 0xFF) shl (i * 8))
          }
          result.add(v)
        }
        return result
      }

      override fun write(buf: WriteBuffer, value: List<Long>) {
        for (id in value) {
          for (i in 0 until 8) {
            buf.writeByte(((id shr (i * 8)) and 0xFF).toByte())
          }
        }
      }
    }

/**
 * Commits the pairing a [BreedingForecastPacket] described. The parent list has no
 * count in front of it — the game client's breeding screen has exactly two parent
 * tiles and writes both straight out, which is why the codec above takes the count
 * from what is left after the trailing two bytes.
 *
 * [genderChoice] is the same -1/0/1 the gender buttons send. [itemKey] is a byte
 * taken off the breeding item the player selected, or -1 when none was; nothing
 * establishes what it keys, so it is carried as sent.
 */
data class SubmitBreedingPartyPacket(
    val sessionId: Byte,
    val pokemonEntityIds: List<Long>,
    val genderChoice: Byte,
    val itemKey: Byte,
)

object SubmitBreedingPartyPacketCodec : PacketCodec<SubmitBreedingPartyPacket>() {
  override fun CodecScope<SubmitBreedingPartyPacket>.body(): SubmitBreedingPartyPacket {
    val sessionId = field(S8) { it.sessionId }
    val pokemonEntityIds = field(BreedingPartyEntityIds) { it.pokemonEntityIds }
    val genderChoice = field(S8) { it.genderChoice }
    val itemKey = field(S8) { it.itemKey }
    return SubmitBreedingPartyPacket(sessionId, pokemonEntityIds, genderChoice, itemKey)
  }
}
