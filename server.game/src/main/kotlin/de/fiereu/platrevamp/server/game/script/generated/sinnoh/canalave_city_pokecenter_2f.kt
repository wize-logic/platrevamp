package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `CanalaveCityPokecenter2F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object CanalaveCityPokecenter2F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CanalaveCityPokecenter2F_Dummy1")
}

/** Script ids on `MAP_HEADER_CANALAVE_CITY_POKECENTER_2F`, keyed `region:bank:map:id`. */
internal val CanalaveCityPokecenter2fScripts: Map<String, Script> =
    mapOf(
        "3:0:37:1" to CanalaveCityPokecenter2F_Dummy1,
    )
