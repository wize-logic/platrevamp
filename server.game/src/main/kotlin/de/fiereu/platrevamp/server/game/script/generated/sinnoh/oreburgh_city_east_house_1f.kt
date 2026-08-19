package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.OreburghCityEastHouse1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object OreburghCityEastHouse1F_PokefanM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghCityEastHouse1f.OreburghCityEastHouse1F_Text_TrainInOreburghMine)
}

internal object OreburghCityEastHouse1F_Hiker : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghCityEastHouse1f.OreburghCityEastHouse1F_Text_IAlwaysHaveARottenTime)
}

internal object OreburghCityEastHouse1F_AceTrainerM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghCityEastHouse1f.OreburghCityEastHouse1F_Text_RemindMeOfTimeIGotMyPokemon)
}

/** Script ids on `MAP_HEADER_OREBURGH_CITY_EAST_HOUSE_1F`, keyed `region:bank:map:id`. */
internal val OreburghCityEastHouse1fScripts: Map<String, Script> =
    mapOf(
        "3:0:61:1" to OreburghCityEastHouse1F_PokefanM,
        "3:0:61:2" to OreburghCityEastHouse1F_Hiker,
        "3:0:61:3" to OreburghCityEastHouse1F_AceTrainerM,
    )
