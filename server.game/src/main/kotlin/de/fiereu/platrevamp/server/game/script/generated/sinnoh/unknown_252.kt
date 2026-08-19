package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Empty_Dummy1`:
 * ```
 * End
 * ```
 */
internal object Unknown252_Empty_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Empty_Dummy1")
}

/** Script ids on `MAP_HEADER_UNKNOWN_252`, keyed `region:bank:map:id`. */
internal val Unknown252Scripts: Map<String, Script> =
    mapOf(
        "3:0:252:1" to Unknown252_Empty_Dummy1,
    )
