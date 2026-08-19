package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Empty_Dummy1`:
 * ```
 * End
 * ```
 */
internal object SpringPath_Empty_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Empty_Dummy1")
}

/** Script ids on `MAP_HEADER_SPRING_PATH`, keyed `region:bank:map:id`. */
internal val SpringPathScripts: Map<String, Script> =
    mapOf(
        "3:1:85:1" to SpringPath_Empty_Dummy1,
    )
