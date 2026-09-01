package de.fiereu.platrevamp.server.game.services

import de.fiereu.platrevamp.common.enums.Season
import de.fiereu.platrevamp.common.enums.TimeOfDay
import java.time.Clock
import java.time.LocalDateTime
import javax.inject.Inject
import javax.inject.Singleton

/**
 * The world's one calendar and clock.
 *
 * A cartridge asks the console, which makes every player's world a different hour; here one answer
 * covers everyone, so a night table rolls for the whole map at once and two players by the same
 * grass meet the same world. Seasons rotate monthly the way Gen 5 rotates them, and the season
 * stretches or shrinks daylight ([TimeOfDay.forHour]'s seasonal curve), which is what makes a
 * winter evening reach the night tables two hours before a summer one.
 */
@Singleton
class WorldClock @Inject constructor() {
  private val clock: Clock = Clock.systemDefaultZone()

  fun now(): LocalDateTime = LocalDateTime.now(clock)

  fun season(): Season = Season.forMonth(now().monthValue)

  fun timeOfDay(): TimeOfDay = TimeOfDay.forHour(now().hour, season())
}
