package de.fiereu.platrevamp.server.game.script.generated.kanto

import de.fiereu.platrevamp.dialog.generated.kanto.Route1
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.kanto.KantoFlags

internal object Route1_EventScript_MartClerk : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(KantoFlags.FLAG_GOT_POTION_ON_ROUTE_1)) {
      return ctx.say(Route1.ComeSeeUsIfYouNeedPokeBalls)
    }
    ctx.say(Route1.WorkAtPokeMartTakeSample)
    ctx.giveItem(Items.POTION)
    ctx.say(Route1.PutPotionAway)
    ctx.setFlag(KantoFlags.FLAG_GOT_POTION_ON_ROUTE_1)
  }
}

internal object Route1_EventScript_Boy : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route1.CanJumpFromLedges)
}

internal object Route1_EventScript_RouteSign : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route1.RouteSign)
}

internal val Route1Scripts: Map<String, Script> =
    mapOf(
        "Route1_EventScript_MartClerk" to Route1_EventScript_MartClerk,
        "Route1_EventScript_Boy" to Route1_EventScript_Boy,
        "Route1_EventScript_RouteSign" to Route1_EventScript_RouteSign,
    )
