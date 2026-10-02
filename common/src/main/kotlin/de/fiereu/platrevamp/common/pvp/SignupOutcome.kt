package de.fiereu.platrevamp.common.pvp

/**
 * What a matchmaking signup may be answered with.
 *
 * Eighteen codes, and this is the whole vocabulary: a server that wants to refuse a party has to
 * say so in one of these, because the client renders the sentence the code names and has no other.
 * [stringId] is the competitive string table's id for that sentence.
 *
 * [ACCEPTED] is the only one that opens anything. [CLAUSE_VIOLATED] is the only one whose packet
 * also carries a [Clause], and [NEEDS_BADGES] the only one that carries a count.
 *
 * Three of the twenty entries in the source table share byte 13, and the client's own lookup keeps
 * the last of them, so 13 means [REQUIREMENTS_NOT_MET] here and the other two are unreachable.
 * `mmo/docs/PVP.md` carries the reasoning.
 */
enum class SignupOutcome(val id: Byte, val stringId: Int) {
  ACCEPTED(0, 0),
  ALREADY_REGISTERED(1, 5600),
  INVALID_LEVEL(2, 5601),
  PARTY_SIZE(3, 5602),
  UNKNOWN(4, 5603),
  CLAUSE_VIOLATED(5, 5604),
  MONSTER_BANNED(6, 5605),
  TOURNAMENT_INVALID(7, 5606),
  NOT_A_PARTICIPANT(8, 5607),
  SIGNUP_REQUIREMENTS(9, 5608),
  NOT_ENOUGH_BATTLE_POINTS(10, 5611),
  TIERING_OR_BAN(11, 5609),
  STORYLINE_INCOMPLETE(12, 5610),
  REQUIREMENTS_NOT_MET(13, 5608),
  BUSY(14, 5622),
  NEEDS_BADGES(15, 5624),
  STORYLINE_TEAM_IN_INCOMPLETE_REGION(16, 5635),
  RESTRICTED_FOR_UNFAIR_PLAY(17, 6078);

  /** True while this answer opens a signup rather than refusing one. */
  val accepted: Boolean
    get() = this == ACCEPTED

  companion object {
    fun fromId(id: Byte): SignupOutcome? = entries.firstOrNull { it.id == id }
  }
}
