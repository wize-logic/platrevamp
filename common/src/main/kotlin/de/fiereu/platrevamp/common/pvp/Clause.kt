package de.fiereu.platrevamp.common.pvp

/**
 * One rule a format puts on a battle, as the competitive wire numbers them.
 *
 * Thirteen, and this is all of them. The [id] is the wire byte and the ordinal both, [nameStringId]
 * is `5700 + id` and [descriptionStringId] is `5720 + id`; see `mmo/docs/PVP.md` for the sentences.
 *
 * [enforcedBy] is the load-bearing field. Nine of these are a query over a party and the server
 * answers them before a signup is accepted. Three are rules a running fight has to obey, which
 * lives in the engine's own battle script and not here. The thirteenth is neither: it is a
 * disclosure rule, and only the team-preview screen can honour it.
 *
 * [takesNumber] is true for exactly the four whose sentence carries a count, so a caller knows
 * whether a bare clause is a complete answer or still needs its argument.
 */
enum class Clause(
    val id: Byte,
    val enforcedBy: ClauseSite,
    val takesNumber: Boolean = false,
) {
  EVASION(0, ClauseSite.BATTLE),
  SLEEP(1, ClauseSite.BATTLE),
  OHKO(2, ClauseSite.BATTLE),
  UNIQUE_SPECIES(3, ClauseSite.TEAM),
  UNIQUE_ITEM(4, ClauseSite.TEAM),
  UNIQUE_EVOLUTION_TREE(5, ClauseSite.TEAM),
  NO_RENTALS(6, ClauseSite.TEAM),
  MINIMUM_OWN_CAUGHT(7, ClauseSite.TEAM, takesNumber = true),
  ONE_RENTAL_ACROSS_PARTIES(8, ClauseSite.TEAM),
  EXACT_PARTY_SIZE(9, ClauseSite.TEAM, takesNumber = true),
  MINIMUM_LEVEL(10, ClauseSite.TEAM, takesNumber = true),
  MAXIMUM_LEVEL(11, ClauseSite.TEAM, takesNumber = true),
  OPEN_TEAM_SHEET(12, ClauseSite.TEAM_PREVIEW);

  /** The competitive string table's id for this clause's name. */
  val nameStringId: Int
    get() = 5700 + id

  /** The competitive string table's id for the sentence that explains it. */
  val descriptionStringId: Int
    get() = 5720 + id

  companion object {
    fun fromId(id: Byte): Clause? = entries.firstOrNull { it.id == id }
  }
}

/** Which half of the system a [Clause] is the responsibility of. */
enum class ClauseSite {
  /** The server, before a signup is accepted. */
  TEAM,

  /** The engine's battle script, while the fight runs. */
  BATTLE,

  /** The team-preview screen, by showing more than it otherwise would. */
  TEAM_PREVIEW,
}
