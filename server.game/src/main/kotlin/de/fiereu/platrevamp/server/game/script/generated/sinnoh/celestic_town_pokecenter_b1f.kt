package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `CelesticCityPokecenterB1F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object CelesticCityPokecenterB1F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CelesticCityPokecenterB1F_Dummy1")
}

/** Script ids on `MAP_HEADER_CELESTIC_TOWN_POKECENTER_B1F`, keyed `region:bank:map:id`. */
internal val CelesticTownPokecenterB1fScripts: Map<String, Script> =
    mapOf(
        "3:1:232:1" to CelesticCityPokecenterB1F_Dummy1,
    )
