package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `HearthomeCityPokecenter2F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object HearthomeCityPokecenter2F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port HearthomeCityPokecenter2F_Dummy1")
}

/** Script ids on `MAP_HEADER_HEARTHOME_CITY_POKECENTER_2F`, keyed `region:bank:map:id`. */
internal val HearthomeCityPokecenter2fScripts: Map<String, Script> =
    mapOf(
        "3:0:102:1" to HearthomeCityPokecenter2F_Dummy1,
    )
