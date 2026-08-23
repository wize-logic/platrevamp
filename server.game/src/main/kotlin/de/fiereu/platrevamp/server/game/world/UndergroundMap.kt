package de.fiereu.platrevamp.server.game.world

import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.common.enums.Region

/**
 * Sinnoh's Underground, as an address, and the one rule the server keeps about it.
 *
 * The cavern is a real map — `MAP_HEADER_UNDERGROUND` is header 2, which the wire splits into bank
 * 0 map 2, and the generated Sinnoh set carries it with its 480x480 matrix and its vendors. So a
 * player standing in it is a player standing on a map like any other, and everything presence,
 * movement and chat do there they do for free.
 *
 * What is not like any other map is leaving. The cartridge cannot save underground at all: it saves
 * on the surface *before* the descent, so a game that ends down there resumes at the hole it went
 * down. This server does the same thing the other way round — it lets a session end wherever it
 * ends, and puts the record back on the surface tile the descent came from ([UndergroundExit],
 * stashed on the session when the client reports its descent). Without that a player who closed the
 * client underground would rejoin underground with no way out, because the way out lives in a save
 * block their next boot does not have.
 */
object UndergroundMap {

  val REGION_ID: Byte = Region.SINNOH.wireValue
  const val BANK_ID: Byte = 0
  const val MAP_ID: Byte = 2

  fun isUnderground(regionId: Byte, bankId: Byte, mapId: Byte): Boolean =
      regionId == REGION_ID && bankId == BANK_ID && mapId == MAP_ID
}

/** Where a descent came from, so the climb has somewhere to land even after a disconnect. */
data class UndergroundExit(
    val regionId: Byte,
    val bankId: Byte,
    val mapId: Byte,
    val x: Short,
    val y: Short,
    val facing: Direction,
)
