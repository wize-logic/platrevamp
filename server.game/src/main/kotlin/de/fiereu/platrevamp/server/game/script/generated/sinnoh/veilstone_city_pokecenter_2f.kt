package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `VeilstoneCityPokecenter2F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object VeilstoneCityPokecenter2F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VeilstoneCityPokecenter2F_Dummy1")
}

/** Script ids on `MAP_HEADER_VEILSTONE_CITY_POKECENTER_2F`, keyed `region:bank:map:id`. */
internal val VeilstoneCityPokecenter2fScripts: Map<String, Script> =
    mapOf(
        "3:0:135:1" to VeilstoneCityPokecenter2F_Dummy1,
    )
