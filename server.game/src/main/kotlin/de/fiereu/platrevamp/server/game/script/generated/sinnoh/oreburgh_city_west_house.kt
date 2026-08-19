package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.OreburghCityWestHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object OreburghCityWestHouse_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghCityWestHouse.HaveYouSeenDifferentlyColoredPokemon)
}

internal object OreburghCityWestHouse_PokefanF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghCityWestHouse.PokemonHaveDifferentNatures)
}

/**
 * Not ported yet. Decomp `OreburghCityWestHouse_Pikachu`:
 * ```
 * PokemonCryAndMessage SPECIES_PIKACHU, OreburghCityWestHouse_Text_PikachuCry
 * End
 * ```
 */
internal object OreburghCityWestHouse_Pikachu : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port OreburghCityWestHouse_Pikachu")
}

/** Script ids on `MAP_HEADER_OREBURGH_CITY_WEST_HOUSE`, keyed `region:bank:map:id`. */
internal val OreburghCityWestHouseScripts: Map<String, Script> =
    mapOf(
        "3:0:60:1" to OreburghCityWestHouse_Youngster,
        "3:0:60:2" to OreburghCityWestHouse_PokefanF,
        "3:0:60:3" to OreburghCityWestHouse_Pikachu,
    )
