package de.fiereu.platrevamp.server.game.script

/**
 * The gym badges, eight per region, in each cartridge's own `BADGE_ID_*` order.
 *
 * The cartridge keeps them as a bitfield in `TrainerInfo`, beside neither the flag table nor the
 * var table. This server keeps each one as a story flag, `region/BADGE_ID_NAME` in the same
 * spelling every other story key uses (SETTLED §86) — the store is already per-character, already
 * persists, and is already what a ported script can read. `LocalPlayerStatePacket.badges` is the
 * wire the client has always parsed for them, filled from that same store rather than from a second
 * one.
 *
 * Sinnoh's eight come first so that a wire id below eight is what it always was and what the client
 * seats into the engine's own eight-bit case. Johto's and Kanto's follow in HeartGold's `BADGE_*`
 * order (`include/constants/badge.h`, Zephyr 0 to Earth 15), and a ported gym leader awards them
 * (`TrainerDef.badge`, read out of the gym scripts that say `GiveBadge`).
 */
enum class Badge(val home: String) {
  COAL("sinnoh"),
  FOREST("sinnoh"),
  COBBLE("sinnoh"),
  FEN("sinnoh"),
  RELIC("sinnoh"),
  MINE("sinnoh"),
  ICICLE("sinnoh"),
  BEACON("sinnoh"),
  ZEPHYR("johto"),
  HIVE("johto"),
  PLAIN("johto"),
  FOG("johto"),
  STORM("johto"),
  MINERAL("johto"),
  GLACIER("johto"),
  RISING("johto"),
  BOULDER("kanto"),
  CASCADE("kanto"),
  THUNDER("kanto"),
  RAINBOW("kanto"),
  SOUL("kanto"),
  MARSH("kanto"),
  VOLCANO("kanto"),
  EARTH("kanto");

  /** The story key this badge is held under for a player in [regionName]. */
  fun keyIn(regionName: String): String = "$regionName/BADGE_ID_$name"

  /** The story key this badge is held under in its own region, which is where it is earned. */
  val key: String
    get() = keyIn(home)

  companion object {
    /** The wire id of a badge: Sinnoh's `BADGE_ID_*` value, then HeartGold's plus eight. */
    fun wireId(badge: Badge): Short = badge.ordinal.toShort()

    /** How many a region has, and the first wire id of each region's eight. */
    const val PER_REGION = 8
  }
}
