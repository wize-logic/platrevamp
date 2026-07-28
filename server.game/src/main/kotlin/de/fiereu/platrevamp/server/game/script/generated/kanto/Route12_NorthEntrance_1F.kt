package de.fiereu.platrevamp.server.game.script.generated.kanto

import de.fiereu.platrevamp.dialog.generated.kanto.Route12_NorthEntrance_1F
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object Route12_NorthEntrance_1F_EventScript_Guard : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(Route12_NorthEntrance_1F.LookoutSpotUpstairs)
}

internal val Route12_NorthEntrance_1FScripts: Map<String, Script> =
    mapOf(
        "Route12_NorthEntrance_1F_EventScript_Guard" to Route12_NorthEntrance_1F_EventScript_Guard,
    )
