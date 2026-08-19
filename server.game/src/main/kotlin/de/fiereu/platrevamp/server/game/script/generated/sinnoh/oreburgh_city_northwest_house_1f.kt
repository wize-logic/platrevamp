package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.OreburghCityNorthwestHouse1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object OreburghCityNorthwestHouse1F_BreederM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          OreburghCityNorthwestHouse1f.OreburghCityNorthwestHouse1F_Text_EightGymLeadersInSinnoh)
}

internal object OreburghCityNorthwestHouse1F_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          OreburghCityNorthwestHouse1f.OreburghCityNorthwestHouse1F_Text_GymLeaderUnlikeAnyTrainer)
}

internal object OreburghCityNorthwestHouse1F_PokefanF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          OreburghCityNorthwestHouse1f.OreburghCityNorthwestHouse1F_Text_RoarkLetsUsTrainInTheMine)
}

/** Script ids on `MAP_HEADER_OREBURGH_CITY_NORTHWEST_HOUSE_1F`, keyed `region:bank:map:id`. */
internal val OreburghCityNorthwestHouse1fScripts: Map<String, Script> =
    mapOf(
        "3:0:50:1" to OreburghCityNorthwestHouse1F_BreederM,
        "3:0:50:2" to OreburghCityNorthwestHouse1F_Youngster,
        "3:0:50:3" to OreburghCityNorthwestHouse1F_PokefanF,
    )
