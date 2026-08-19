package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `ResortAreaRibbonSyndicateElevator_Receptionist`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GetFloorsAbove VAR_ELEVATOR_FLOORS_ABOVE
 * SetVar VAR_0x8008, VAR_ELEVATOR_FLOORS_ABOVE
 * GoToIfEq VAR_0x8008, 0, ResortAreaRibbonSyndicateElevator_CurrentFloor2
 * GoToIfEq VAR_0x8008, 1, ResortAreaRibbonSyndicateElevator_CurrentFloor1
 * End
 * ```
 */
internal object ResortAreaRibbonSyndicateElevator_Receptionist : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port ResortAreaRibbonSyndicateElevator_Receptionist")
}

/** Script ids on `MAP_HEADER_RESORT_AREA_RIBBON_SYNDICATE_ELEVATOR`, keyed `region:bank:map:id`. */
internal val ResortAreaRibbonSyndicateElevatorScripts: Map<String, Script> =
    mapOf(
        "3:1:207:1" to ResortAreaRibbonSyndicateElevator_Receptionist,
    )
