package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `IronIsland1F_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_IRON_ISLAND_INTERIOR
 * End
 * ```
 */
internal object IronIsland1F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IronIsland1F_OnTransition")
}

/** Script ids on `MAP_HEADER_IRON_ISLAND_1F`, keyed `region:bank:map:id`. */
internal val IronIsland1fScripts: Map<String, Script> =
    mapOf(
        "3:1:33:1" to IronIsland1F_OnTransition,
    )
