package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `VeilstoneStoreElevator_Receptionist`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GetFloorsAbove VAR_ELEVATOR_FLOORS_ABOVE
 * SetVar VAR_0x8008, VAR_ELEVATOR_FLOORS_ABOVE
 * GoToIfEq VAR_0x8008, 0, VeilstoneStoreElevator_CurrentFloor5
 * GoToIfEq VAR_0x8008, 1, VeilstoneStoreElevator_CurrentFloor4
 * GoToIfEq VAR_0x8008, 2, VeilstoneStoreElevator_CurrentFloor3
 * GoToIfEq VAR_0x8008, 3, VeilstoneStoreElevator_CurrentFloor2
 * GoToIfEq VAR_0x8008, 4, VeilstoneStoreElevator_CurrentFloor1
 * GoToIfEq VAR_0x8008, 5, VeilstoneStoreElevator_CurrentFloorB1
 * End
 * ```
 */
internal object VeilstoneStoreElevator_Receptionist : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneStoreElevator_Receptionist")
}

/** Script ids on `MAP_HEADER_VEILSTONE_STORE_ELEVATOR`, keyed `region:bank:map:id`. */
internal val VeilstoneStoreElevatorScripts: Map<String, Script> =
    mapOf(
        "3:0:142:1" to VeilstoneStoreElevator_Receptionist,
    )
