package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.OreburghCityNorthHouse1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `OreburghCityNorthHouse1F_SchoolKidF`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_TRADED_FOR_KAZZA_ABRA, OreburghCityNorthHouse1F_ThanksToPokemonWereFriends
 * Message OreburghCityNorthHouse1F_Text_AskTradeMachopForAbra
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, OreburghCityNorthHouse1F_TryTrade
 * GoTo OreburghCityNorthHouse1F_IllBeWaiting
 * ```
 */
internal object OreburghCityNorthHouse1F_SchoolKidF : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port OreburghCityNorthHouse1F_SchoolKidF")
}

internal object OreburghCityNorthHouse1F_ExpertF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghCityNorthHouse1f.OreburghCityNorthHouse1F_Text_PokemonFromTradeGrowsQuickly)
}

internal object OreburghCityNorthHouse1F_PokemonBreederM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghCityNorthHouse1f.OreburghCityNorthHouse1F_Text_ItemIsTradedAsWell)
}

/** Script ids on `MAP_HEADER_OREBURGH_CITY_NORTH_HOUSE_1F`, keyed `region:bank:map:id`. */
internal val OreburghCityNorthHouse1fScripts: Map<String, Script> =
    mapOf(
        "3:0:54:1" to OreburghCityNorthHouse1F_SchoolKidF,
        "3:0:54:2" to OreburghCityNorthHouse1F_ExpertF,
        "3:0:54:3" to OreburghCityNorthHouse1F_PokemonBreederM,
    )
