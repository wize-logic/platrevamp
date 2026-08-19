package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `CelesticCityPokecenter2F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object CelesticCityPokecenter2F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CelesticCityPokecenter2F_Dummy1")
}

/** Script ids on `MAP_HEADER_CELESTIC_TOWN_POKECENTER_2F`, keyed `region:bank:map:id`. */
internal val CelesticTownPokecenter2fScripts: Map<String, Script> =
    mapOf(
        "3:1:188:1" to CelesticCityPokecenter2F_Dummy1,
    )
