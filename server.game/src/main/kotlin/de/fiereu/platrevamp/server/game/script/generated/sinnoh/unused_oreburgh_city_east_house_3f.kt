package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.UnusedOreburghCityEastHouse3f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object OreburghCityEastHouse3F_ScientistM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(UnusedOreburghCityEastHouse3f.OreburghCityEastHouse3F_Text_MineIsFullyAutomated)
}

internal object OreburghCityEastHouse3F_AceTrainerM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(UnusedOreburghCityEastHouse3f.OreburghCityEastHouse3F_Text_RemindMeOfFirstPokemon)
}

/** Script ids on `MAP_HEADER_UNUSED_OREBURGH_CITY_EAST_HOUSE_3F`, keyed `region:bank:map:id`. */
internal val UnusedOreburghCityEastHouse3fScripts: Map<String, Script> =
    mapOf(
        "3:0:63:1" to OreburghCityEastHouse3F_ScientistM,
        "3:0:63:2" to OreburghCityEastHouse3F_AceTrainerM,
    )
