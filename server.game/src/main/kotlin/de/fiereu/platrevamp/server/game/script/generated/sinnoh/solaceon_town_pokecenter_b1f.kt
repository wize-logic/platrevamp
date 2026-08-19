package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SolaceonTownPokecenterB1F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object SolaceonTownPokecenterB1F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SolaceonTownPokecenterB1F_Dummy1")
}

/** Script ids on `MAP_HEADER_SOLACEON_TOWN_POKECENTER_B1F`, keyed `region:bank:map:id`. */
internal val SolaceonTownPokecenterB1fScripts: Map<String, Script> =
    mapOf(
        "3:1:231:1" to SolaceonTownPokecenterB1F_Dummy1,
    )
