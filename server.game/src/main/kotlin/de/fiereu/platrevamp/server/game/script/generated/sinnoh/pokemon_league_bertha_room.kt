package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.PokemonLeagueBerthaRoom
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

/**
 * Bertha. The journal entry is refused (`CreateJournalEvent` in `SCRIPTS.md`); the door and the
 * fight are the room.
 */
internal object PokemonLeagueBerthaRoom_Bertha : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_DEFEATED_BERTHA)) {
      ctx.say(PokemonLeagueBerthaRoom.BerthaPostBattle)
      return
    }
    ctx.say(PokemonLeagueBerthaRoom.BerthaIntro)
    val trainer =
        if (ctx.isFlagSet(SinnohFlags.FLAG_ARRESTED_CHARON_STARK_MOUNTAIN)) BERTHA_REMATCH
        else BERTHA
    if (ctx.trainerBattle(trainer) != BattleResult.VICTORY) return
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_BERTHA)
    ctx.removeNpc(EXIT_DOOR)
    ctx.say(PokemonLeagueBerthaRoom.BerthaDefeat)
  }
}

internal object PokemonLeagueBerthaRoom_OnFrame_EnterRoom : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveSelf(MovementStep.WALK_UP, MovementStep.WALK_UP)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_POKEMON_LEAGUE_BERTHA_ROOM_ENTRANCE_DOOR)
    ctx.showNpc(ENTRANCE_DOOR)
  }
}

/** Script ids on `MAP_HEADER_POKEMON_LEAGUE_BERTHA_ROOM`, keyed `region:bank:map:id`. */
internal val PokemonLeagueBerthaRoomScripts: Map<String, Script> =
    mapOf(
        "3:0:179:1" to PokemonLeagueBerthaRoom_Bertha,
        "3:0:179:2" to PokemonLeagueBerthaRoom_OnFrame_EnterRoom,
    )

/** `LOCALID_ENTRANCE_DOOR`, `LOCALID_EXIT_DOOR`. */
private const val ENTRANCE_DOOR = 1
private const val EXIT_DOOR = 2

/** `TRAINER_ELITE_FOUR_BERTHA` / `_REMATCH`. */
private const val BERTHA = 262
private const val BERTHA_REMATCH = 867
