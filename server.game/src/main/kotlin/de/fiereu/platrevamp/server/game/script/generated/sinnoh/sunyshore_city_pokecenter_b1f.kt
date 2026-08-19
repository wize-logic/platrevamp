package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SunyshoreCityPokecenterB1F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object SunyshoreCityPokecenterB1F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreCityPokecenterB1F_Dummy1")
}

/** Script ids on `MAP_HEADER_SUNYSHORE_CITY_POKECENTER_B1F`, keyed `region:bank:map:id`. */
internal val SunyshoreCityPokecenterB1fScripts: Map<String, Script> =
    mapOf(
        "3:1:225:1" to SunyshoreCityPokecenterB1F_Dummy1,
    )
