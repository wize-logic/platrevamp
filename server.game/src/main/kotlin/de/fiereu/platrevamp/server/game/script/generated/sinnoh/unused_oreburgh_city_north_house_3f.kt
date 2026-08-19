package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.UnusedOreburghCityNorthHouse3f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object OreburghCityNorthHouse3F_PokefanF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(UnusedOreburghCityNorthHouse3f.OreburghCityNorthHouse3F_Text_EveryoneGoesToTheMine)
}

internal object OreburghCityNorthHouse3F_Worker : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(UnusedOreburghCityNorthHouse3f.OreburghCityNorthHouse3F_Text_WellKeepDiggingCoal)
}

internal object OreburghCityNorthHouse3F_Twin : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          UnusedOreburghCityNorthHouse3f.OreburghCityNorthHouse3F_Text_EveryoneDugUndergroundMaze)
}

/** Script ids on `MAP_HEADER_UNUSED_OREBURGH_CITY_NORTH_HOUSE_3F`, keyed `region:bank:map:id`. */
internal val UnusedOreburghCityNorthHouse3fScripts: Map<String, Script> =
    mapOf(
        "3:0:56:1" to OreburghCityNorthHouse3F_PokefanF,
        "3:0:56:2" to OreburghCityNorthHouse3F_Worker,
        "3:0:56:3" to OreburghCityNorthHouse3F_Twin,
    )
