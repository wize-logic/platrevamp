package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `TurnbackCavePillar3Room2_OnTransition`:
 * ```
 * AddVar VAR_TURNBACK_CAVE_ROOMS_VISITED, 1
 * InitTurnbackCave VAR_TURNBACK_CAVE_PILLARS_SEEN, VAR_TURNBACK_CAVE_ROOMS_VISITED
 * End
 * ```
 */
internal object TurnbackCavePillar3Room2_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port TurnbackCavePillar3Room2_OnTransition")
}

/** Script ids on `MAP_HEADER_TURNBACK_CAVE_PILLAR_3_ROOM_2`, keyed `region:bank:map:id`. */
internal val TurnbackCavePillar3Room2Scripts: Map<String, Script> =
    mapOf(
        "3:2:16:1" to TurnbackCavePillar3Room2_OnTransition,
    )
