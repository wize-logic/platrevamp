package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.PokemonLeagueHallOfFame
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * The Hall of Fame. The words still branch on how many times the player has stood here.
 * `clearGame` is the morning after: the flag, the victory count, the club, a heal. The Hall of
 * Fame cutscene, the healing animation, the credits and `OS_ResetSystem` are presentation or a
 * reboot, and they do not run. Local ids are the events-file order: Cynthia is 0, Rowan is 1.
 */
internal object PokemonLeagueHallOfFame_OnFrame_EnterHallOfFame : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveSelf(*List(8) { MovementStep.WALK_UP }.toTypedArray())
    if (ctx.leagueVictories() == 0) {
      ctx.sayNpc(ROWAN, PokemonLeagueHallOfFame.BeenAWhileSinceIEnteredThisRoom)
      ctx.sayNpc(CYNTHIA, PokemonLeagueHallOfFame.LastTimeWasLongTimeAgo)
    } else {
      ctx.sayNpc(ROWAN, PokemonLeagueHallOfFame.AlwaysStraighterThanUsual)
      ctx.sayNpc(CYNTHIA, PokemonLeagueHallOfFame.LegacyToPokemonAndTrainers)
    }
    ctx.sayNpc(
        CYNTHIA,
        if (ctx.isFemale) PokemonLeagueHallOfFame.WelcomeToTheHallOfFameFemale
        else PokemonLeagueHallOfFame.WelcomeToTheHallOfFameMale,
    )
    ctx.moveSelf(MovementStep.WALK_UP, MovementStep.WALK_UP)
    ctx.say(PokemonLeagueHallOfFame.RecordYourNameAndPokemon)
    ctx.setFlag(SinnohFlags.FLAG_UNLOCKED_VS_SEEKER_LVL_4)
    applyHallOfFameVictoryFlags(ctx)
    ctx.clearGame()
  }
}

/** Script ids on `MAP_HEADER_POKEMON_LEAGUE_HALL_OF_FAME`, keyed `region:bank:map:id`. */
internal val PokemonLeagueHallOfFameScripts: Map<String, Script> =
    mapOf(
        "3:0:187:1" to PokemonLeagueHallOfFame_OnFrame_EnterHallOfFame,
    )

/**
 * The decomp's `PokemonLeagueHallOfFame_SetHallOfFameVictoryFlagsAndVars`. Spring Path stays
 * closed: `EnableHiddenLocation` has no primitive. Dummy var 0x40F4 is dropped.
 */
private fun applyHallOfFameVictoryFlags(ctx: ScriptContext) {
  ctx.clearFlag(SinnohFlags.FLAG_HIDE_DAY_CARE_GYM_GUIDE)
  ctx.clearFlag(SinnohFlags.FLAG_ALT_MUSIC_CHAMPION_ROOM)
  if (!ctx.isFlagSet(SinnohFlags.FLAG_CAUGHT_DIALGA)) {
    ctx.setVar(SinnohVars.VAR_SPEAR_PILLAR_DIALGA_STATE, 0)
  }
  if (!ctx.isFlagSet(SinnohFlags.FLAG_CAUGHT_PALKIA)) {
    ctx.setVar(SinnohVars.VAR_SPEAR_PILLAR_PALKIA_STATE, 0)
  }
  if (!ctx.isFlagSet(SinnohFlags.FLAG_CAUGHT_HEATRAN) &&
      ctx.isFlagSet(SinnohFlags.FLAG_TALKED_TO_BATTLEGROUND_BUCK)) {
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_STARK_MOUNTAIN_ROOM_3_HEATRAN)
    ctx.setVar(SinnohVars.VAR_STARK_MOUNTAIN_ROOM_3_STATE, 1)
  }
  if (!ctx.isFlagSet(SinnohFlags.FLAG_CAUGHT_REGIGIGAS) && ctx.isNationalDexEnabled()) {
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_SNOWPOINT_TEMPLE_B5F_REGIGIGAS)
  }
  if (!ctx.isFlagSet(SinnohFlags.FLAG_CAUGHT_AZELF)) {
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_VALOR_CAVERN_AZELF)
  }
  if (!ctx.isFlagSet(SinnohFlags.FLAG_CAUGHT_UXIE)) {
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_ACUITY_CAVERN_UXIE)
  }
  if (!ctx.isFlagSet(SinnohFlags.FLAG_CAUGHT_GIRATINA)) {
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_TURNBACK_CAVE_GIRATINA_ROOM_GIRATINA)
  }
  if (ctx.getVar(SinnohVars.VAR_ROAMING_MESPRIT_STATE) == ROAMER_STATE_DEFEATED) {
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_VERITY_CAVERN_MESPRIT)
    ctx.setVar(SinnohVars.VAR_ROAMING_MESPRIT_STATE, ROAMER_STATE_RESET)
  }
  if (ctx.getVar(SinnohVars.VAR_ROAMING_CRESSELIA_STATE) == ROAMER_STATE_DEFEATED) {
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_FULLMOON_ISLAND_FOREST_CRESSELIA)
    ctx.setVar(SinnohVars.VAR_ROAMING_CRESSELIA_STATE, ROAMER_STATE_RESET)
  }
  if (ctx.getVar(SinnohVars.VAR_ROAMING_MOLTRES_STATE) == ROAMER_STATE_DEFEATED) {
    ctx.setVar(SinnohVars.VAR_ROAMING_MOLTRES_STATE, ROAMER_STATE_RESET)
  }
  if (ctx.getVar(SinnohVars.VAR_ROAMING_ZAPDOS_STATE) == ROAMER_STATE_DEFEATED) {
    ctx.setVar(SinnohVars.VAR_ROAMING_ZAPDOS_STATE, ROAMER_STATE_RESET)
  }
  if (ctx.getVar(SinnohVars.VAR_ROAMING_ARTICUNO_STATE) == ROAMER_STATE_DEFEATED) {
    ctx.setVar(SinnohVars.VAR_ROAMING_ARTICUNO_STATE, ROAMER_STATE_RESET)
  }
  if (ctx.getVar(SinnohVars.VAR_PLAYER_HOUSE_POSTGAME_STATE) == 0) {
    ctx.setVar(SinnohVars.VAR_PLAYER_HOUSE_POSTGAME_STATE, 1)
  }
  ctx.clearFlag(SinnohFlags.FLAG_HIDE_SANDGEM_TOWN_COUNTERPART)
  if (!ctx.isFlagSet(SinnohFlags.FLAG_TALKED_TO_VEILSTONE_STORE_B1F_PROF_ROWAN)) {
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_VEILSTONE_STORE_B1F_PROF_ROWAN)
  }
  ctx.clearFlag(SinnohFlags.FLAG_HIDE_CANALAVE_LIBRARY_1F_LUCIAN)
  ctx.clearFlag(SinnohFlags.FLAG_TALKED_TO_CELESTIC_TOWN_CAVE_CYNTHIA)
  ctx.setFlag(SinnohFlags.FLAG_HIDE_SENDOFF_SPRING_CYNTHIA)
}

/** `LOCALID_CYNTHIA` / `LOCALID_PROF_ROWAN`. Events-file order. */
private const val CYNTHIA = 0
private const val ROWAN = 1

private const val ROAMER_STATE_DEFEATED = 2
private const val ROAMER_STATE_RESET = 3
