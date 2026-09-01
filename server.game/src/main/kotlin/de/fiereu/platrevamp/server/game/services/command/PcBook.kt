package de.fiereu.platrevamp.server.game.services.command

import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.server.game.storage.PcVisit
import java.time.LocalDateTime

/**
 * The PCs a character may travel between: two doors into the ported regions that every character is
 * given, then the machines they have actually stood at, newest first.
 *
 * The doors are the reason the list exists at all. A character who has never been to Johto has
 * never used a Johto PC, so a list of "PCs you have used" alone could never take them there; the
 * first Pokemon Center of each ported region is on every list so that the region has a way in. Once
 * inside, every PC they log into joins the list and the door is just one entry among them.
 *
 * The list is cut at [SHOWN] because the client draws it as one field menu of that many rows.
 */
object PcBook {
  /** What the client's list menu shows at once (mods/platrevamp/src/platrevamp_dialog.c). */
  const val SHOWN = 8

  /**
   * The tile in front of the PC in Cherrygrove City's and Viridian City's Pokemon Centers, read out
   * of the map's own zone_event record: the machine is the bg event at (4, 8), used from the tile
   * south of it, facing it. A ported map's address is 594 + its own header
   * (CHERRYGROVE_POKECENTER_1F is 69, VIRIDIAN_POKECENTER_1F 501), split as bank above and map
   * below.
   */
  val DOORS: List<PcVisit> =
      listOf(
          door(bank = 2, map = 151), // Cherrygrove City, Johto
          door(bank = 4, map = 71), // Viridian City, Kanto
      )

  private fun door(bank: Int, map: Int) =
      PcVisit(
          characterId = 0,
          region = Region.SINNOH.wireValue.toInt(),
          bank = bank,
          map = map,
          x = 4,
          y = 9,
          elevation = 0,
          lastUsed = LocalDateTime.MIN,
      )

  /** The rows to show, in order, for a character whose used PCs are [used] (newest first). */
  fun of(used: List<PcVisit>): List<PcVisit> {
    val out = ArrayList<PcVisit>(SHOWN)
    for (door in DOORS) {
      // A door the character has stood at keeps the tile they stood on.
      out.add(used.firstOrNull { it.samePlace(door) } ?: door)
    }
    for (visit in used) {
      if (out.size >= SHOWN) break
      if (out.none { it.samePlace(visit) }) out.add(visit)
    }
    return out
  }
}
