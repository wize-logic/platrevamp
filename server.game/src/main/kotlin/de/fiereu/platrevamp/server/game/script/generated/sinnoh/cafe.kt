package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Cafe
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

internal object Cafe_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.setFlag(SinnohFlags.FLAG_FIRST_ARRIVAL_ROUTE_210_COFFEE_SHOP)
  }
}

internal object Cafe_Rancher : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Cafe.CustomersWantToBattle)
}

/**
 * The bottle counter is a list menu this server does not have. The same item at the same price
 * comes out of the same wallet through the mart window.
 */
internal object Cafe_Waitress : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.pokemart(Items.MOOMOO_MILK)
}

internal object Cafe_OldMan : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.isFlagSet(SinnohFlags.FLAG_USED_SECRETPOTION)) Cafe.RelievedPsyduckOfHeadaches
          else Cafe.SeenPsyduckHuddledOutside)
}

/** Script ids on `MAP_HEADER_CAFE`, keyed `region:bank:map:id`. */
internal val CafeScripts: Map<String, Script> =
    mapOf(
        "3:1:236:1" to Cafe_OnTransition,
        "3:1:236:2" to Cafe_Rancher,
        "3:1:236:3" to Cafe_Waitress,
        "3:1:236:4" to Cafe_OldMan,
    )
