package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.PokemonLeagueLucianRoom
import de.fiereu.platrevamp.server.game.battle.BattleResult
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

/**
 * Lucian. The journal entry is refused (`CreateJournalEvent` in `SCRIPTS.md`); the door and the
 * fight are the room.
 */
internal object PokemonLeagueLucianRoom_Lucian : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_DEFEATED_LUCIAN)) {
      ctx.say(PokemonLeagueLucianRoom.LucianPostBattle)
      return
    }
    ctx.say(PokemonLeagueLucianRoom.LucianIntro)
    val trainer =
        if (ctx.isFlagSet(SinnohFlags.FLAG_ARRESTED_CHARON_STARK_MOUNTAIN)) LUCIAN_REMATCH
        else LUCIAN
    if (ctx.trainerBattle(trainer) != BattleResult.VICTORY) return
    ctx.setFlag(SinnohFlags.FLAG_DEFEATED_LUCIAN)
    ctx.removeNpc(EXIT_DOOR)
    ctx.say(PokemonLeagueLucianRoom.LucianDefeat)
  }
}

internal object PokemonLeagueLucianRoom_OnFrame_EnterRoom : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveSelf(MovementStep.WALK_UP, MovementStep.WALK_UP)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_POKEMON_LEAGUE_LUCIAN_ROOM_ENTRANCE_DOOR)
    ctx.showNpc(ENTRANCE_DOOR)
  }
}

/** Script ids on `MAP_HEADER_POKEMON_LEAGUE_LUCIAN_ROOM`, keyed `region:bank:map:id`. */
internal val PokemonLeagueLucianRoomScripts: Map<String, Script> =
    mapOf(
        "3:0:183:1" to PokemonLeagueLucianRoom_Lucian,
        "3:0:183:2" to PokemonLeagueLucianRoom_OnFrame_EnterRoom,
    )

/** `LOCALID_ENTRANCE_DOOR`, `LOCALID_EXIT_DOOR`. */
private const val ENTRANCE_DOOR = 1
private const val EXIT_DOOR = 2

/** `TRAINER_ELITE_FOUR_LUCIAN` / `_REMATCH`. */
private const val LUCIAN = 264
private const val LUCIAN_REMATCH = 869
