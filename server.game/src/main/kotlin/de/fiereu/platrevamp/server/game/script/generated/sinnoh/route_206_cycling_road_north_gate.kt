package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route206CyclingRoadNorthGate
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route206CyclingRoadNorthGate_OnTransition`:
 * ```
 * CallIfSet FLAG_RECEIVED_ROUTE_206_CYCLING_ROAD_NORTH_GATE_EXP_SHARE, Route206CyclingRoadNorthGate_HideScientistM
 * End
 * ```
 */
internal object Route206CyclingRoadNorthGate_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port Route206CyclingRoadNorthGate_OnTransition")
}

internal object Route206CyclingRoadNorthGate_CashierM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(Route206CyclingRoadNorthGate.LearnHowToShiftGears)
}

/**
 * Not ported yet. Decomp `Route206CyclingRoadNorthGate_CoordEvent_OnlyBicycles`:
 * ```
 * LockAll
 * CheckPlayerOnBike VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, Route206CyclingRoadNorthGate_ForceBikingInGateCoordEvent
 * ApplyMovement LOCALID_CASHIER_M_WEST, Route206CyclingRoadNorthGate_Movement_CashierMExclamationMark
 * WaitMovement
 * Message Route206CyclingRoadNorthGate_Text_OnlyForBicycles
 * CloseMessage
 * ApplyMovement LOCALID_PLAYER, Route206CyclingRoadNorthGate_Movement_PlayerWalkNorth
 * WaitMovement
 * ReleaseAll
 * End
 * ```
 */
internal object Route206CyclingRoadNorthGate_CoordEvent_OnlyBicycles : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port Route206CyclingRoadNorthGate_CoordEvent_OnlyBicycles")
}

/**
 * Not ported yet. Decomp `Route206CyclingRoadNorthGate_CoordEvent_ClearFlagForceBikingInGate`:
 * ```
 * LockAll
 * ClearFlag FLAG_FORCE_BIKING_IN_GATE
 * SetVar VAR_MAP_LOCAL_0x02, 0
 * ReleaseAll
 * End
 * ```
 */
internal object Route206CyclingRoadNorthGate_CoordEvent_ClearFlagForceBikingInGate : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port Route206CyclingRoadNorthGate_CoordEvent_ClearFlagForceBikingInGate")
}

/**
 * Not ported yet. Decomp `Route206CyclingRoadNorthGate_ScientistM`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_ROUTE_206_CYCLING_ROAD_NORTH_GATE_EXP_SHARE, Route206CyclingRoadNorthGate_HoldingExpShareGetExpPoints
 * BufferPlayerName 0
 * BufferCounterpartName 1
 * GetPlayerGender VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, GENDER_MALE, Route206CyclingRoadNorthGate_MetHowManyPokemonMale
 * GoTo Route206CyclingRoadNorthGate_MetHowManyPokemonFemale
 * ```
 */
internal object Route206CyclingRoadNorthGate_ScientistM : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port Route206CyclingRoadNorthGate_ScientistM")
}

/**
 * Not ported yet. Decomp `Route206CyclingRoadNorthGate_OnFrame_TryForceBiking`:
 * ```
 * GetPlayerMapPos VAR_MAP_LOCAL_0x04, VAR_MAP_LOCAL_0x05
 * CallIfGe VAR_MAP_LOCAL_0x05, 12, Route206CyclingRoadNorthGate_ForceBikingInGateOnFrame
 * SetVar VAR_MAP_LOCAL_0x03, 1
 * End
 * ```
 */
internal object Route206CyclingRoadNorthGate_OnFrame_TryForceBiking : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port Route206CyclingRoadNorthGate_OnFrame_TryForceBiking")
}

/** Script ids on `MAP_HEADER_ROUTE_206_CYCLING_ROAD_NORTH_GATE`, keyed `region:bank:map:id`. */
internal val Route206CyclingRoadNorthGateScripts: Map<String, Script> =
    mapOf(
        "3:0:80:1" to Route206CyclingRoadNorthGate_OnTransition,
        "3:0:80:2" to Route206CyclingRoadNorthGate_CashierM,
        "3:0:80:3" to Route206CyclingRoadNorthGate_CoordEvent_OnlyBicycles,
        "3:0:80:4" to Route206CyclingRoadNorthGate_CoordEvent_ClearFlagForceBikingInGate,
        "3:0:80:5" to Route206CyclingRoadNorthGate_ScientistM,
        "3:0:80:6" to Route206CyclingRoadNorthGate_OnFrame_TryForceBiking,
    )
