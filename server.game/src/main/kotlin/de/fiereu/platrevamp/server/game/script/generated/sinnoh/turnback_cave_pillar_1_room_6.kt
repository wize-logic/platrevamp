package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `TurnbackCavePillar1Room6_OnTransition`:
 * ```
 * AddVar VAR_TURNBACK_CAVE_ROOMS_VISITED, 1
 * InitTurnbackCave VAR_TURNBACK_CAVE_PILLARS_SEEN, VAR_TURNBACK_CAVE_ROOMS_VISITED
 * End
 * ```
 */
internal object TurnbackCavePillar1Room6_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port TurnbackCavePillar1Room6_OnTransition")
}

/** Script ids on `MAP_HEADER_TURNBACK_CAVE_PILLAR_1_ROOM_6`, keyed `region:bank:map:id`. */
internal val TurnbackCavePillar1Room6Scripts: Map<String, Script> =
    mapOf(
        "3:2:8:1" to TurnbackCavePillar1Room6_OnTransition,
    )
