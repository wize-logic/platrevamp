package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `HearthomeCitySoutheastHouseElevator_OnFrame_Init`:
 * ```
 * LockAll
 * ApplyMovement LOCALID_PLAYER, HearthomeCitySoutheastHouseElevator_Movement_PlayerWalkIn
 * WaitMovement
 * GetFloorsAbove VAR_ELEVATOR_FLOORS_ABOVE
 * SetVar VAR_0x8008, VAR_ELEVATOR_FLOORS_ABOVE
 * GoToIfEq VAR_0x8008, 1, HearthomeCitySoutheastHouseElevator_ElevatorUp
 * GoToIfEq VAR_0x8008, 0, HearthomeCitySoutheastHouseElevator_ElevatorDown
 * End
 * ```
 */
internal object HearthomeCitySoutheastHouseElevator_OnFrame_Init : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port HearthomeCitySoutheastHouseElevator_OnFrame_Init")
}

/**
 * Script ids on `MAP_HEADER_HEARTHOME_CITY_SOUTHEAST_HOUSE_ELEVATOR`, keyed `region:bank:map:id`.
 */
internal val HearthomeCitySoutheastHouseElevatorScripts: Map<String, Script> =
    mapOf(
        "3:0:105:1" to HearthomeCitySoutheastHouseElevator_OnFrame_Init,
    )
