package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object SnowpointTempleB4f_Empty_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** Script ids on `MAP_HEADER_SNOWPOINT_TEMPLE_B4F`, keyed `region:bank:map:id`. */
internal val SnowpointTempleB4fScripts: Map<String, Script> =
    mapOf(
        "3:1:26:1" to SnowpointTempleB4f_Empty_Dummy1,
    )
