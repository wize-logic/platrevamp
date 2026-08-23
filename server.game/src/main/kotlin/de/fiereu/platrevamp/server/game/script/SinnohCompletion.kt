package de.fiereu.platrevamp.server.game.script

import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.server.game.services.VmStoryKeys
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * The story state a character who has finished Sinnoh carries.
 *
 * What counts as finished is what [ScriptContext.clearGame] leaves behind — the game completed
 * flag, the communication club, one league victory — plus the evidence that earns it: the eight
 * badges, the eight leaders, the Elite Four, the champion, the Galactic plot from Celestic Town to
 * the Distortion World, and a Sinnoh dex seen and caught end to end with the national dex switched
 * on. It is not a replay of the story: the opening's `FLAG_HIDE_*` cast stays hidden, which is
 * where a played-out story leaves them anyway.
 *
 * Two vocabularies, one state. The named `sinnoh/FLAG_*` keys are what the ported Kotlin corpus
 * reads through [ScriptContext]; `sinnoh/vm/flag/N` is the seat the client's own script VM is
 * handed on join ([VmStoryKeys]). That seat is absolute — the client clears the engine's whole
 * `VarsFlags` block and rebuilds it from what arrives — so the seat has to carry the opening's
 * flags too, or a finished character would wake up with every hidden story actor standing on the
 * map. The same goes for the vars: seating flags and no vars would zero the block's var half.
 */
internal object SinnohCompletion {

  private val REGION_NAME = Region.SINNOH.name.lowercase()
  private val REGION_ID = Region.SINNOH.wireValue

  /** Hall of Fame entries. One run through the league, not a farmed counter. */
  private const val LEAGUE_VICTORIES = 1

  /** The decomp flags a finished story leaves set, beside the ones the opening already sets. */
  private val STORY_FLAGS =
      setOf(
          SinnohFlags.FLAG_GAME_COMPLETED,
          SinnohFlags.FLAG_COMMUNICATION_CLUB_ACCESSIBLE,
          SinnohFlags.FLAG_HAS_POKEDEX,
          // The bag itself. Nobody finishes Sinnoh without one, and the client hides the BAG row
          // of its start menu outright while this is clear (start_menu.c,
          // StartMenu_GetNormalHiddenOptions) — so a finished character seeded without it cannot
          // reach a single item they are holding, the Explorer Kit included.
          SinnohFlags.FLAG_BAG_ACQUIRED,
          // And the kit. The seeder puts one in the bag; this is what the world reads to know it
          // is there — the Eterna underground man's second line, the Mining Museum's door, and the
          // two TV segments that need a digger.
          SinnohFlags.FLAG_RECEIVED_EXPLORER_KIT,
          SinnohFlags.FLAG_DEFEATED_TRAINER_LEADER_ROARK,
          SinnohFlags.FLAG_DEFEATED_TRAINER_LEADER_GARDENIA,
          SinnohFlags.FLAG_DEFEATED_TRAINER_LEADER_MAYLENE,
          SinnohFlags.FLAG_DEFEATED_TRAINER_LEADER_WAKE,
          SinnohFlags.FLAG_DEFEATED_TRAINER_LEADER_FANTINA,
          SinnohFlags.FLAG_DEFEATED_TRAINER_LEADER_BYRON,
          SinnohFlags.FLAG_DEFEATED_TRAINER_LEADER_CANDICE,
          SinnohFlags.FLAG_DEFEATED_TRAINER_LEADER_VOLKNER,
          SinnohFlags.FLAG_DEFEATED_TRAINER_ELITE_FOUR_AARON,
          SinnohFlags.FLAG_DEFEATED_TRAINER_ELITE_FOUR_BERTHA,
          SinnohFlags.FLAG_DEFEATED_TRAINER_ELITE_FOUR_FLINT,
          SinnohFlags.FLAG_DEFEATED_TRAINER_ELITE_FOUR_LUCIAN,
          SinnohFlags.FLAG_DEFEATED_TRAINER_CHAMPION_CYNTHIA,
          SinnohFlags.FLAG_DEFEATED_TRAINER_GALACTIC_BOSS_CYRUS_CELESTIC_TOWN_RUINS,
          SinnohFlags.FLAG_DEFEATED_TRAINER_GALACTIC_BOSS_CYRUS_GALACTIC_HQ,
          SinnohFlags.FLAG_DEFEATED_TRAINER_COMMANDER_MARS_SPEAR_PILLAR,
          SinnohFlags.FLAG_DEFEATED_TRAINER_COMMANDER_JUPITER_SPEAR_PILLAR,
          SinnohFlags.FLAG_DEFEATED_TRAINER_GALACTIC_BOSS_CYRUS_DISTORTION_WORLD,
          SinnohFlags.FLAG_DISTORTION_WORLD_PUZZLE_FINISHED,
          SinnohFlags.FLAG_UNLOCKED_DIALGA_PALKIA_SPEAR_PILLAR,
      )

  /**
   * The keys this server owns rather than the decomp: the badge case ([Badge]), and the dex, which
   * is complete for Sinnoh and upgraded to national — the pair of them being what earns the upgrade
   * in the first place.
   */
  private val SERVER_FLAGS =
      Badge.entries.map { it.keyIn(REGION_NAME) }.toSet() +
          Pokedex.nationalDexKey(REGION_NAME) +
          SinnohDex.localSpecies().flatMap {
            listOf(Pokedex.seenKey(REGION_NAME, it), Pokedex.caughtKey(REGION_NAME, it))
          }

  /** Every flag a finished character holds, given the [opening] flags their region starts under. */
  fun flags(opening: Set<String>): Set<String> {
    val named = opening + STORY_FLAGS
    return named + SERVER_FLAGS + named.mapNotNull(::vmFlagKey)
  }

  /** Every var a finished character holds, given the [opening] vars their region starts under. */
  fun vars(opening: Map<String, Int>): Map<String, Int> =
      opening +
          opening.mapNotNull { (key, value) -> vmVarKey(key)?.let { it to value } } +
          (Pokedex.leagueVictoriesKey(REGION_NAME) to LEAGUE_VICTORIES)

  private fun vmFlagKey(key: String): String? =
      SinnohFlags.numericId(key)?.let { VmStoryKeys.flag(REGION_ID, it) }

  private fun vmVarKey(key: String): String? =
      SinnohVars.numericId(key)?.let { VmStoryKeys.variable(REGION_ID, it) }
}
