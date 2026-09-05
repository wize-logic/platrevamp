package de.fiereu.platrevamp.server.game.offline.verify

/**
 * The personality value the engine holds for a monster the client seated from a server record.
 *
 * The server's `seed` is not it. When the game builds a party from records -- the field seat in
 * `mmo/mods/platrevamp/src/platrevamp_encounter.c`, the link seat in `platrevamp_link.c` -- it derives the
 * personality from the record's id, then bends it to the record's nature, because Gen 4 reads the
 * nature out of `personality % 25` and the nature is what the two sides have to agree on. So every
 * image the game writes of a seated monster carries THIS value, and a check that reads an image
 * back against a record has to derive the same one. This is `platrevamp_mon_personality` line for
 * line: splitmix64's finaliser over the id with salt 1, folded to 32 bits, then the nature put in
 * the low residue.
 *
 * Pinned against the C by five values in `SeatPersonalityTest`; a change on either side fails there
 * before it fails as a copy that never anchors.
 */
object SeatPersonality {

  fun of(id: Long, nature: Int): Int {
    var z = id + GOLDEN + SALT * MULT1
    z = (z xor (z ushr 30)) * MULT1
    z = (z xor (z ushr 27)) * MULT2
    z = z xor (z ushr 31)
    val pid = (z xor (z ushr 32)).toUInt()
    val bent = if (nature in 0 until NATURES) nature.toUInt() else 0u
    return (pid - (pid % NATURES.toUInt()) + bent).toInt()
  }

  private const val NATURES = 25
  private const val SALT = 1L
  private const val GOLDEN = -7046029254386353131L // 0x9E3779B97F4A7C15
  private const val MULT1 = -4658895280553007687L // 0xBF58476D1CE4E5B9
  private const val MULT2 = -7723592293110705685L // 0x94D049BB133111EB
}
