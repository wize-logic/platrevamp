package de.fiereu.platrevamp.server.game.services

/**
 * What a character may be called.
 *
 * A name was anything at all up to thirty-two characters, which is two problems rather than one.
 *
 * The first is that a name is drawn, by every client, in a font this project builds a glyph table
 * for. A name made of control characters, combining marks or right-to-left overrides is a name that
 * other people's screens have to render, and the sender is not the one who finds out what it does
 * to them. Restricting the alphabet is the whole fix for that, and it costs nothing anyone wants:
 * the games' own names are this alphabet.
 *
 * The second is that a name is an identity. Unicode has several dozen characters that draw like a
 * Latin `a`, so without an alphabet there is no such thing as a taken name: `Аdmin` with a Cyrillic
 * А is a different row in the database and the same word on the screen. The uniqueness check the
 * store already does is only worth having once the alphabet makes two names that look alike be the
 * same name.
 *
 * The reserved list is short on purpose. It holds the words that would let somebody speak as this
 * server rather than as a player, matched on the name with its separators taken out so that `G_M`
 * and `g m` do not walk around it. It deliberately does not try to catch every name a person might
 * find offensive: that is moderation, it needs a human, and a filter that pretends otherwise mostly
 * annoys people called Cummings.
 */
object CharacterNames {

  const val MAX_LENGTH = 32

  /**
   * Letters, digits, and the three separators a person's name really uses.
   *
   * ASCII only. The client's own text path has a glyph for every one of these and a name that needs
   * more than them is not a name this world can draw everywhere it has to.
   */
  private val ALLOWED = Regex("^[A-Za-z][A-Za-z0-9 '.\\-]*$")

  /** Words that would make a player sound like the server or its staff. */
  private val RESERVED =
      setOf(
          "admin",
          "administrator",
          "gm",
          "gamemaster",
          "mod",
          "moderator",
          "staff",
          "support",
          "system",
          "server",
          "console",
          "official",
          "platrevamp",
          "developer",
          "dev",
      )

  /** Why a name was refused, for the log line. Null when it was not. */
  fun refuse(name: String): String? {
    if (name.isEmpty()) return "empty"
    if (name.length > MAX_LENGTH) return "longer than $MAX_LENGTH"
    if (!ALLOWED.matches(name)) return "holds something outside letters, digits and ' . -"
    if (name.contains("  ")) return "holds a run of spaces"
    if (name.endsWith(" ") || name.endsWith("-") || name.endsWith("'")) return "ends on a separator"
    if (normalize(name) in RESERVED) return "is a word this server speaks with"
    return null
  }

  /** The name with its separators and case taken out, which is the form two names collide in. */
  private fun normalize(name: String): String = name.filter { it.isLetterOrDigit() }.lowercase()
}
