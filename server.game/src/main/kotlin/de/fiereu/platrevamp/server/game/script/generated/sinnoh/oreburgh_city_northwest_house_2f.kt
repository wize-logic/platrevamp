package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.OreburghCityNorthwestHouse2f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object OreburghCityNorthwestHouse2F_Worker : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(
          OreburghCityNorthwestHouse2f
              .OreburghCityNorthwestHouse2F_Text_GivingNicknamesIsTheWayToGo)
}

internal object OreburghCityNorthwestHouse2F_SchoolKidF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghCityNorthwestHouse2f.OreburghCityNorthwestHouse2F_Text_HeNamedPsyduckYellow)
}

/**
 * Not ported yet. Decomp `OreburghCityNorthwestHouse2F_Lass`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_OREBURGH_CITY_NORTHWEST_HOUSE_2F_DUSK_BALL, OreburghCityNorthwestHouse2F_DuskBallIsDesignedForDarkness
 * BufferItemName 0, ITEM_DUSK_BALL
 * Message OreburghCityNorthwestHouse2F_Text_HereTakeThis
 * SetVar VAR_0x8004, ITEM_DUSK_BALL
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, OreburghCityNorthwestHouse2F_BagIsFull
 * SetFlag FLAG_RECEIVED_OREBURGH_CITY_NORTHWEST_HOUSE_2F_DUSK_BALL
 * Common_GiveItemQuantityNoLineFeed
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object OreburghCityNorthwestHouse2F_Lass : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port OreburghCityNorthwestHouse2F_Lass")
}

/**
 * Not ported yet. Decomp `OreburghCityNorthwestHouse2F_Psyduck`:
 * ```
 * PokemonCryAndMessage SPECIES_PSYDUCK, OreburghCityNorthwestHouse2F_Text_YellowPsyduckCry
 * End
 * ```
 */
internal object OreburghCityNorthwestHouse2F_Psyduck : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port OreburghCityNorthwestHouse2F_Psyduck")
}

/** Script ids on `MAP_HEADER_OREBURGH_CITY_NORTHWEST_HOUSE_2F`, keyed `region:bank:map:id`. */
internal val OreburghCityNorthwestHouse2fScripts: Map<String, Script> =
    mapOf(
        "3:0:51:1" to OreburghCityNorthwestHouse2F_Worker,
        "3:0:51:2" to OreburghCityNorthwestHouse2F_SchoolKidF,
        "3:0:51:3" to OreburghCityNorthwestHouse2F_Lass,
        "3:0:51:4" to OreburghCityNorthwestHouse2F_Psyduck,
    )
