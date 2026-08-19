package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object DistortionWorldB4F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object DistortionWorldB4F_Dummy2 : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** Script ids on `MAP_HEADER_DISTORTION_WORLD_B4F`, keyed `region:bank:map:id`. */
internal val DistortionWorldB4fScripts: Map<String, Script> =
    mapOf(
        "3:2:65:1" to DistortionWorldB4F_OnTransition,
        "3:2:65:2" to DistortionWorldB4F_Dummy2,
    )
