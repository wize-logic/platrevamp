package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SunyshoreCityPokecenter2F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object SunyshoreCityPokecenter2F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreCityPokecenter2F_Dummy1")
}

/** Script ids on `MAP_HEADER_SUNYSHORE_CITY_POKECENTER_2F`, keyed `region:bank:map:id`. */
internal val SunyshoreCityPokecenter2fScripts: Map<String, Script> =
    mapOf(
        "3:0:152:1" to SunyshoreCityPokecenter2F_Dummy1,
    )
