package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.OreburghCityMiddleHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object OreburghCityMiddleHouse_SchoolKidF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghCityMiddleHouse.RoarkUsesRockTypePokemon)
}

internal object OreburghCityMiddleHouse_Hiker : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghCityMiddleHouse.RoarkIsOurTownsGymLeader)
}

/** Script ids on `MAP_HEADER_OREBURGH_CITY_MIDDLE_HOUSE`, keyed `region:bank:map:id`. */
internal val OreburghCityMiddleHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:58:1" to OreburghCityMiddleHouse_SchoolKidF,
        "3:0:58:2" to OreburghCityMiddleHouse_Hiker,
    )
