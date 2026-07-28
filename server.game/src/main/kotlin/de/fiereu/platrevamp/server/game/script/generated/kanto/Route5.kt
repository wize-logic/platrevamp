package de.fiereu.platrevamp.server.game.script.generated.kanto

import de.fiereu.platrevamp.dialog.generated.kanto.Route5
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object Route5_EventScript_UndergroundPathSign : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route5.UndergroundPathSign)
}

internal val Route5Scripts: Map<String, Script> =
    mapOf(
        "Route5_EventScript_UndergroundPathSign" to Route5_EventScript_UndergroundPathSign,
    )
