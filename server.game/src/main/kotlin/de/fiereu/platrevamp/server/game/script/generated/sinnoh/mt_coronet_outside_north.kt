package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object MtCoronetOutsideNorth_Empty_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** Script ids on `MAP_HEADER_MT_CORONET_OUTSIDE_NORTH`, keyed `region:bank:map:id`. */
internal val MtCoronetOutsideNorthScripts: Map<String, Script> =
    mapOf(
        "3:0:210:1" to MtCoronetOutsideNorth_Empty_Dummy1,
    )
