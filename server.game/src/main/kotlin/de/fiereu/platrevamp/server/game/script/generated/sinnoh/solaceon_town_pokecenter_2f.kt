package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SolaceonTownPokecenter2F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object SolaceonTownPokecenter2F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SolaceonTownPokecenter2F_Dummy1")
}

/** Script ids on `MAP_HEADER_SOLACEON_TOWN_POKECENTER_2F`, keyed `region:bank:map:id`. */
internal val SolaceonTownPokecenter2fScripts: Map<String, Script> =
    mapOf(
        "3:1:180:1" to SolaceonTownPokecenter2F_Dummy1,
    )
