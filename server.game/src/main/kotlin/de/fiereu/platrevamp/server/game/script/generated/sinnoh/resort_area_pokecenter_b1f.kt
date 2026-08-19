package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `ResortAreaPokecenterB1F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object ResortAreaPokecenterB1F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ResortAreaPokecenterB1F_Dummy1")
}

/** Script ids on `MAP_HEADER_RESORT_AREA_POKECENTER_B1F`, keyed `region:bank:map:id`. */
internal val ResortAreaPokecenterB1fScripts: Map<String, Script> =
    mapOf(
        "3:1:234:1" to ResortAreaPokecenterB1F_Dummy1,
    )
