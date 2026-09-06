package de.fiereu.platrevamp.server.game.offline.verify

import java.time.LocalDateTime

/**
 * What replaying a chain would prove, once somebody has run it.
 *
 * Only [VERIFIED] takes the provenance mark off an import's monsters. The other three leave it
 * exactly where it was, which is the whole reason this can be refused at any point: the marked
 * state is the safe state, and a verdict is a pass out of it rather than a punishment for lacking
 * one.
 */
enum class ReplayVerdict {
  /** Kept as evidence, and nothing asked about it yet. A chain's state, never a request's. */
  HELD,
  /** Asked for and not yet answered. A request's state. */
  PENDING,
  /** Every link replayed from a trusted anchor to the image the record claims. */
  VERIFIED,
  /**
   * A hash disagreed at a named link and frame: the engine says these inputs did not produce that
   * save. That is a moderator's evidence of an edit, and the only verdict a fee is kept on.
   */
  DIVERGED,
  /**
   * A crash, the wall-clock kill, or the port refusing a script it had already accepted. Evidence
   * of a port bug or a lost file and of nothing about the player, so the money goes back.
   */
  INCONCLUSIVE,
  /** Refused before a frame was replayed, or aged out of the queue. The reason is written down. */
  UNVERIFIABLE,
}

/** Whether a chain is kept as evidence at all. */
sealed interface Admission {
  /** [frames] is what replaying the whole chain would run, which is what the caps are on. */
  data class Kept(val frames: Long) : Admission

  data class Unverifiable(val why: String) : Admission
}

/** Whether a request is taken, and what the player pays for it. */
sealed interface RequestAdmission {
  /** [frames] is the most the walk can run; [fee] is taken on it and the unused part comes back. */
  data class Queued(val frames: Long, val fee: Int) : RequestAdmission

  data class Refused(val why: String) : RequestAdmission
}

/**
 * What this server knows that the chain cannot tell it.
 *
 * [trustedAnchors] are the hashes of the exports this server itself wrote for the character,
 * booted, agreed with and still holds -- every one of them a point a chain may start from. An EMPTY
 * set is a character that has never carried a game out from here, and a chain that starts from no
 * file at all is then honest: that is a New Game, which the worker reproduces by starting with
 * none.
 *
 * ALL OF THEM RATHER THAN THE NEWEST, since 2026-09-06. While a saved game lived on one machine the
 * newest was the only one that could be honest, because the next thing to happen to a character was
 * always the play after its last export. A game can now be carried to another machine, played there
 * for as long as the player likes and brought back -- and by then this character may have carried
 * another game out here, so the chain that comes home names an older copy, truthfully. Nothing is
 * loosened: an anchor is still an image this server wrote and checked, and [ReplayVerifier] still
 * boots that image rather than anything uploaded.
 */
data class VerifierState(val trustedAnchors: Set<String>, val pinnedRevisions: Set<Int>)

/** What this server knows about the character asking, at the moment they ask. */
data class RequestState(
    val framesSpentThisWeek: Long,
    val freeFramesLeftThisWeek: Long,
    val requestsInFlightForCharacter: Int,
    val queueDepth: Int,
)

/**
 * Rules 2 and 3: everything that can refuse a chain before a single frame is replayed, and then
 * what can refuse an ask about it.
 *
 * The order below is the order a person would read the file in, and every branch says which line of
 * which link it did not like. That matters more here than anywhere else in the import: a refusal is
 * the ONLY answer an honest player gets from this service, so an unexplained one is a bug report
 * nobody can write.
 *
 * The one structural rule worth stating on its own is the anchor. A link is honest by construction
 * only relative to the image it BOOTED from, so a boot image the client supplies proves nothing: a
 * save edited at a link's boot replays byte for byte from the edited image, because those inputs
 * genuinely did produce that quit from it. The only trace is that the boot hash is not the previous
 * link's quit hash -- and both of those are lines the client wrote, so it just restates the earlier
 * one and the inconsistency slides back onto a link nobody replayed. Checking the linkage here does
 * not catch that and is not meant to: it is a cheap way to refuse an obviously torn chain before
 * spending a core on it. What actually catches the edit is that the worker never boots from an
 * uploaded image at all, which is [ReplayVerifier]'s business.
 */
object ReplayAdmission {

  fun check(
      chain: SessionChain,
      uploadedSaveSha256: String,
      state: VerifierState,
      limits: ReplayLimits,
      now: LocalDateTime,
  ): Admission {
    if (limits.cores == 0) return no("verification is switched off on this server")
    if (chain.links.isEmpty()) return no("the chain has no sessions in it")
    if (chain.bytes > limits.chainBytes) {
      return no(
          "the chain is ${chain.bytes} bytes, over the ${limits.chainBytes} this server takes")
    }

    // The root. A chain whose first session booted from anything but the anchor it names has
    // nowhere honest to start, and no amount of replaying fixes that.
    val first = chain.links.first()
    val anchor = chain.anchorSha256
    if (anchor == null) {
      // No file at all, which is a New Game -- honest only from a character that has never had a
      // copy handed to it here. One that has is claiming its play began before a game this server
      // itself wrote out.
      if (state.trustedAnchors.isNotEmpty()) {
        return no("the chain says it started from no saved game, and this character was handed one")
      }
    } else if (anchor !in state.trustedAnchors) {
      return no("the chain claims an anchor this server did not write")
    }
    if (first.bootSha256 != anchor) {
      return no(
          if (anchor == null)
              "the first session booted from a save that was here before it, so there is nothing to" +
                  " start from: play once online, or start a new file"
          else "the first session did not boot from the copy the chain says it started from")
    }

    var frames = 0L
    var previous: SessionLink? = null
    chain.links.forEachIndexed { ordinal, link ->
      val where = "session ${ordinal + 1}"

      if (link.revision == null) return no("$where does not say which build played it")
      if (link.revision !in state.pinnedRevisions) {
        return no("$where was played by build ${link.revision}, which this server cannot run")
      }

      val recording = chain.recordings[ordinal]
      when (val reading = ReplayScript.read(recording, limits.recordingBytes)) {
        is ScriptReading.Refused -> return no("$where: ${reading.why}")
        is ScriptReading.Ok -> {
          if (link.recordingSha256 != sha256(recording)) {
            return no("$where sent a recording that is not the one it wrote down")
          }
          val run = runLength(link, reading, limits)
          if (run <= 0) return no("$where has no frames to replay")
          if (link.endFrame != null && link.endFrame < reading.lastFrame) {
            return no("$where claims it ended at frame ${link.endFrame}, before its last button")
          }
          if (run > limits.linkFrames) {
            return no(
                "$where is $run frames, over the ${limits.linkFrames} one session may be; save and" +
                    " start a new one to keep it verifiable")
          }
          frames += run
        }
      }

      val before = previous
      if (before != null) {
        if (link.bootSha256 == null || link.bootSha256 != before.quitSha256) {
          return no("$where did not start from the save the one before it left")
        }
        if (!link.rtc.isAfter(before.rtc)) {
          return no("$where was played before the one in front of it, by its own clock")
        }
      }
      if (link.rtc.isAfter(now)) return no("$where was played later than this server's own clock")
      previous = link
    }

    val last = chain.links.last()
    if (last.quitSha256 == null) return no("the last session left no save at all")
    if (last.quitSha256 != uploadedSaveSha256) {
      return no("the last session's save is not the file that was imported")
    }

    if (frames > limits.chainFrames) {
      return no(
          "the chain is $frames frames, over the ${limits.chainFrames} this server replays at once")
    }
    return Admission.Kept(frames)
  }

  /**
   * Whether an ask is taken: the queue, the character's own queue, the week, and the price.
   *
   * [frames] is the most the walk could run -- everything between the frontier and the end of the
   * chain -- because where a monster's birth is cannot be known before the sessions in front of it
   * have been replayed. The fee is taken on that and the unused part goes back with the verdict.
   */
  fun request(frames: Long, state: RequestState, limits: ReplayLimits): RequestAdmission {
    if (limits.cores == 0) return RequestAdmission.Refused("verification is switched off here")
    if (state.requestsInFlightForCharacter > 0) {
      return RequestAdmission.Refused(
          "you already have a check waiting; it answers before another is taken")
    }
    if (state.queueDepth >= limits.queueDepth) return RequestAdmission.Refused("the queue is full")
    val left = limits.weeklyBudgetLeft(state.framesSpentThisWeek)
    if (frames > left) {
      return RequestAdmission.Refused(
          "you have asked for as much replay as a week allows; try again next week")
    }
    return RequestAdmission.Queued(frames, limits.fee(frames, state.freeFramesLeftThisWeek))
  }

  /**
   * How many frames the worker runs one link for.
   *
   * A session that closed says so and the number is its own. One that crashed says nothing, so it
   * is run to its last input plus the margin: a save completes within that of its confirming press,
   * and a file with nobody pressing anything cannot change again.
   */
  fun runLength(link: SessionLink, reading: ScriptReading.Ok, limits: ReplayLimits): Long =
      link.endFrame ?: (reading.lastFrame + limits.crashMargin)

  private fun no(why: String): Admission = Admission.Unverifiable(why)

  private fun sha256(bytes: ByteArray): String =
      java.security.MessageDigest.getInstance("SHA-256").digest(bytes).joinToString("") {
        "%02x".format(it)
      }
}
