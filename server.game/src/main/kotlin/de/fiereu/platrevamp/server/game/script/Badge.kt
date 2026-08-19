package de.fiereu.platrevamp.server.game.script

/**
 * The eight gym badges, in the decomp's own `BADGE_ID_*` order, so an ordinal here is that id.
 *
 * The cartridge keeps them as a bitfield in `TrainerInfo`, beside neither the flag table nor the
 * var table. This server keeps each one as a story flag, `region/BADGE_ID_NAME` in the same
 * spelling every other story key uses (SETTLED §86) — the store is already per-character, already
 * persists, and is already what a ported script can read. `LocalPlayerStatePacket.badges` is the
 * wire the client has always parsed for them, filled from that same store rather than from a second
 * one.
 */
enum class Badge {
  COAL,
  FOREST,
  COBBLE,
  FEN,
  RELIC,
  MINE,
  ICICLE,
  BEACON;

  /** The story key this badge is held under for a player in [regionName]. */
  fun keyIn(regionName: String): String = "$regionName/BADGE_ID_$name"

  companion object {
    /** The wire id of a badge, which is its decomp `BADGE_ID_*` value. */
    fun wireId(badge: Badge): Short = badge.ordinal.toShort()
  }
}
