package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object MtCoronetB1f_Empty_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** Script ids on `MAP_HEADER_MT_CORONET_B1F`, keyed `region:bank:map:id`. */
internal val MtCoronetB1fScripts: Map<String, Script> =
    mapOf(
        "3:0:219:1" to MtCoronetB1f_Empty_Dummy1,
    )
