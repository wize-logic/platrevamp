package de.fiereu.platrevamp.server.game.script.generated.hoenn

import de.fiereu.platrevamp.dialog.generated.hoenn.Route110_SeasideCyclingRoadNorthEntrance
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object Route110_SeasideCyclingRoadNorthEntrance_EventScript_Clerk : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(Route110_SeasideCyclingRoadNorthEntrance.GoAllOutOnCyclingRoad)
}

internal val Route110_SeasideCyclingRoadNorthEntranceScripts: Map<String, Script> =
    mapOf(
        "Route110_SeasideCyclingRoadNorthEntrance_EventScript_Clerk" to
            Route110_SeasideCyclingRoadNorthEntrance_EventScript_Clerk,
    )
