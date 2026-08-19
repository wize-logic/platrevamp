package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.OreburghCitySouthHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object OreburghCitySouthHouse_Worker : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghCitySouthHouse.ItsAlwaysGoodToLearn)
}

/** Script ids on `MAP_HEADER_OREBURGH_CITY_SOUTH_HOUSE`, keyed `region:bank:map:id`. */
internal val OreburghCitySouthHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:64:1" to OreburghCitySouthHouse_Worker,
    )
