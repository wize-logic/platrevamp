package de.fiereu.platrevamp.server.game.services.command

import de.fiereu.platrevamp.common.auth.AccountRole
import de.fiereu.platrevamp.server.game.services.MultiplayerService
import de.fiereu.platrevamp.server.game.services.StoryClientState
import de.fiereu.platrevamp.server.game.services.WorldClock
import de.fiereu.platrevamp.server.game.services.WorldStateService
import java.time.Duration
import javax.inject.Inject
import javax.inject.Singleton

/**
 * Move the world's clock, for everybody.
 *
 * The window's F8 and F9 move what ONE CLIENT reads the hour as, which is the right thing for
 * looking at dusk and the wrong thing for testing it: the server goes on rolling its encounters,
 * its seasons and every other player's sky off the real hour, so the screen says night and the
 * world says afternoon. That disagreement is what this command exists to end. Everything that asks
 * [WorldClock] follows at once, and every client on the server is re-seated with the new time
 * before this replies, so nobody has to log out to see it.
 *
 * In memory and never stored: a restarted server is on the host's clock again.
 */
@Singleton
class TimeCommand
@Inject
constructor(
    private val worldClock: WorldClock,
    private val multiplayer: MultiplayerService,
) : ChatCommand {
  override val name = "time"
  override val usage = "/time [+2h | -90m | 23:00 | real]"
  override val description = "move the world's clock, for everyone on the server"
  override val role = AccountRole.DEVELOPER

  override suspend fun run(ctx: CommandContext) {
    val arg = ctx.args.firstOrNull()
    if (arg != null) {
      when {
        arg.equals("real", true) -> worldClock.toReal()
        else -> {
          val at = asTimeOfDay(arg)
          val by = if (at == null) asDuration(arg) else null
          when {
            at != null -> worldClock.setTimeOfDay(at.first, at.second)
            by != null -> worldClock.shift(by)
            else -> {
              ctx.reply("$usage -- '$arg' is neither a span nor an hour.")
              return
            }
          }
        }
      }
      // Every client's own clock is seated from the save-block list, so one packet carrying
      // nothing but that block moves the whole server's lighting without disturbing a single
      // flag or var (the seat is set-only).
      multiplayer.broadcastMessage(
          StoryClientState.scriptState(
              regionId = 0.toByte(),
              flags = emptyList(),
              vars = emptyMap(),
              saveBlocks = mapOf(WorldStateService.WORLD_CLOCK_BLOCK to worldClock.clockBytes())))
    }

    val now = worldClock.now()
    val off = worldClock.offset
    val where =
        if (off.isZero) "the host's own clock"
        else
            "%+d min off the host's %02d:%02d"
                .format(off.toMinutes(), worldClock.realNow().hour, worldClock.realNow().minute)
    ctx.reply(
        "The world is at %04d-%02d-%02d %02d:%02d (%s, %s) -- %s."
            .format(
                now.year,
                now.monthValue,
                now.dayOfMonth,
                now.hour,
                now.minute,
                worldClock.timeOfDay().name.lowercase().replace('_', ' '),
                worldClock.season().name.lowercase(),
                where))
  }

  /** `23:00`, and only that shape. */
  private fun asTimeOfDay(s: String): Pair<Int, Int>? {
    val at = s.indexOf(':')
    if (at <= 0) return null
    val h = s.substring(0, at).toIntOrNull() ?: return null
    val m = s.substring(at + 1).toIntOrNull() ?: return null
    if (h !in 0..23 || m !in 0..59) return null
    return h to m
  }

  /** `+2h`, `-90m`, `45` (minutes), `+3d`. */
  private fun asDuration(s: String): Duration? {
    val unit = s.last()
    val body = if (unit.isDigit()) s else s.dropLast(1)
    val n = body.toLongOrNull() ?: return null
    return when {
      unit.isDigit() -> Duration.ofMinutes(n)
      unit == 'm' || unit == 'M' -> Duration.ofMinutes(n)
      unit == 'h' || unit == 'H' -> Duration.ofHours(n)
      unit == 'd' || unit == 'D' -> Duration.ofDays(n)
      else -> null
    }
  }
}
