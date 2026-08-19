package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route210North
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object Route210North_BlackBelt : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route210North.HowDoesDefogWork)
}

internal object Route210North_ArrowSignpostCelesticTown : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route210North.SignCelesticTown)
}

internal object Route210North_SignboardGrandmaWilmasHouse : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route210North.SignGrandmaWilmasHouse)
}

/** Script ids on `MAP_HEADER_ROUTE_210_NORTH`, keyed `region:bank:map:id`. */
internal val Route210NorthScripts: Map<String, Script> =
    mapOf(
        "3:1:107:1" to Route210North_BlackBelt,
        "3:1:107:2" to Route210North_ArrowSignpostCelesticTown,
        "3:1:107:3" to Route210North_SignboardGrandmaWilmasHouse,
    )
