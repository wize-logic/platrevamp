package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SnowpointCityWestHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

internal object SnowpointCityWestHouse_AceTrainerM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          if (ctx.isFlagSet(SinnohFlags.FLAG_TRADED_FOR_GASPAR_HAUNTER))
              SnowpointCityWestHouse.MyGirlsHappy
          else SnowpointCityWestHouse.SuchVivacityAndCharm)
}

/**
 * Mindy's in-game trade is SelectPokemonToTrade / StartNPCTrade. There is no party-picker primitive,
 * so she still asks and the trade does not happen.
 */
internal object SnowpointCityWestHouse_Mindy : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.isFlagSet(SinnohFlags.FLAG_TRADED_FOR_GASPAR_HAUNTER)) {
      ctx.say(SnowpointCityWestHouse.WeGotToBeFriends)
      return
    }
    if (!ctx.askYesNo(SnowpointCityWestHouse.AskTradeMedichamForHaunter)) {
      ctx.say(SnowpointCityWestHouse.OKIfYouDontWant)
    }
  }
}

/** Script ids on `MAP_HEADER_SNOWPOINT_CITY_WEST_HOUSE`, keyed `region:bank:map:id`. */
internal val SnowpointCityWestHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:170:1" to SnowpointCityWestHouse_AceTrainerM,
        "3:0:170:2" to SnowpointCityWestHouse_Mindy,
    )
