package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `CanalaveCityPokecenterB1F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object CanalaveCityPokecenterB1F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CanalaveCityPokecenterB1F_Dummy1")
}

/** Script ids on `MAP_HEADER_CANALAVE_CITY_POKECENTER_B1F`, keyed `region:bank:map:id`. */
internal val CanalaveCityPokecenterB1fScripts: Map<String, Script> =
    mapOf(
        "3:1:219:1" to CanalaveCityPokecenterB1F_Dummy1,
    )
