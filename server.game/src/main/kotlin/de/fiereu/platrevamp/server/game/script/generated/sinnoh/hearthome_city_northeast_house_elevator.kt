package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `HearthomeCityNortheastHouseElevator_OnFrame_Init`:
 * ```
 * LockAll
 * ApplyMovement LOCALID_PLAYER, HearthomeCityNortheastHouseElevator_Movement_PlayerWalkIn
 * WaitMovement
 * GetFloorsAbove VAR_ELEVATOR_FLOORS_ABOVE
 * SetVar VAR_0x8008, VAR_ELEVATOR_FLOORS_ABOVE
 * GoToIfEq VAR_0x8008, 1, HearthomeCityNortheastHouseElevator_ElevatorUp
 * GoToIfEq VAR_0x8008, 0, HearthomeCityNortheastHouseElevator_ElevatorDown
 * End
 * ```
 */
internal object HearthomeCityNortheastHouseElevator_OnFrame_Init : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port HearthomeCityNortheastHouseElevator_OnFrame_Init")
}

/**
 * Script ids on `MAP_HEADER_HEARTHOME_CITY_NORTHEAST_HOUSE_ELEVATOR`, keyed `region:bank:map:id`.
 */
internal val HearthomeCityNortheastHouseElevatorScripts: Map<String, Script> =
    mapOf(
        "3:0:114:1" to HearthomeCityNortheastHouseElevator_OnFrame_Init,
    )
