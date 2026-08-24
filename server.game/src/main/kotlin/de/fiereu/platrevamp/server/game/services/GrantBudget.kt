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
 * The client's engine runs the field scenes, so a scene's gift — an item, a coin, a monster —
 * reaches this server as a report of something that has already happened, with no script id on it
 * and no way to ask the scene whether it meant to. That is the arrangement `mmo/DIVERGENCE.md`
 * records, and it is why the reports cannot simply be trusted for value: a modified client that
 * says "I gained 99 Master Balls" is indistinguishable, packet for packet, from one that did.
 *
 * Until a claim can be held against the bytecode of the scene that made it, what is left is the
 * shape of honest play. A scene hands out a handful of items, a mart sale pays out once, a starter
 * is one monster. None of them arrives a thousand times a minute. So gains are counted against a
 * rolling window per character and refused past it, and the refusal is logged loudly with the
 * character on it — which turns an unbounded mint into a bounded one that leaves a trail.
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
   * The ceilings, per character per [window].
   *
   * Set well above what a minute of honest play reaches, and deliberately so. A refusal costs an
   * honest player the item or the coin they earned — the report is the only place it exists — so
   * these are not tuned to catch a cheat by a narrow margin. A wallet cannot hold more than
   * `MONEY_MAX` at all, so a limit of one full wallet a minute leaves a mart sale untouched and
   * still stops the earn-and-spend loop that a wallet cap on its own does not. Two thousand items
   * is twenty full stacks, several times a restock at a mart. Twenty monsters is a catch every
   * three seconds for a minute, faster than a battle can start and end.
   */
  data class Limits(
      val window: Duration = Duration.ofMinutes(1),
      val moneyGained: Int = 1_000_000,
      val itemsGained: Int = 2_000,
      val monstersGranted: Int = 20,
      /** Levels one monster may gain in a single reported battle outcome. */
      val levelsPerOutcome: Int = 10,
  )

  enum class Kind {
    MONEY,
    ITEMS,
    MONSTERS,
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
    val windowNanos = limits.window.toNanos()
    val updated =
        windows.compute(characterId to kind) { _, current ->
          if (current == null || now - current.startedAt >= windowNanos)
              Window(now, amount.toLong())
          else current.copy(spent = current.spent + amount)
        }!!
    prune(now, windowNanos)
    if (updated.spent <= limit) return true
    log.warn {
      "char=$characterId claimed $amount more $kind than its client may grant" +
          " (${updated.spent} against $limit per ${limits.window.toSeconds()}s) — refused"
    }
    return false
  }

  private fun limitFor(kind: Kind): Long =
      when (kind) {
        Kind.MONEY -> limits.moneyGained.toLong()
        Kind.ITEMS -> limits.itemsGained.toLong()
        Kind.MONSTERS -> limits.monstersGranted.toLong()
      }

  /** Keeps the table from holding a row for every character the server has ever seen. */
  private fun prune(now: Long, windowNanos: Long) {
    if (windows.size < PRUNE_THRESHOLD) return
    windows.entries.removeIf { now - it.value.startedAt >= windowNanos }
  }

  private companion object {
    const val PRUNE_THRESHOLD = 1024
  }
}
