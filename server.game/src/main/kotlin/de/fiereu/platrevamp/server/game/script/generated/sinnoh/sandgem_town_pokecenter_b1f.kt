package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SandgemTownPokecenterB1F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object SandgemTownPokecenterB1F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SandgemTownPokecenterB1F_Dummy1")
}

/** Script ids on `MAP_HEADER_SANDGEM_TOWN_POKECENTER_B1F`, keyed `region:bank:map:id`. */
internal val SandgemTownPokecenterB1fScripts: Map<String, Script> =
    mapOf(
        "3:1:229:1" to SandgemTownPokecenterB1F_Dummy1,
    )
