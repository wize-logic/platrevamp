package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route208
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

internal object Route208_ArrowSignpostMtCoronet : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route208.SignMtCoronet)
}

internal object Route208_ArrowSignpostHearthomeCity : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route208.SignHearthomeCity)
}

internal object Route208_SignboardBerryMastersHouse : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route208.SignBerryMastersHouse)
}

internal object Route208_TrainerTipsSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route208.TrainerTipsWatchBerrySoilColor)
}

/** The Odd Keystone, which is what the Solaceon Ruins tower wants. */
internal object Route208_BlackBelt : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_ROUTE_208_ODD_KEYSTONE)) {
      ctx.say(Route208.GoToRoute209)
      return
    }
    ctx.say(Route208.JustTakeIt)
    if (!ctx.giveItem(Items.ODD_KEYSTONE)) return
    ctx.setFlag(SinnohFlags.FLAG_RECEIVED_ROUTE_208_ODD_KEYSTONE)
  }
}

/** Script ids on `MAP_HEADER_ROUTE_208`, keyed `region:bank:map:id`. */
internal val Route208Scripts: Map<String, Script> =
    mapOf(
        "3:1:98:1" to Route208_ArrowSignpostMtCoronet,
        "3:1:98:2" to Route208_ArrowSignpostHearthomeCity,
        "3:1:98:3" to Route208_SignboardBerryMastersHouse,
        "3:1:98:4" to Route208_BlackBelt,
        "3:1:98:5" to Route208_TrainerTipsSignpost,
    )
