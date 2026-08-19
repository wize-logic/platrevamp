package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `VictoryRoad_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_VICTORY_ROAD
 * GoToIfUnset FLAG_GAME_COMPLETED, VictoryRoad_DontHideCollector
 * GetNationalDexEnabled VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, FALSE, VictoryRoad_DontHideCollector
 * SetFlag FLAG_HIDE_VICTORY_ROAD_1F_COLLECTOR
 * ```
 */
internal object VictoryRoad_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VictoryRoad_OnTransition")
}

/**
 * Not ported yet. Decomp `VictoryRoad_Collector`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_GAME_COMPLETED, VictoryRoad1F_YoullMeetManyPokemon
 * Message VictoryRoad1F_Text_AimForPokemonLeague
 * GoTo VictoryRoad1F_CollectorEnd
 * End
 * ```
 */
internal object VictoryRoad_Collector : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VictoryRoad_Collector")
}

/** Script ids on `MAP_HEADER_VICTORY_ROAD_1F`, keyed `region:bank:map:id`. */
internal val VictoryRoad1fScripts: Map<String, Script> =
    mapOf(
        "3:0:244:1" to VictoryRoad_OnTransition,
        "3:0:244:2" to VictoryRoad_Collector,
    )
