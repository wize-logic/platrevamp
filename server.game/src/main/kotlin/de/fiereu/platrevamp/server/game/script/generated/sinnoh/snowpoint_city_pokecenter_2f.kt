package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object SnowpointCityPokecenter2F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** Script ids on `MAP_HEADER_SNOWPOINT_CITY_POKECENTER_2F`, keyed `region:bank:map:id`. */
internal val SnowpointCityPokecenter2fScripts: Map<String, Script> =
    mapOf(
        "3:0:169:1" to SnowpointCityPokecenter2F_Dummy1,
    )
