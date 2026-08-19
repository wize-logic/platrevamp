package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `FloaromaPokecenter2F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object FloaromaPokecenter2F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FloaromaPokecenter2F_Dummy1")
}

/** Script ids on `MAP_HEADER_FLOAROMA_TOWN_POKECENTER_2F`, keyed `region:bank:map:id`. */
internal val FloaromaTownPokecenter2fScripts: Map<String, Script> =
    mapOf(
        "3:1:173:1" to FloaromaPokecenter2F_Dummy1,
    )
