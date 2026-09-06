package de.fiereu.platrevamp.server.game.offline.verify

import io.github.oshai.kotlinlogging.KotlinLogging

private val log = KotlinLogging.logger {}

/**
 * How far this server has replayed a chain itself, and the image it ended holding.
 *
 * [link] is the ordinal of the last session replayed and agreed with, or -1 for nothing yet, when
 * [image] is the anchor: the last export this server wrote, or null for a character played from a
 * New Game -- and null there is a real starting point, because the port's own "no save data" path
 * treats an absent file exactly as a fresh cartridge.
 *
 * The frontier only ever moves forward, which is what keeps this affordable: each session is
 * replayed at most once in a character's life, however many times verification is asked for.
 */
data class Frontier(val link: Int, val image: ByteArray?) {
  override fun equals(other: Any?): Boolean =
      this === other ||
          (other is Frontier &&
              link == other.link &&
              (image?.contentEquals(other.image) ?: (other.image == null)))

  override fun hashCode(): Int = 31 * link + (image?.size ?: 0)
}

/**
 * What a walk of the chain found, and where it left the frontier.
 *
 * [stoppedAt] is the last session the walk replayed, or null when it replayed none; [report] is
 * what that session's replay wrote down about its quit, when the run left one -- the same bytes an
 * import arrives as, which is how a walk knows a monster has been born.
 */
data class Verification(
    val verdict: ReplayVerdict,
    val frontier: Frontier,
    val framesRun: Long,
    val reason: String? = null,
    val divergedLink: Int? = null,
    val divergedFrame: Long? = null,
    val stoppedAt: Int? = null,
    val report: ByteArray? = null,
) {
  override fun equals(other: Any?): Boolean =
      this === other ||
          (other is Verification &&
              verdict == other.verdict &&
              frontier == other.frontier &&
              framesRun == other.framesRun &&
              reason == other.reason &&
              divergedLink == other.divergedLink &&
              divergedFrame == other.divergedFrame &&
              stoppedAt == other.stoppedAt &&
              (report?.contentEquals(other.report) ?: (other.report == null)))

  override fun hashCode(): Int = 31 * verdict.hashCode() + frontier.hashCode()
}

/**
 * Replaying a chain forward from a trusted anchor.
 *
 * **No replay ever starts from an image that arrived.** That is the whole design and it is worth
 * saying once more here, where it is implemented: each session is booted from the image the
 * PREVIOUS session's replay produced, never from the boot image its record names. A save edited at
 * some link's boot replays byte for byte from the edited image -- the recorded inputs genuinely did
 * produce that quit from it -- so a worker that trusted an uploaded boot image would certify the
 * edit. Booting from the frontier instead puts every recorded input under state this server reached
 * itself, and the edit shows up as the quit hash the record claims not matching the one those
 * inputs actually produce.
 *
 * What that buys, precisely: a chain that replays clean is play the engine itself produced, from an
 * export this server wrote or from a New Game. It is not a claim that a person rather than a bot
 * pressed the buttons -- a headless bot writes honest chains at six hundred frames a second, and
 * the clock is the player's to choose, so a chosen seed verifies exactly like a lucky one. That is
 * the same reach cartridge RNG abuse has always had, and it yields only monsters the engine
 * produces.
 */
class ReplayVerifier(
    private val runner: ReplayRunner,
    private val limits: ReplayLimits,
) {

  /**
   * Advance [from] up to and including session [target], and say what happened.
   *
   * Stops at the first session that disagrees or will not run, and -- when [until] is given -- at
   * the first session agreed with whose replay's report satisfies it, which is how a walk stops at
   * the session a monster was born in rather than running to the end. A DIVERGED chain leaves the
   * frontier where it was: the state after a session whose output this server does not believe is
   * not state anything later may be built on.
   */
  fun verify(
      chain: SessionChain,
      from: Frontier,
      target: Int,
      until: ((ByteArray) -> Boolean)? = null,
  ): Verification {
    require(target < chain.links.size) { "there is no session $target in this chain" }
    var frontier = from
    var ran = 0L
    var stopped: Int? = null
    var report: ByteArray? = null

    for (ordinal in (from.link + 1)..target) {
      val link = chain.links[ordinal]
      val recording = chain.recordings[ordinal]
      val reading = ReplayScript.read(recording, limits.recordingBytes)
      if (reading is ScriptReading.Refused) {
        // Admission already read this file once. Getting here means the bytes changed underneath
        // the request, which is a fault of this server's own store and not of the player's.
        return inconclusive(frontier, ran, stopped, "session ${ordinal + 1}: ${reading.why}")
      }
      val frames = ReplayAdmission.runLength(link, reading as ScriptReading.Ok, limits)

      val outcome =
          runner.run(
              ReplayRun(
                  revision =
                      link.revision
                          ?: return inconclusive(
                              frontier, ran, stopped, "session ${ordinal + 1} names no build"),
                  bootImage = frontier.image,
                  rtc = link.rtc,
                  recording = recording,
                  frames = frames,
              ))
      ran += frames

      when (outcome) {
        is ReplayOutcome.Broke ->
            return inconclusive(frontier, ran, stopped, "session ${ordinal + 1}: ${outcome.why}")
        is ReplayOutcome.Quit -> {
          if (outcome.sha256 != link.quitSha256) {
            log.info {
              "replay diverged at session ${ordinal + 1} of ${chain.links.size}: the recorded input" +
                  " produced ${outcome.sha256}, the record claims ${link.quitSha256}"
            }
            return Verification(
                verdict = ReplayVerdict.DIVERGED,
                frontier = frontier,
                framesRun = ran,
                reason = "session ${ordinal + 1} did not produce the save it says it did",
                divergedLink = ordinal,
                divergedFrame = frames,
                stoppedAt = stopped,
            )
          }
          frontier = Frontier(ordinal, outcome.image)
          stopped = ordinal
          report = outcome.report
          if (until != null && outcome.report != null && until(outcome.report)) break
        }
      }
    }
    return Verification(ReplayVerdict.VERIFIED, frontier, ran, stoppedAt = stopped, report = report)
  }

  private fun inconclusive(frontier: Frontier, ran: Long, stopped: Int?, why: String) =
      Verification(ReplayVerdict.INCONCLUSIVE, frontier, ran, why, stoppedAt = stopped)
}

/**
 * What a verdict costs, which is the other half of the fee being honest.
 *
 * The fee says a true thing -- an hour of trust costs an hour of replay -- so it is kept whenever
 * the replay actually happened and the answer was about the save: VERIFIED, and DIVERGED, which is
 * the answer the player asked for and got. It goes back whenever the answer was about this server
 * instead: a crash in the port, a wall-clock kill, a queue that ran out of week, a refusal before a
 * frame was run. Nobody pays for our bugs, and nobody gets a free retry by editing a save until the
 * worker falls over.
 *
 * [saidWhatItHeld] is the one way a VERIFIED answer can still be about this server. A chain that
 * agreed session for session but whose last quit the worker could not read names nothing the
 * verdict can speak for, so no mark comes off and the hours were spent proving something the player
 * cannot use. An ask about one monster always said what it held: the player named it.
 */
fun keepsTheFee(verdict: ReplayVerdict, saidWhatItHeld: Boolean): Boolean =
    when (verdict) {
      ReplayVerdict.VERIFIED -> saidWhatItHeld
      ReplayVerdict.DIVERGED -> true
      ReplayVerdict.INCONCLUSIVE,
      ReplayVerdict.UNVERIFIABLE -> false
      ReplayVerdict.HELD,
      ReplayVerdict.PENDING -> true
    }

/** What goes back of [paid], which is all of it or none. */
fun refundFor(verdict: ReplayVerdict, paid: Int, saidWhatItHeld: Boolean = true): Int =
    if (keepsTheFee(verdict, saidWhatItHeld)) 0 else paid

/** The one verdict that takes the provenance mark off anything. */
fun clearsTheMark(verdict: ReplayVerdict): Boolean = verdict == ReplayVerdict.VERIFIED
