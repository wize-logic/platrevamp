package de.fiereu.platrevamp.server.game.services

import de.fiereu.platrevamp.server.game.script.Badge

/**
 * Rows of the 0xCB report and seat that are not the engine's `VarsFlags` block.
 *
 * The client keeps a declared band of ids (2912..3071, `mmo/include/client.h`) for state the engine
 * holds outside that block but which a rejoin would otherwise lose, because the play path rolls a
 * fresh save every join. Most of them the server stores like any other vm row and never reads. The
 * two here it reads, because it already holds the same fact somewhere else and the two must agree:
 * - a badge is a story flag under [Badge.key], which the trainer card, the HM gates and the offline
 *   import all read, so a badge row is turned into that flag rather than stored as a number;
 * - the black-out respawn is the character's `lastHealLocation`, which the server-run white out and
 *   the one-hop check read, so a respawn row is turned into that location.
 *
 * The numbers are the client's (`MMO_SCRIPT_FLAG_BADGE_BASE`, `MMO_SCRIPT_VAR_RESPAWN`), pinned by
 * `SyntheticRowsTest` against the header that defines them.
 */
internal object SyntheticRows {
  /** The running shoes, stored as a plain vm flag; named here only so the band reads whole. */
  const val RUNNING_SHOES = 3000

  /** Flag ids of the eight Sinnoh badges, in `BADGE_ID_*` order: this plus the badge's ordinal. */
  const val BADGE_BASE = 3001

  /** The var id carrying the engine's black-out warp id, `spawn_locations.c`'s 1-based row. */
  const val RESPAWN = 3009

  /** The badge a flag id names, or null for a flag that is not one. */
  fun badgeOf(flagId: Int): Badge? =
      (flagId - BADGE_BASE).takeIf { it in 0 until Badge.PER_REGION }?.let { Badge.entries[it] }
}
