package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.OreburghCityNorthHouse2f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object OreburghCityNorthHouse2F_Guitarist : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghCityNorthHouse2f.OreburghCityNorthHouse2F_Text_SpecialPowerCalledAbility)
}

internal object OreburghCityNorthHouse2F_PokemonBreederF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghCityNorthHouse2f.OreburghCityNorthHouse2F_Text_FavoriteAbilityIsPickup)
}

/**
 * Not ported yet. Decomp `OreburghCityNorthHouse2F_Collector`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_OREBURGH_CITY_NORTH_HOUSE_2F_HEAL_BALL, OreburghCityNorthHouse2F_SoManyKindsOfPokemon
 * CheckPartyHasSpecies VAR_RESULT, SPECIES_GEODUDE
 * GoToIfEq VAR_RESULT, FALSE, OreburghCityNorthHouse2F_ShowMeGeodude
 * Message OreburghCityNorthHouse2F_Text_TokenOfMyThanks
 * SetVar VAR_0x8004, ITEM_HEAL_BALL
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, OreburghCityNorthHouse2F_BagIsFull
 * SetFlag FLAG_RECEIVED_OREBURGH_CITY_NORTH_HOUSE_2F_HEAL_BALL
 * Common_GiveItemQuantityNoLineFeed
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object OreburghCityNorthHouse2F_Collector : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port OreburghCityNorthHouse2F_Collector")
}

/** Script ids on `MAP_HEADER_OREBURGH_CITY_NORTH_HOUSE_2F`, keyed `region:bank:map:id`. */
internal val OreburghCityNorthHouse2fScripts: Map<String, Script> =
    mapOf(
        "3:0:55:1" to OreburghCityNorthHouse2F_Guitarist,
        "3:0:55:2" to OreburghCityNorthHouse2F_PokemonBreederF,
        "3:0:55:3" to OreburghCityNorthHouse2F_Collector,
    )
