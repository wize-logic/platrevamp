package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `JubilifeCityPokecenterB1F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object JubilifeCityPokecenterB1F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeCityPokecenterB1F_Dummy1")
}

/** Script ids on `MAP_HEADER_JUBILIFE_CITY_POKECENTER_B1F`, keyed `region:bank:map:id`. */
internal val JubilifeCityPokecenterB1fScripts: Map<String, Script> =
    mapOf(
        "3:1:218:1" to JubilifeCityPokecenterB1F_Dummy1,
    )
