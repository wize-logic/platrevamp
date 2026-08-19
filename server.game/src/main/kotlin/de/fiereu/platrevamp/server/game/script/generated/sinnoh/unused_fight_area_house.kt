package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Empty_Dummy1`:
 * ```
 * End
 * ```
 */
internal object UnusedFightAreaHouse_Empty_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Empty_Dummy1")
}

/** Script ids on `MAP_HEADER_UNUSED_FIGHT_AREA_HOUSE`, keyed `region:bank:map:id`. */
internal val UnusedFightAreaHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:196:1" to UnusedFightAreaHouse_Empty_Dummy1,
    )
