package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `VistaLighthouseElevator_OnFrame_Init`:
 * ```
 * LockAll
 * ApplyMovement LOCALID_PLAYER, VistaLighthouseElevator_Movement_PlayerWalkIn
 * WaitMovement
 * GetFloorsAbove VAR_ELEVATOR_FLOORS_ABOVE
 * SetVar VAR_0x8008, VAR_ELEVATOR_FLOORS_ABOVE
 * GoToIfEq VAR_0x8008, 1, VistaLighthouseElevator_ElevatorUp
 * GoToIfEq VAR_0x8008, 0, VistaLighthouseElevator_ElevatorDown
 * End
 * ```
 */
internal object VistaLighthouseElevator_OnFrame_Init : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VistaLighthouseElevator_OnFrame_Init")
}

/** Script ids on `MAP_HEADER_VISTA_LIGHTHOUSE_ELEVATOR`, keyed `region:bank:map:id`. */
internal val VistaLighthouseElevatorScripts: Map<String, Script> =
    mapOf(
        "3:2:4:1" to VistaLighthouseElevator_OnFrame_Init,
    )
