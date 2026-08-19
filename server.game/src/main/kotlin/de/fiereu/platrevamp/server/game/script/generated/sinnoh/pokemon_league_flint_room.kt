package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.PokemonLeagueFlintRoom
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

/**
 * Flint. His words branch on [ScriptContext.isGameCompleted]; the rematch trainer is
 * `FLAG_ARRESTED_CHARON_STARK_MOUNTAIN`. The stamp-in-place intro walk is presentation.
 */
internal object PokemonLeagueFlintRoom_Flint : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_DEFEATED_FLINT)) {
      ctx.say(
          if (ctx.isGameCompleted()) PokemonLeagueFlintRoom.FlintGameCompletedPostBattle
          else PokemonLeagueFlintRoom.FlintPostBattle)
      return
    }
    if (ctx.isGameCompleted()) {
      ctx.say(PokemonLeagueFlintRoom.FlintGameCompletedIntro)
    } else {
      ctx.say(PokemonLeagueFlintRoom.FlintIntroPart1)
      ctx.say(PokemonLeagueFlintRoom.FlintIntroPart2)
    }
    val trainer =
        if (ctx.isFlagSet(SinnohFlags.FLAG_ARRESTED_CHARON_STARK_MOUNTAIN)) FLINT_REMATCH
        else FLINT
    if (ctx.trainerBattle(trainer) != BattleResult.VICTORY) return
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_FLINT)
    ctx.removeNpc(EXIT_DOOR)
    ctx.say(
        if (ctx.isGameCompleted()) PokemonLeagueFlintRoom.FlintGameCompletedDefeat
        else PokemonLeagueFlintRoom.FlintDefeat)
  }
}

internal object PokemonLeagueFlintRoom_OnFrame_EnterRoom : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveSelf(MovementStep.WALK_UP, MovementStep.WALK_UP)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_POKEMON_LEAGUE_FLINT_ROOM_ENTRANCE_DOOR)
    ctx.showNpc(ENTRANCE_DOOR)
  }
}

/** Script ids on `MAP_HEADER_POKEMON_LEAGUE_FLINT_ROOM`, keyed `region:bank:map:id`. */
internal val PokemonLeagueFlintRoomScripts: Map<String, Script> =
    mapOf(
        "3:0:181:1" to PokemonLeagueFlintRoom_Flint,
        "3:0:181:2" to PokemonLeagueFlintRoom_OnFrame_EnterRoom,
    )

/** `LOCALID_ENTRANCE_DOOR`, `LOCALID_EXIT_DOOR`. */
private const val ENTRANCE_DOOR = 1
private const val EXIT_DOOR = 2

/** `TRAINER_ELITE_FOUR_FLINT` / `_REMATCH`. */
private const val FLINT = 263
private const val FLINT_REMATCH = 868
