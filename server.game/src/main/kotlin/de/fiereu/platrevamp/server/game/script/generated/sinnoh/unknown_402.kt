package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Empty_Dummy1`:
 * ```
 * End
 * ```
 */
internal object Unknown402_Empty_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Empty_Dummy1")
}

/** Script ids on `MAP_HEADER_UNKNOWN_402`, keyed `region:bank:map:id`. */
internal val Unknown402Scripts: Map<String, Script> =
    mapOf(
        "3:1:146:1" to Unknown402_Empty_Dummy1,
    )
