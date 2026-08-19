package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `ResortAreaPokecenter2F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object ResortAreaPokecenter2F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ResortAreaPokecenter2F_Dummy1")
}

/** Script ids on `MAP_HEADER_RESORT_AREA_POKECENTER_2F`, keyed `region:bank:map:id`. */
internal val ResortAreaPokecenter2fScripts: Map<String, Script> =
    mapOf(
        "3:1:204:1" to ResortAreaPokecenter2F_Dummy1,
    )
