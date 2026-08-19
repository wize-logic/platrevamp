package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `PastoriaCityPokecenterB1F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object PastoriaCityPokecenterB1F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PastoriaCityPokecenterB1F_Dummy1")
}

/** Script ids on `MAP_HEADER_PASTORIA_CITY_POKECENTER_B1F`, keyed `region:bank:map:id`. */
internal val PastoriaCityPokecenterB1fScripts: Map<String, Script> =
    mapOf(
        "3:1:223:1" to PastoriaCityPokecenterB1F_Dummy1,
    )
