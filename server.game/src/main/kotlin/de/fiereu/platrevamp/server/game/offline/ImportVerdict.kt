package de.fiereu.platrevamp.server.game.offline

/**
 * What the door decided about one field of one save.
 *
 * Three shapes, and only one of them is a wall. A [Clamped] value came into range, a [Dropped] one
 * did not cross at all, an [Allowed] one crossed with nothing to check it against and is written
 * down so a later table can be run over the history -- and none of the three ever touches the file
 * on disk. [Refused] turns the whole import away, and exactly two rows may raise one: a structural
 * shape no honest playthrough could have written, and a save that is not this character's game at
 * all (`OfflineImportLegality.refuseForeign`).
 */
sealed interface ImportVerdict {
  /** The field, in words a player reads back in the import's own log line. */
  val what: String
}

data class Clamped(override val what: String, val from: String, val to: String) : ImportVerdict {
  override fun toString(): String = "$what: $from brought to $to"
}

data class Dropped(override val what: String, val why: String) : ImportVerdict {
  override fun toString(): String = "$what dropped: $why"
}

data class Allowed(override val what: String, val note: String) : ImportVerdict {
  override fun toString(): String = "$what allowed: $note"
}

data class Refused(override val what: String, val why: String) : ImportVerdict {
  override fun toString(): String = "$what refused: $why"
}

/**
 * The whole of one import's reading.
 *
 * [save] is the save as it would land -- clamped, with the dropped things gone -- or null when a
 * structural row refused it. [verdicts] is every decision in the order the rows were read, which is
 * both the sentence the player is shown and the line written to the import log.
 */
data class LegalityResult(val save: OfflineSave?, val verdicts: List<ImportVerdict>) {

  val refusal: Refused?
    get() = verdicts.filterIsInstance<Refused>().firstOrNull()

  val accepted: Boolean
    get() = save != null

  fun of(what: String): List<ImportVerdict> = verdicts.filter { it.what == what }
}
