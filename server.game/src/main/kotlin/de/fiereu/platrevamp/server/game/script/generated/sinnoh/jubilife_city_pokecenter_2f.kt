package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `JubilifeCityPokecenter2F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object JubilifeCityPokecenter2F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeCityPokecenter2F_Dummy1")
}

/** Script ids on `MAP_HEADER_JUBILIFE_CITY_POKECENTER_2F`, keyed `region:bank:map:id`. */
internal val JubilifeCityPokecenter2fScripts: Map<String, Script> =
    mapOf(
        "3:0:7:1" to JubilifeCityPokecenter2F_Dummy1,
    )
