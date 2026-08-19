package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route215
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

internal object Route215_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route215.Dummy0)
}

internal object Route215_BlackBelt : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_ROUTE_215_TM66)) {
      ctx.say(Route215.YupItsPayback)
      if (!ctx.giveItem(Items.TM66)) return
      ctx.setFlag(SinnohFlags.FLAG_RECEIVED_ROUTE_215_TM66)
    }
    ctx.say(Route215.PaybackIsHarsh)
  }
}

internal object Route215_ArrowSignpostWest : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route215.SignCelesticTownSolaceonTown)
}

internal object Route215_ArrowSignpostVeilstoneCity : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route215.SignVeilstoneCity)
}

internal object Route215_JoggerScott : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route215.DontOverdoIt)
}

internal object Route215_JoggerCraig : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route215.ImOnlyHuman)
}

/**
 * Which pair of joggers is out is the time of day, and the clock has no primitive. The arm a player
 * who has none of it would take is the rest of the day: the pair that will not battle.
 */
internal object Route215_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_ROUTE_215_JOGGER_SCOTT_NO_BATTLE)
    ctx.clearFlag(SinnohFlags.FLAG_HIDE_ROUTE_215_JOGGER_CRAIG_NO_BATTLE)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_ROUTE_215_JOGGER_SCOTT)
    ctx.setFlag(SinnohFlags.FLAG_HIDE_ROUTE_215_JOGGER_CRAIG)
  }
}

internal object Route215_TrainerTipsSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route215.TrainerTipsPhysicalSpecial)
}

/** Script ids on `MAP_HEADER_ROUTE_215`, keyed `region:bank:map:id`. */
internal val Route215Scripts: Map<String, Script> =
    mapOf(
        "3:1:126:1" to Route215_Dummy1,
        "3:1:126:2" to Route215_BlackBelt,
        "3:1:126:3" to Route215_ArrowSignpostWest,
        "3:1:126:4" to Route215_ArrowSignpostVeilstoneCity,
        "3:1:126:5" to Route215_JoggerScott,
        "3:1:126:6" to Route215_JoggerCraig,
        "3:1:126:7" to Route215_OnTransition,
        "3:1:126:8" to Route215_TrainerTipsSignpost,
    )
