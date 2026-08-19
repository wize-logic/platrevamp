package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route205North
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object Route205North_Fisherman : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route205North.FishCasually)
}

internal object Route205North_ArrowSignpostEternaForest : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route205North.SignEternaForest)
}

internal object Route205North_ArrowSignpostEternaCity : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route205North.SignEternaCity)
}

/** Script ids on `MAP_HEADER_ROUTE_205_NORTH`, keyed `region:bank:map:id`. */
internal val Route205NorthScripts: Map<String, Script> =
    mapOf(
        "3:1:93:1" to Route205North_Fisherman,
        "3:1:93:2" to Route205North_ArrowSignpostEternaForest,
        "3:1:93:3" to Route205North_ArrowSignpostEternaCity,
    )
