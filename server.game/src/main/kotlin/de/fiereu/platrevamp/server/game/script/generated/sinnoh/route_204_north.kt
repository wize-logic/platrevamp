package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route204North
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

internal object Route204North_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route204North.RaisingDifferentPokemon)
}

/** She hands over TM78 once, and says the same thing about it every time after. */
internal object Route204North_AceTrainerF : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_ROUTE_204_NORTH_TM78)) {
      ctx.say(Route204North.HaveThisTM)
      if (!ctx.giveItem(Items.TM78)) return
      ctx.setFlag(SinnohFlags.FLAG_RECEIVED_ROUTE_204_NORTH_TM78)
    }
    ctx.say(Route204North.CaptivateOppositeGender)
  }
}

internal object Route204North_ArrowSignpostFloaromaTown : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route204North.SignFloaromaTown)
}

/** Script ids on `MAP_HEADER_ROUTE_204_NORTH`, keyed `region:bank:map:id`. */
internal val Route204NorthScripts: Map<String, Script> =
    mapOf(
        "3:1:90:1" to Route204North_Youngster,
        "3:1:90:2" to Route204North_AceTrainerF,
        "3:1:90:3" to Route204North_ArrowSignpostFloaromaTown,
    )
