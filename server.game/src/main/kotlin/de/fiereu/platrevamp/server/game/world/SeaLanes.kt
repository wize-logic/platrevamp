package de.fiereu.platrevamp.server.game.world

/**
 * The trips a boat makes, which the warp graph cannot describe.
 *
 * A boat is a scene the client runs: the sailor's script ends in `PlayBoatCutscene`, which changes
 * the map with no warp tile behind it, and the client reports the landing like any other local
 * warp. [WarpNeighbours] would refuse every one of those, because a harbour and the island it sails
 * to share no door. So a landing is let through when it is exactly a trip below: from the map the
 * player was standing on, to the map and tile the boat command names. Nothing about the shape is
 * trusted -- the tile is the cartridge's own, not "somewhere on that map".
 *
 * Platinum's boats are read out of its scripts (`TakeShipFromCanalave`, `TakeShipToCanalave`,
 * `TakeShipFromSnowpoint`, `TakeShipToSnowpoint` in scripts_canalave_city.s and the islands' own).
 *
 * The last two are ours: the sea between Sinnoh and Johto. Canalave is Sinnoh's harbour and Olivine
 * Johto's, and Eldritch's boat sails between Canalave and the S.S. Aqua's gangway at Olivine's port
 * (mods/platrevamp/src/platrevamp_ferry.c one way, tools/portscript.py SHIP_BOARD the other). The
 * Olivine landing is the tile HeartGold's own arrival leaves a passenger on, the ship's door walked
 * three south. A ported map is a Platinum header, 594 + HeartGold's own, on the same region, so the
 * trip is a local warp like the rest.
 */
object SeaLanes {
  /** One boat trip: boarded on header [from], landing on [to] at ([x], [y]). */
  data class Lane(val from: Int, val to: Int, val x: Int, val y: Int)

  private const val CANALAVE_CITY = 33
  private const val SNOWPOINT_CITY = 165
  private const val FIGHT_AREA = 188
  private const val FULLMOON_ISLAND = 260
  private const val IRON_ISLAND = 288
  private const val NEWMOON_ISLAND = 320
  private const val PORTED_HEADER_BASE = 594
  /** HeartGold's SS_AQUA_OLIVINE_PORT_EXTERIOR (330), as this game's header. */
  const val OLIVINE_PORT = PORTED_HEADER_BASE + 330

  /** Where `TakeShipToCanalave` lands everybody: the dock beside Eldritch. */
  private val CANALAVE_DOCK = 44 to 750

  val ALL: List<Lane> =
      listOf(
          Lane(CANALAVE_CITY, IRON_ISLAND, 100, 502),
          Lane(CANALAVE_CITY, FULLMOON_ISLAND, 39, 277),
          Lane(CANALAVE_CITY, NEWMOON_ISLAND, 152, 277),
          Lane(IRON_ISLAND, CANALAVE_CITY, CANALAVE_DOCK.first, CANALAVE_DOCK.second),
          Lane(FULLMOON_ISLAND, CANALAVE_CITY, CANALAVE_DOCK.first, CANALAVE_DOCK.second),
          Lane(NEWMOON_ISLAND, CANALAVE_CITY, CANALAVE_DOCK.first, CANALAVE_DOCK.second),
          Lane(SNOWPOINT_CITY, FIGHT_AREA, 623, 434),
          Lane(FIGHT_AREA, SNOWPOINT_CITY, 356, 246),
          Lane(CANALAVE_CITY, OLIVINE_PORT, 27, 23),
          Lane(OLIVINE_PORT, CANALAVE_CITY, CANALAVE_DOCK.first, CANALAVE_DOCK.second),
      )

  /** Whether a boat out of header [from] lands on header [to] at exactly ([x], [y]). */
  fun allows(from: Int, to: Int, x: Int, y: Int): Boolean =
      ALL.any { it.from == from && it.to == to && it.x == x && it.y == y }
}
