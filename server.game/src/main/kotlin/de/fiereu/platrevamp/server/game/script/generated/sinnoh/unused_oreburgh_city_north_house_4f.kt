package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `OreburghCityNorthHouse4F_Collector`:
 * ```
 * End
 * ```
 */
internal object OreburghCityNorthHouse4F_Collector : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port OreburghCityNorthHouse4F_Collector")
}

/** Script ids on `MAP_HEADER_UNUSED_OREBURGH_CITY_NORTH_HOUSE_4F`, keyed `region:bank:map:id`. */
internal val UnusedOreburghCityNorthHouse4fScripts: Map<String, Script> =
    mapOf(
        "3:0:57:1" to OreburghCityNorthHouse4F_Collector,
    )
