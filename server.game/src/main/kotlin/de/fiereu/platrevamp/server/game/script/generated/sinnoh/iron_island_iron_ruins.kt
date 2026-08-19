package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Empty_Dummy1`:
 * ```
 * End
 * ```
 */
internal object IronIslandIronRuins_Empty_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Empty_Dummy1")
}

/** Script ids on `MAP_HEADER_IRON_ISLAND_IRON_RUINS`, keyed `region:bank:map:id`. */
internal val IronIslandIronRuinsScripts: Map<String, Script> =
    mapOf(
        "3:2:75:1" to IronIslandIronRuins_Empty_Dummy1,
    )
