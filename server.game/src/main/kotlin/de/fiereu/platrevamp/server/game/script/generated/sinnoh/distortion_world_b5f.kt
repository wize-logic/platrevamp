package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object DistortionWorldB5F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object DistortionWorldB5F_Dummy2 : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** Script ids on `MAP_HEADER_DISTORTION_WORLD_B5F`, keyed `region:bank:map:id`. */
internal val DistortionWorldB5fScripts: Map<String, Script> =
    mapOf(
        "3:2:67:1" to DistortionWorldB5F_OnTransition,
        "3:2:67:2" to DistortionWorldB5F_Dummy2,
    )
