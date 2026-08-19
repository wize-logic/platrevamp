package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `TurnbackCaveEntrance_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_TURNBACK_CAVE
 * Call TurnbackCaveEntrance_ResetVars
 * InitTurnbackCave VAR_TURNBACK_CAVE_PILLARS_SEEN, VAR_TURNBACK_CAVE_ROOMS_VISITED
 * End
 * ```
 */
internal object TurnbackCaveEntrance_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port TurnbackCaveEntrance_OnTransition")
}

/**
 * Not ported yet. Decomp `TurnbackCaveEntrance_Inscription`:
 * ```
 * GoToIfSet FLAG_CAUGHT_GIRATINA, TurnbackCaveEntrance_PastThreePillarsOfferUp
 * EventMessage TurnbackCaveEntrance_Text_PastThreePillars
 * End
 * ```
 */
internal object TurnbackCaveEntrance_Inscription : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port TurnbackCaveEntrance_Inscription")
}

/** Script ids on `MAP_HEADER_TURNBACK_CAVE_ENTRANCE`, keyed `region:bank:map:id`. */
internal val TurnbackCaveEntranceScripts: Map<String, Script> =
    mapOf(
        "3:1:12:1" to TurnbackCaveEntrance_OnTransition,
        "3:1:12:2" to TurnbackCaveEntrance_Inscription,
    )
