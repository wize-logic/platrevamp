package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `BattleTowerCorridorMulti_OnTransition`:
 * ```
 * End
 * ```
 */
internal object BattleTowerCorridorMulti_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTowerCorridorMulti_OnTransition")
}

/**
 * Not ported yet. Decomp `BattleTowerCorridorMulti_OnResume`:
 * ```
 * CallIfNe VAR_BATTLE_TOWER_CORRIDOR_LOAD_ACTION, 0, BattleTowerCorridorMulti_HidePlayer
 * End
 * ```
 */
internal object BattleTowerCorridorMulti_OnResume : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTowerCorridorMulti_OnResume")
}

/**
 * Not ported yet. Decomp `BattleTowerCorridorMulti_OnFrame_EnterBattleRoom`:
 * ```
 * LockAll
 * Call BattleTowerCorridorMulti_EnterCorridor
 * GetRandom VAR_RESULT, 4
 * SetVar VAR_0x8008, VAR_RESULT
 * GoToIfEq VAR_0x8008, 1, BattleTowerCorridor_EnterBattleRoom2
 * GoToIfEq VAR_0x8008, 2, BattleTowerCorridor_EnterBattleRoom3
 * GoToIfEq VAR_0x8008, 3, BattleTowerCorridor_EnterBattleRoom4
 * GoTo BattleTowerCorridor_EnterBattleRoom1
 * ```
 */
internal object BattleTowerCorridorMulti_OnFrame_EnterBattleRoom : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleTowerCorridorMulti_OnFrame_EnterBattleRoom")
}

/** Script ids on `MAP_HEADER_BATTLE_TOWER_CORRIDOR`, keyed `region:bank:map:id`. */
internal val BattleTowerCorridorScripts: Map<String, Script> =
    mapOf(
        "3:1:72:1" to BattleTowerCorridorMulti_OnTransition,
        "3:1:72:2" to BattleTowerCorridorMulti_OnResume,
        "3:1:72:3" to BattleTowerCorridorMulti_OnFrame_EnterBattleRoom,
    )
