package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.PokemonLeagueAaronRoom
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

/**
 * Aaron. The journal entry is refused (`CreateJournalEvent` in `SCRIPTS.md`); the door and the
 * fight are the room.
 */
internal object PokemonLeagueAaronRoom_Aaron : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_DEFEATED_AARON)) {
      ctx.say(PokemonLeagueAaronRoom.AaronPostBattle)
      return
    }
    ctx.say(PokemonLeagueAaronRoom.AaronIntro)
    val trainer =
        if (ctx.isFlagSet(SinnohFlags.FLAG_ARRESTED_CHARON_STARK_MOUNTAIN)) AARON_REMATCH
        else AARON
    if (ctx.trainerBattle(trainer) != BattleResult.VICTORY) return
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_AARON)
    ctx.removeNpc(EXIT_DOOR)
    ctx.say(PokemonLeagueAaronRoom.AaronDefeat)
  }
}

/** The entrance door slams behind the player. The exit stays until Aaron is beaten. */
internal object PokemonLeagueAaronRoom_OnFrame_EnterRoom : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveSelf(MovementStep.WALK_UP, MovementStep.WALK_UP)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_POKEMON_LEAGUE_AARON_ROOM_ENTRANCE_DOOR)
    ctx.showNpc(ENTRANCE_DOOR)
  }
}

/** Script ids on `MAP_HEADER_POKEMON_LEAGUE_AARON_ROOM`, keyed `region:bank:map:id`. */
internal val PokemonLeagueAaronRoomScripts: Map<String, Script> =
    mapOf(
        "3:0:177:1" to PokemonLeagueAaronRoom_Aaron,
        "3:0:177:2" to PokemonLeagueAaronRoom_OnFrame_EnterRoom,
    )

/** `LOCALID_AARON`, `LOCALID_ENTRANCE_DOOR`, `LOCALID_EXIT_DOOR`. */
private const val ENTRANCE_DOOR = 1
private const val EXIT_DOOR = 2

/** `TRAINER_ELITE_FOUR_AARON` / `_REMATCH`. */
private const val AARON = 261
private const val AARON_REMATCH = 866
