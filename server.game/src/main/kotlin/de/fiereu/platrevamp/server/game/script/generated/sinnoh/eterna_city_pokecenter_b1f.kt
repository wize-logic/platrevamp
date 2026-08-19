package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `EternaCityPokecenterB1F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object EternaCityPokecenterB1F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port EternaCityPokecenterB1F_Dummy1")
}

/** Script ids on `MAP_HEADER_ETERNA_CITY_POKECENTER_B1F`, keyed `region:bank:map:id`. */
internal val EternaCityPokecenterB1fScripts: Map<String, Script> =
    mapOf(
        "3:1:221:1" to EternaCityPokecenterB1F_Dummy1,
    )
