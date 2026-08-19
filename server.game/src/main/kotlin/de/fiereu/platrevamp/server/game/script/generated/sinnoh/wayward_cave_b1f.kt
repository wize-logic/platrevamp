package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Empty_Dummy1`:
 * ```
 * End
 * ```
 */
internal object WaywardCaveB1f_Empty_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Empty_Dummy1")
}

/** Script ids on `MAP_HEADER_WAYWARD_CAVE_B1F`, keyed `region:bank:map:id`. */
internal val WaywardCaveB1fScripts: Map<String, Script> =
    mapOf(
        "3:1:29:1" to WaywardCaveB1f_Empty_Dummy1,
    )
