package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SunyshoreCityUnknownHouse2_Dummy1`:
 * ```
 * End
 * ```
 */
internal object SunyshoreCityUnknownHouse2_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreCityUnknownHouse2_Dummy1")
}

/** Script ids on `MAP_HEADER_UNUSED_SUNYSHORE_CITY_HOUSE_2`, keyed `region:bank:map:id`. */
internal val UnusedSunyshoreCityHouse2Scripts: Map<String, Script> =
    mapOf(
        "3:0:162:1" to SunyshoreCityUnknownHouse2_Dummy1,
    )
