package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Empty_Dummy1`:
 * ```
 * End
 * ```
 */
internal object PastoriaCityDpGreatMarsh_Empty_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Empty_Dummy1")
}

/** Script ids on `MAP_HEADER_PASTORIA_CITY_DP_GREAT_MARSH`, keyed `region:bank:map:id`. */
internal val PastoriaCityDpGreatMarshScripts: Map<String, Script> =
    mapOf(
        "3:0:223:1" to PastoriaCityDpGreatMarsh_Empty_Dummy1,
    )
