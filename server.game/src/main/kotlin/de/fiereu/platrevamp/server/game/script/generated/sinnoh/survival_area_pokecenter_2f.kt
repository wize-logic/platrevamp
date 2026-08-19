package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SurvivalAreaPokecenter2F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object SurvivalAreaPokecenter2F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SurvivalAreaPokecenter2F_Dummy1")
}

/** Script ids on `MAP_HEADER_SURVIVAL_AREA_POKECENTER_2F`, keyed `region:bank:map:id`. */
internal val SurvivalAreaPokecenter2fScripts: Map<String, Script> =
    mapOf(
        "3:1:197:1" to SurvivalAreaPokecenter2F_Dummy1,
    )
