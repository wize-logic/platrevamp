package de.fiereu.platrevamp.server.game.services

import io.github.oshai.kotlinlogging.KotlinLogging
import java.time.Duration
import java.util.concurrent.ConcurrentHashMap
import javax.inject.Inject
import javax.inject.Singleton

private val log = KotlinLogging.logger {}

/**
 * How much a session may be *given* by its own client in a stretch of play.
 *
 * The client's engine runs the field scenes, so a scene's gift, an item, a coin, a monster, reaches
 * this server as a report of something that has already happened, with no script id on it and no
 * way to ask the scene whether it meant to. That is the arrangement `mmo/docs/DIVERGENCE.md`
 * records, and it is why the reports cannot simply be trusted for value: a modified client that
 * says "I gained 99 Master Balls" is indistinguishable, packet for packet, from one that did.
 *
 * Until a claim can be held against the bytecode of the scene that made it, what is left is the
 * shape of honest play. A scene hands out a handful of items, a mart sale pays out once, a starter
 * is one monster. None of them arrives a thousand times a minute. So gains are counted against a
 * rolling window per character and refused past it, and the refusal is logged loudly with the
 * character on it, which turns an unbounded mint into a bounded one that leaves a trail.
 *
 * **Only gains are counted.** Spending money, consuming an item and releasing a monster are all the
 * player giving something up; a bound on those would break honest play to stop nothing.
 *
 * Counted per character rather than per session, because a session is something the client can
 * start again: reconnecting must not hand back a fresh allowance.
 */
@Singleton
class GrantBudget(private val limits: Limits, private val clock: () -> Long) {

  /** What the server builds. The other constructor is for a test that drives its own clock. */
  @Inject constructor() : this(Limits(), System::nanoTime)

  /**
   * The ceilings, per character per window.
   *
   * Set well above what a minute of honest play reaches, and deliberately so. A refusal costs an
   * honest player the item or the coin they earned, the report is the only place it exists, so
   * these are not tuned to catch a cheat by a narrow margin. A wallet cannot hold more than
   * `MONEY_MAX` at all, so a limit of one full wallet a minute leaves a mart sale untouched and
   * still stops the earn-and-spend loop that a wallet cap on its own does not. Two thousand items
   * is twenty full stacks, several times a restock at a mart. Twenty monsters is a catch every
   * three seconds for a minute, faster than a battle can start and end.
   *
   * The four below them bound what a battle outcome may claim, which nothing bounded before it: a
   * report could take every monster in a party to its contest ceiling and award it the whole Super
   * Contest ribbon set in the time it takes to send one packet.
   */
  data class Limits(
      val window: Duration = Duration.ofMinutes(1),
      val moneyGained: Int = 1_000_000,
      val itemsGained: Int = 2_000,
      val monstersGranted: Int = 20,
      /**
       * Monsters an hour, over the top of the minute above.
       *
       * A minute is the right window for a burst and the wrong one for a grind: twenty a minute
       * sustained is twenty-eight thousand a day, and the whole point of a window that turns over
       * is that it turns over. It matters more since the individual behind a reported capture
       * became the server's draw rather than the client's word ([ReportedIndividual]): the one way
       * left to hunt a shiny is to take a monster, look at it, let it go and report a different
       * one, and that costs a slot here every time. Three hundred an hour is a catch every twelve
       * seconds for an hour, which nobody plays, and it puts a grinder at about a shiny a day
       * rather than one every twenty minutes.
       */
      val monstersPerHour: Int = 300,
      /** Levels one monster may gain in a single reported battle outcome. */
      val levelsPerOutcome: Int = 10,
      /**
       * Levels a character's whole party may gain per window. The per-outcome cap above bounds one
       * report; this bounds how many reports are worth sending. Thirty a minute is far past the
       * twenty or so an hour of hard grinding pays, and far short of the 594 that would take a
       * fresh party to level 100.
       */
      val levelsGained: Int = 30,
      /**
       * Contest condition and sheen points per window. A Poffin raises one condition and the sheen
       * that caps it; a tray of them is a few hundred points, so a thousand a minute is a player
       * cooking as fast as the screen allows.
       */
      val contestPointsGained: Int = 1_000,
      /**
       * Super Contest ribbons per window. A contest is minutes of play and awards exactly one, so
       * four a minute cannot be reached by playing and an unearned set cannot be claimed at once.
       */
      val ribbonsWon: Int = 4,
      /**
       * Friendship points a character's whole party may gain per window.
       *
       * The engine's own rules are the measure. Walking pays one point per 128 steps and a step is
       * about eight frames, so a minute of walking is four points a monster; a level up pays five,
       * doubled by a Luxury Ball and a Soothe Bell between them, and thirty levels is all
       * [levelsGained] allows in the same minute. That is a little over two hundred, so five
       * hundred is twice the most a minute of play can pay. What it stops is the packet that takes
       * a whole party from nothing to the evolution threshold at once: six monsters is 1,530
       * points, which now costs three minutes and leaves three refusals in the log.
       */
      val friendshipGained: Int = 500,
      /**
       * Shiny monsters per [shinyWindow].
       *
       * This used to be the only thing standing behind a shiny, because every one in the database
       * arrived as a client's claim about a roll its own engine made and there was no trainer id on
       * the record to recompute it from. The roll is the server's now ([ReportedIndividual]), so a
       * shiny that gets here is real and is never taken away. What the count is for is the grind:
       * at one in 8,192, eight in an hour is about sixty-five thousand encounters, so passing this
       * says somebody is turning captures over far faster than meeting them.
       */
      val shinyGranted: Int = 8,
      val shinyWindow: Duration = Duration.ofHours(1),
      /**
       * Story flag and var writes per window. These gate no server behaviour today, so the bound is
       * not on what they buy but on what they cost: each one is a write to the character's own
       * story rows, and a full packet of them is twenty thousand.
       */
      val storyWrites: Int = 2_000,
      /**
       * Offline saves one character may bring in per [shinyWindow].
       *
       * Not spacing, and it must never become spacing: a waiting period on this door locks out
       * exactly the player it exists for. What it guards is the disk. Each import writes a copy of
       * the whole character down so the import can be undone, so a loop on that door fills a disk
       * with honest saves. Two dozen an hour is far past a player moving between offline and online
       * play and far short of a loop.
       */
      val importsGranted: Int = 24,
  )

  enum class Kind {
    MONEY,
    ITEMS,
    MONSTERS,
    MONSTERS_HOURLY,
    LEVELS,
    CONTEST_POINTS,
    RIBBONS,
    FRIENDSHIP,
    SHINY,
    STORY_WRITES,
    IMPORT,
  }

  private data class Window(val startedAt: Long, val spent: Long)

  private val windows = ConcurrentHashMap<Pair<Long, Kind>, Window>()

  val levelsPerOutcome: Int
    get() = limits.levelsPerOutcome

  /**
   * Counts [amount] of [kind] against [characterId] and answers whether it is still inside the
   * window's allowance. A refused claim is still counted: a client that keeps asking stays refused
   * for the rest of its window rather than being handed the difference.
   */
  fun allow(characterId: Long, kind: Kind, amount: Int): Boolean {
    if (amount <= 0) return true
    val limit = limitFor(kind)
    val now = clock()
    val windowNanos = windowFor(kind).toNanos()
    val updated =
        windows.compute(characterId to kind) { _, current ->
          if (current == null || now - current.startedAt >= windowNanos)
              Window(now, amount.toLong())
          else current.copy(spent = current.spent + amount)
        }!!
    prune(now)
    if (updated.spent <= limit) return true
    log.warn {
      "char=$characterId claimed $amount more $kind than its client may grant" +
          " (${updated.spent} against $limit per ${windowFor(kind).toSeconds()}s), refused"
    }
    return false
  }

  private fun limitFor(kind: Kind): Long =
      when (kind) {
        Kind.MONEY -> limits.moneyGained.toLong()
        Kind.ITEMS -> limits.itemsGained.toLong()
        Kind.MONSTERS -> limits.monstersGranted.toLong()
        Kind.MONSTERS_HOURLY -> limits.monstersPerHour.toLong()
        Kind.LEVELS -> limits.levelsGained.toLong()
        Kind.CONTEST_POINTS -> limits.contestPointsGained.toLong()
        Kind.RIBBONS -> limits.ribbonsWon.toLong()
        Kind.FRIENDSHIP -> limits.friendshipGained.toLong()
        Kind.SHINY -> limits.shinyGranted.toLong()
        Kind.STORY_WRITES -> limits.storyWrites.toLong()
        Kind.IMPORT -> limits.importsGranted.toLong()
      }

  /**
   * A shiny is rare enough that a minute says nothing about it, and a grind is the same shape, so
   * both are measured over the hour. Every other kind uses the minute.
   */
  private fun windowFor(kind: Kind): Duration =
      if (kind == Kind.SHINY || kind == Kind.MONSTERS_HOURLY || kind == Kind.IMPORT)
          limits.shinyWindow
      else limits.window

  /**
   * Keeps the table from holding a row for every character the server has ever seen. Each row is
   * measured against its own kind's window, so pruning cannot drop a shiny count that is still
   * inside its hour because the minute-long kinds have turned over.
   */
  private fun prune(now: Long) {
    if (windows.size < PRUNE_THRESHOLD) return
    windows.entries.removeIf { now - it.value.startedAt >= windowFor(it.key.second).toNanos() }
  }

  private companion object {
    const val PRUNE_THRESHOLD = 1024
  }
}
