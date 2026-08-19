package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Empty_Dummy1`:
 * ```
 * End
 * ```
 */
internal object UnusedEternaCityHouse_Empty_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Empty_Dummy1")
}

/** Script ids on `MAP_HEADER_UNUSED_ETERNA_CITY_HOUSE`, keyed `region:bank:map:id`. */
internal val UnusedEternaCityHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:85:1" to UnusedEternaCityHouse_Empty_Dummy1,
    )
