package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `BattleTowerElevator_OnTransition`:
 * ```
 * CallIfNe VAR_BATTLE_TOWER_ELEVATOR_LOAD_ACTION, 0, BattleTowerElevator_HidePoketch
 * CallBattleTowerFunction BT_FUNC_GET_CHALLENGE_MODE, 0, VAR_MAP_LOCAL_0x0A
 * Call BattleTowerElevator_SetSingleAttendantGraphics
 * CallIfEq VAR_MAP_LOCAL_0x0A, BATTLE_TOWER_MODE_MULTI, BattleTowerElevator_SetMultiAttendantGraphics
 * CallIfEq VAR_MAP_LOCAL_0x0A, BATTLE_TOWER_MODE_LINK_MULTI, BattleTowerElevator_SetMultiAttendantGraphics
 * CallIfEq VAR_MAP_LOCAL_0x0A, BATTLE_TOWER_MODE_SINGLE, BattleTowerElevator_SetSingleAttendantGraphics
 * CallIfEq VAR_MAP_LOCAL_0x0A, BATTLE_TOWER_MODE_DOUBLE, BattleTowerElevator_SetSingleAttendantGraphics
 * CallIfEq VAR_MAP_LOCAL_0x0A, BATTLE_TOWER_MODE_WIFI, BattleTowerElevator_SetWiFiPlazaAttendantGraphics
 * CallIfEq VAR_MAP_LOCAL_0x0A, BATTLE_TOWER_MODE_5, BattleTowerElevator_SetWiFiPlazaAttendantGraphics
 * CallIfEq VAR_MAP_LOCAL_0x0A, BATTLE_TOWER_MODE_6, BattleTowerElevator_SetWiFiPlazaAttendantGraphics
 * End
 * ```
 */
internal object BattleTowerElevator_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTowerElevator_OnTransition")
}

/**
 * Not ported yet. Decomp `BattleTowerElevator_OnFrame_EnterBattleRoom`:
 * ```
 * LockAll
 * SetVar VAR_MAP_LOCAL_0x00, ELEVATOR_DIR_UP
 * Call BattleTowerElevator_ElevatorAnimation
 * GoTo BattleTowerElevator_BattleRoomCheckWiFi
 * End
 * ```
 */
internal object BattleTowerElevator_OnFrame_EnterBattleRoom : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleTowerElevator_OnFrame_EnterBattleRoom")
}

/**
 * Not ported yet. Decomp `BattleTowerElevator_OnFrame_EnterMultiBattleRoom`:
 * ```
 * LockAll
 * SetVar VAR_MAP_LOCAL_0x00, ELEVATOR_DIR_UP
 * Call BattleTowerElevator_ElevatorAnimation
 * GoTo BattleTowerElevator_MultiBattleRoom
 * End
 * ```
 */
internal object BattleTowerElevator_OnFrame_EnterMultiBattleRoom : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleTowerElevator_OnFrame_EnterMultiBattleRoom")
}

/**
 * Not ported yet. Decomp `BattleTowerElevator_OnFrame_EnterBattleSalon`:
 * ```
 * LockAll
 * SetVar VAR_MAP_LOCAL_0x00, ELEVATOR_DIR_DOWN
 * Call BattleTowerElevator_ElevatorAnimation
 * GoTo BattleTowerElevator_BattleSalon
 * End
 * ```
 */
internal object BattleTowerElevator_OnFrame_EnterBattleSalon : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleTowerElevator_OnFrame_EnterBattleSalon")
}

/** Script ids on `MAP_HEADER_BATTLE_TOWER_ELEVATOR`, keyed `region:bank:map:id`. */
internal val BattleTowerElevatorScripts: Map<String, Script> =
    mapOf(
        "3:1:71:1" to BattleTowerElevator_OnTransition,
        "3:1:71:2" to BattleTowerElevator_OnFrame_EnterBattleRoom,
        "3:1:71:3" to BattleTowerElevator_OnFrame_EnterMultiBattleRoom,
        "3:1:71:4" to BattleTowerElevator_OnFrame_EnterBattleSalon,
    )
