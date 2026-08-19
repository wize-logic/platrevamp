package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.UnusedOreburghCityNorthwestHouse4f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object OreburghCityNorthwestHouse4F_SchoolKidM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          UnusedOreburghCityNorthwestHouse4f.OreburghCityNorthwestHouse4F_Text_ImGonnaSwipeYourFlag)
}

internal object OreburghCityNorthwestHouse4F_NinjaBoy : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(UnusedOreburghCityNorthwestHouse4f.OreburghCityNorthwestHouse4F_Text_CatchMeIfYouCan)
}

internal object OreburghCityNorthwestHouse4F_PokefanF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          UnusedOreburghCityNorthwestHouse4f.OreburghCityNorthwestHouse4F_Text_WeCanPlayUnderground)
}

/**
 * Script ids on `MAP_HEADER_UNUSED_OREBURGH_CITY_NORTHWEST_HOUSE_4F`, keyed `region:bank:map:id`.
 */
internal val UnusedOreburghCityNorthwestHouse4fScripts: Map<String, Script> =
    mapOf(
        "3:0:53:1" to OreburghCityNorthwestHouse4F_SchoolKidM,
        "3:0:53:2" to OreburghCityNorthwestHouse4F_NinjaBoy,
        "3:0:53:3" to OreburghCityNorthwestHouse4F_PokefanF,
    )
