package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.CycleShop
import de.fiereu.platrevamp.items.generated.Items
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * Rad Rickshaw, and the Bicycle: he hands it over free because the player got him out of the
 * Galactic building, and taking it is what lets Eterna's two exits open.
 *
 * `SetBlackOutWarpId` moves the Pokemon Center a blackout returns the player to; that is
 * [BlackoutService]'s table rather than a script's, so it is not written here.
 */
internal object CycleShop_PokefanM : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.isFlagSet(SinnohFlags.FLAG_RECEIVED_BICYCLE)) {
      ctx.say(CycleShop.ThanksForRescuingMe)
      if (!ctx.giveItem(Items.BICYCLE)) return
      ctx.setFlag(SinnohFlags.FLAG_RECEIVED_BICYCLE)
      ctx.setVar(SinnohVars.VAR_ETERNA_CITY_BLOCK_EXITS_STATE, 1)
    }
    ctx.say(CycleShop.IllReadOperatingManual)
  }
}

internal object CycleShop_Clefairy : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(CycleShop.ClefairyPipPiih)
}

internal object CycleShop_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.isFlagSet(SinnohFlags.FLAG_TEAM_GALACTIC_LEFT_ETERNA_BUILDING))
              CycleShop.WhatWasTeamGalacticTrying
          else CycleShop.ManagersGoneOff)
}

internal object CycleShop_Manual : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(CycleShop.ManualOnLatestBicycle)
}

internal object CycleShop_Catalog : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(CycleShop.CatalogFromHoenn)
}

/** Script ids on `MAP_HEADER_CYCLE_SHOP`, keyed `region:bank:map:id`. */
internal val CycleShopScripts: Map<String, Script> =
    mapOf(
        "3:0:71:1" to CycleShop_PokefanM,
        "3:0:71:2" to CycleShop_Clefairy,
        "3:0:71:3" to CycleShop_Youngster,
        "3:0:71:4" to CycleShop_Manual,
        "3:0:71:5" to CycleShop_Catalog,
    )
