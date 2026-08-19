package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `FloaromaPokecenterB1F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object FloaromaPokecenterB1F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FloaromaPokecenterB1F_Dummy1")
}

/** Script ids on `MAP_HEADER_FLOAROMA_TOWN_POKECENTER_B1F`, keyed `region:bank:map:id`. */
internal val FloaromaTownPokecenterB1fScripts: Map<String, Script> =
    mapOf(
        "3:1:230:1" to FloaromaPokecenterB1F_Dummy1,
    )
