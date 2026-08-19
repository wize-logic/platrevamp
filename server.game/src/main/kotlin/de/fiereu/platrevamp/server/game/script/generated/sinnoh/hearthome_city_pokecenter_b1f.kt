package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `HearthomeCityPokecenterB1F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object HearthomeCityPokecenterB1F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port HearthomeCityPokecenterB1F_Dummy1")
}

/** Script ids on `MAP_HEADER_HEARTHOME_CITY_POKECENTER_B1F`, keyed `region:bank:map:id`. */
internal val HearthomeCityPokecenterB1fScripts: Map<String, Script> =
    mapOf(
        "3:1:222:1" to HearthomeCityPokecenterB1F_Dummy1,
    )
