package de.fiereu.platrevamp.common.enums

/**
 * A world, by the id it carries on the wire.
 *
 * [creatable] is where a *new* character may be made, and it is deliberately narrower than the
 * enum: the client draws Sinnoh and nothing else, so a character made anywhere else is one nobody
 * can play. Loading is not narrowed — every character that already exists still loads, whatever
 * region it is in, which is why this is a property here and not a shorter enum.
 */
enum class Region(val wireValue: Byte, val creatable: Boolean) {
  KANTO(0, creatable = false),
  HOENN(1, creatable = false),
  // 3 is read off the 31914 client: its region helper splits ids into GBA {0,1} and NDS {2,3,4}
  // plus the custom region 10, names them from string 250000+id (250010 is "PokeMMO"), and orders
  // them 0,4,1,3,2 -- generation order, which puts Kanto 0, Johto 4, Hoenn 1, Sinnoh 3, Unova 2.
  SINNOH(3, creatable = true),
  // Johto is 4 by that same ordering. Nobody is made here and no map answers to it on the wire --
  // a ported map IS a Platinum header and travels as region 3 -- but the trainers of Johto AND of
  // the Kanto that came with them are one table in one cartridge, so they need one region to be
  // keyed under, and it is this one.
  JOHTO(4, creatable = false);

  val displayName: String = name.lowercase().replaceFirstChar { it.uppercase() }

  companion object {
    fun byId(id: Int): Region? = entries.find { it.wireValue.toInt() == id }

    fun byWireValue(wireValue: Byte): Region? = entries.find { it.wireValue == wireValue }
  }
}
