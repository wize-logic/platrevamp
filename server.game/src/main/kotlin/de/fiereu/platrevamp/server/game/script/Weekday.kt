package de.fiereu.platrevamp.server.game.script

/**
 * Days of the week in the DS RTC's order, so an ordinal here is `RTCDate.week`: Sunday is 0.
 *
 * Java's [java.time.DayOfWeek] is Monday-first. `DayOfWeek.value % 7` converts.
 */
enum class Weekday {
  SUNDAY,
  MONDAY,
  TUESDAY,
  WEDNESDAY,
  THURSDAY,
  FRIDAY,
  SATURDAY,
}
