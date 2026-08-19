package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `TurnbackCavePillar1Room3_OnTransition`:
 * ```
 * Call TurnbackCavePillar1Room3_IncrementRoomsVisited
 * InitTurnbackCave VAR_TURNBACK_CAVE_PILLARS_SEEN, VAR_TURNBACK_CAVE_ROOMS_VISITED
 * End
 * ```
 */
internal object TurnbackCavePillar1Room3_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port TurnbackCavePillar1Room3_OnTransition")
}

/** Script ids on `MAP_HEADER_TURNBACK_CAVE_PILLAR_1_ROOM_3`, keyed `region:bank:map:id`. */
internal val TurnbackCavePillar1Room3Scripts: Map<String, Script> =
    mapOf(
        "3:1:17:1" to TurnbackCavePillar1Room3_OnTransition,
    )
