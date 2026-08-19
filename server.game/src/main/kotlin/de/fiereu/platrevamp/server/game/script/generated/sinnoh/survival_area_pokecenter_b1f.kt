package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SurvivalAreaPokecenterB1F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object SurvivalAreaPokecenterB1F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SurvivalAreaPokecenterB1F_Dummy1")
}

/** Script ids on `MAP_HEADER_SURVIVAL_AREA_POKECENTER_B1F`, keyed `region:bank:map:id`. */
internal val SurvivalAreaPokecenterB1fScripts: Map<String, Script> =
    mapOf(
        "3:1:233:1" to SurvivalAreaPokecenterB1F_Dummy1,
    )
