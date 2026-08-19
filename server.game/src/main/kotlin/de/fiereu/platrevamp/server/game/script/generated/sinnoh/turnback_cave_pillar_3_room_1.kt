package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `TurnbackCavePillar3Room1_OnTransition`:
 * ```
 * AddVar VAR_TURNBACK_CAVE_ROOMS_VISITED, 1
 * InitTurnbackCave VAR_TURNBACK_CAVE_PILLARS_SEEN, VAR_TURNBACK_CAVE_ROOMS_VISITED
 * End
 * ```
 */
internal object TurnbackCavePillar3Room1_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port TurnbackCavePillar3Room1_OnTransition")
}

/** Script ids on `MAP_HEADER_TURNBACK_CAVE_PILLAR_3_ROOM_1`, keyed `region:bank:map:id`. */
internal val TurnbackCavePillar3Room1Scripts: Map<String, Script> =
    mapOf(
        "3:2:15:1" to TurnbackCavePillar3Room1_OnTransition,
    )
