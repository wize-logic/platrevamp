package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.OreburghCityEastHouse2f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object OreburghCityEastHouse2F_Gentleman : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghCityEastHouse2f.OreburghCityEastHouse2F_Text_OperatedWithUtmostCare)
}

/**
 * Not ported yet. Decomp `OreburghCityEastHouse2F_Youngster`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_OREBURGH_CITY_EAST_HOUSE_2F_GREAT_BALL, OreburghCityEastHouse2F_IThinkAboutBestPokeBalls
 * Message OreburghCityEastHouse2F_Text_HereHaveThis
 * SetVar VAR_0x8004, ITEM_GREAT_BALL
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, OreburghCityEastHouse2F_BagIsFull
 * Common_GiveItemQuantity
 * SetFlag FLAG_RECEIVED_OREBURGH_CITY_EAST_HOUSE_2F_GREAT_BALL
 * GoTo OreburghCityEastHouse2F_IThinkAboutBestPokeBalls
 * End
 * ```
 */
internal object OreburghCityEastHouse2F_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port OreburghCityEastHouse2F_Youngster")
}

/**
 * Not ported yet. Decomp `OreburghCityEastHouse2F_Dummy3`:
 * ```
 * End
 * ```
 */
internal object OreburghCityEastHouse2F_Dummy3 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port OreburghCityEastHouse2F_Dummy3")
}

internal object OreburghCityEastHouse2F_ScientistM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghCityEastHouse2f.OreburghCityEastHouse2F_Text_FullyAutomatedSystem)
}

/** Script ids on `MAP_HEADER_OREBURGH_CITY_EAST_HOUSE_2F`, keyed `region:bank:map:id`. */
internal val OreburghCityEastHouse2fScripts: Map<String, Script> =
    mapOf(
        "3:0:62:1" to OreburghCityEastHouse2F_Gentleman,
        "3:0:62:2" to OreburghCityEastHouse2F_Youngster,
        "3:0:62:3" to OreburghCityEastHouse2F_Dummy3,
        "3:0:62:4" to OreburghCityEastHouse2F_ScientistM,
    )
