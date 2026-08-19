package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.common.enums.Direction
import de.fiereu.platrevamp.common.enums.Region

/** Shared Distortion World map keys and story numbers. */
internal object DistortionWorld {
  val REGION = Region.SINNOH.wireValue.toInt()
  const val SPEAR_PILLAR_DISTORTED_BANK = 0
  const val SPEAR_PILLAR_DISTORTED_MAP = 221
  const val SENDOFF_BANK = 1
  const val SENDOFF_MAP = 11
  const val FLOOR_BANK = 2
  const val FLOOR_1F = 61
  const val FLOOR_B7F = 69
  const val FLOOR_GIRATINA_ROOM = 70

  const val FORM_ALTERED = 0
  const val FORM_ORIGIN = 1

  const val PROGRESS_ENTERED_1F = 1
  const val PROGRESS_ENTERED_B1F = 3
  const val PROGRESS_TALKED_TO_B2F_CYNTHIA = 5
  const val PROGRESS_TALKED_TO_B3F_CYRUS = 6
  const val PROGRESS_FINISHED_BOULDER_PUZZLE = 7
  const val PROGRESS_ENTERED_B7F = 8
  const val PROGRESS_WON_CYRUS_BATTLE = 10
  const val PROGRESS_BATTLED_GIRATINA = 14

  const val CYRUS_TRAINER = 404
  const val GIRATINA_SPECIES = 487
  const val GIRATINA_LEVEL = 47

  val NORTH = Direction.UP
  val SOUTH = Direction.DOWN
}
