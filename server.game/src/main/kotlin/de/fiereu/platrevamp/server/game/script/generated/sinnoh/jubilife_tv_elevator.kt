package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `JubilifeTVElevator_Receptionist`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GetFloorsAbove VAR_ELEVATOR_FLOORS_ABOVE
 * SetVar VAR_0x8008, VAR_ELEVATOR_FLOORS_ABOVE
 * GoToIfEq VAR_0x8008, 0, JubilifeTVElevator_CurrentFloor4
 * GoToIfEq VAR_0x8008, 1, JubilifeTVElevator_CurrentFloor3
 * GoToIfEq VAR_0x8008, 2, JubilifeTVElevator_CurrentFloor2
 * GoToIfEq VAR_0x8008, 3, JubilifeTVElevator_CurrentFloor1
 * End
 * ```
 */
internal object JubilifeTVElevator_Receptionist : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeTVElevator_Receptionist")
}

/** Script ids on `MAP_HEADER_JUBILIFE_TV_ELEVATOR`, keyed `region:bank:map:id`. */
internal val JubilifeTvElevatorScripts: Map<String, Script> =
    mapOf(
        "3:0:18:1" to JubilifeTVElevator_Receptionist,
    )
