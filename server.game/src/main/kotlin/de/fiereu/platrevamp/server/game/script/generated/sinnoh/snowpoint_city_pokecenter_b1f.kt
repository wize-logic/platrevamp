package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object SnowpointCityPokecenterB1F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** Script ids on `MAP_HEADER_SNOWPOINT_CITY_POKECENTER_B1F`, keyed `region:bank:map:id`. */
internal val SnowpointCityPokecenterB1fScripts: Map<String, Script> =
    mapOf(
        "3:1:226:1" to SnowpointCityPokecenterB1F_Dummy1,
    )
