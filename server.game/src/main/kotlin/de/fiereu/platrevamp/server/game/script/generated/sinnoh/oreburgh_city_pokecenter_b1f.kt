package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.OreburghCityPokecenterB1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object OreburghCityPokecenterB1F_BattleGirl : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghCityPokecenterB1f.OreburghCityPokecenterB1F_Text_IWantToBecomeFriends)
}

/** Script ids on `MAP_HEADER_OREBURGH_CITY_POKECENTER_B1F`, keyed `region:bank:map:id`. */
internal val OreburghCityPokecenterB1fScripts: Map<String, Script> =
    mapOf(
        "3:1:220:1" to OreburghCityPokecenterB1F_BattleGirl,
    )
