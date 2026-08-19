package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object SnowpointTempleB1f_Empty_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** Script ids on `MAP_HEADER_SNOWPOINT_TEMPLE_B1F`, keyed `region:bank:map:id`. */
internal val SnowpointTempleB1fScripts: Map<String, Script> =
    mapOf(
        "3:1:23:1" to SnowpointTempleB1f_Empty_Dummy1,
    )
