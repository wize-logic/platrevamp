package de.fiereu.platrevamp.server.game.script.generated.kanto

import de.fiereu.platrevamp.dialog.generated.kanto.FiveIsland_House1
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object FiveIsland_House1_EventScript_Woman : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(FiveIsland_House1.HusbandWentOffFishing)
}

internal val FiveIsland_House1Scripts: Map<String, Script> =
    mapOf(
        "FiveIsland_House1_EventScript_Woman" to FiveIsland_House1_EventScript_Woman,
    )
