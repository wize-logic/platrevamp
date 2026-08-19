package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route206CyclingRoadSouthGate
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route206CyclingRoadSouthGate_OnTransition`:
 * ```
 * End
 * ```
 */
internal object Route206CyclingRoadSouthGate_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port Route206CyclingRoadSouthGate_OnTransition")
}

internal object Route206CyclingRoadSouthGate_CashierM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(Route206CyclingRoadSouthGate.LearnHowToShiftGears)
}

/**
 * Not ported yet. Decomp `Route206CyclingRoadSouthGate_CoordEvent_OnlyCyclists`:
 * ```
 * LockAll
 * CheckPlayerOnBike VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, Route206CyclingRoadSouthGate_ForceBikingInGateCoordEvent
 * ApplyMovement LOCALID_CASHIER_M_WEST, Route206CyclingRoadSouthGate_Movement_CashierMExclamationMark
 * WaitMovement
 * Message Route206CyclingRoadSouthGate_Text_OpenOnlyToCyclists
 * CloseMessage
 * ApplyMovement LOCALID_PLAYER, Route206CyclingRoadSouthGate_Movement_PlayerWalkSouth
 * WaitMovement
 * ReleaseAll
 * End
 * ```
 */
internal object Route206CyclingRoadSouthGate_CoordEvent_OnlyCyclists : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port Route206CyclingRoadSouthGate_CoordEvent_OnlyCyclists")
}

/**
 * Not ported yet. Decomp `Route206CyclingRoadSouthGate_CoordEvent_ClearFlagForceBikingInGate`:
 * ```
 * LockAll
 * ClearFlag FLAG_FORCE_BIKING_IN_GATE
 * SetVar VAR_MAP_LOCAL_0x02, 0
 * ReleaseAll
 * End
 * ```
 */
internal object Route206CyclingRoadSouthGate_CoordEvent_ClearFlagForceBikingInGate : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port Route206CyclingRoadSouthGate_CoordEvent_ClearFlagForceBikingInGate")
}

/**
 * Not ported yet. Decomp `Route206CyclingRoadSouthGate_BattleGirl`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_ROUTE_206_CYCLING_ROAD_SOUTH_GATE_ACCESSORY_FLAG, Route206CyclingRoadSouthGate_GoThroughMtCoronet
 * SetVar VAR_0x8004, ACCESSORY_FLAG
 * BufferAccessoryName 0, VAR_0x8004
 * Message Route206CyclingRoadSouthGate_Text_HaveAFlag
 * SetVar VAR_0x8005, 1
 * Common_GiveAccessoryWaitForConfirm
 * SetFlag FLAG_RECEIVED_ROUTE_206_CYCLING_ROAD_SOUTH_GATE_ACCESSORY_FLAG
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object Route206CyclingRoadSouthGate_BattleGirl : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port Route206CyclingRoadSouthGate_BattleGirl")
}

/**
 * Not ported yet. Decomp `Route206CyclingRoadSouthGate_OnFrame_TryForceBiking`:
 * ```
 * GetPlayerMapPos VAR_MAP_LOCAL_0x04, VAR_MAP_LOCAL_0x05
 * CallIfLe VAR_MAP_LOCAL_0x05, 3, Route206CyclingRoadSouthGate_ForceBikingInGateOnFrame
 * SetVar VAR_MAP_LOCAL_0x03, 1
 * End
 * ```
 */
internal object Route206CyclingRoadSouthGate_OnFrame_TryForceBiking : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port Route206CyclingRoadSouthGate_OnFrame_TryForceBiking")
}

/** Script ids on `MAP_HEADER_ROUTE_206_CYCLING_ROAD_SOUTH_GATE`, keyed `region:bank:map:id`. */
internal val Route206CyclingRoadSouthGateScripts: Map<String, Script> =
    mapOf(
        "3:1:95:1" to Route206CyclingRoadSouthGate_OnTransition,
        "3:1:95:2" to Route206CyclingRoadSouthGate_CashierM,
        "3:1:95:3" to Route206CyclingRoadSouthGate_CoordEvent_OnlyCyclists,
        "3:1:95:4" to Route206CyclingRoadSouthGate_CoordEvent_ClearFlagForceBikingInGate,
        "3:1:95:5" to Route206CyclingRoadSouthGate_BattleGirl,
        "3:1:95:6" to Route206CyclingRoadSouthGate_OnFrame_TryForceBiking,
    )
