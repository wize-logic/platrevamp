package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route216
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object Route216_CantRideBike_Unused : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route216.CantRideBikeOnSnow)
}

internal object Route216_ArrowSignpostMtCoronet : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route216.SignMtCoronet)
}

internal object Route216_SignboardSnowboundLodge : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route216.SignSnowboundLodge)
}

/** Script ids on `MAP_HEADER_ROUTE_216`, keyed `region:bank:map:id`. */
internal val Route216Scripts: Map<String, Script> =
    mapOf(
        "3:1:127:1" to Route216_CantRideBike_Unused,
        "3:1:127:2" to Route216_ArrowSignpostMtCoronet,
        "3:1:127:3" to Route216_SignboardSnowboundLodge,
    )
