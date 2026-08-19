package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route204South
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object Route204South_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route204South.BouldersBlockingInsideCavern)
}

internal object Route204South_ArrowSignpostJubilifeCity : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route204South.SignJubilifeCity)
}

internal object Route204South_SignboardRavagedPath : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route204South.SignRavagedPath)
}

/** Script ids on `MAP_HEADER_ROUTE_204_SOUTH`, keyed `region:bank:map:id`. */
internal val Route204SouthScripts: Map<String, Script> =
    mapOf(
        "3:1:89:1" to Route204South_Youngster,
        "3:1:89:2" to Route204South_ArrowSignpostJubilifeCity,
        "3:1:89:3" to Route204South_SignboardRavagedPath,
    )
