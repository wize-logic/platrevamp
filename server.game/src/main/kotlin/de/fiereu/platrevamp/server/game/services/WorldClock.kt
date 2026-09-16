package de.fiereu.platrevamp.server.game.services

import de.fiereu.platrevamp.common.enums.Season
import de.fiereu.platrevamp.common.enums.TimeOfDay
import java.time.Clock
import java.time.Duration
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
 *
 * ## Moving it
 *
 * [offset] is the one thing that is not the host's clock, and it exists because waiting is not a
 * test. A tester who wants to see dusk, a night encounter table or the month turn over has the
 * window's own F8 and F9, but those move what ONE CLIENT reads the hour as and nothing else: the
 * encounters that client walks into, the season, and every other player's sky stay on the real
 * hour, so the world disagrees with the screen. Moving it here moves all of them together, which is
 * the difference between looking at night and being in it.
 *
 * It is deliberately in memory only and deliberately not stored: a server that comes back up is on
 * the host's clock again, so a forgotten offset cannot outlive a restart and quietly become the
 * world everyone plays in. `/time` is the only way to set it and it is a developer's command.
 */
@Singleton
class WorldClock @Inject constructor() {
  private val clock: Clock = Clock.systemDefaultZone()

  /** What the world is ahead of the host by. Written only by `/time`, read on every tick. */
  @Volatile
  var offset: Duration = Duration.ZERO
    private set

  fun now(): LocalDateTime = LocalDateTime.now(clock).plus(offset)

  /** The host's own clock, for saying how far the world has been moved from it. */
  fun realNow(): LocalDateTime = LocalDateTime.now(clock)

  fun season(): Season = Season.forMonth(now().monthValue)

  fun timeOfDay(): TimeOfDay = TimeOfDay.forHour(now().hour, season())

  /** Move the world by [by], on top of wherever it already stands. */
  fun shift(by: Duration) {
    offset = offset.plus(by)
  }

  /**
   * Put the world at [hour]:[minute] on the day it is already on, forwards. Asking for an hour that
   * has been and gone means tomorrow, because a tester asking for 23:00 at midnight wants tonight's
   * 23:00 and never yesterday's.
   */
  fun setTimeOfDay(hour: Int, minute: Int) {
    val now = now()
    var want = now.toLocalDate().atTime(hour, minute)
    if (!want.isAfter(now)) want = want.plusDays(1)
    shift(Duration.between(now, want))
  }

  /** Back to the host's clock. */
  fun toReal() {
    offset = Duration.ZERO
  }

  /** The world's date and time as the client's own clock wants it: six bytes, years since 2000. */
  fun clockBytes(): ByteArray {
    val now = now()
    return byteArrayOf(
        (now.year - 2000).toByte(),
        now.monthValue.toByte(),
        now.dayOfMonth.toByte(),
        now.hour.toByte(),
        now.minute.toByte(),
        now.second.toByte(),
    )
  }
}
