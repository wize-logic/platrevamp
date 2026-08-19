package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `OreburghCityNorthwestHouse3F_Lass`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_UNUSED_OREBURGH_CITY_NORTHWEST_HOUSE_3F_HARD_STONE, OreburghCityNorthwestHouse3F_IntensifiesPowerOfRockTypeMoves
 * BufferItemName 0, ITEM_HARD_STONE
 * Message OreburghCityNorthwestHouse3F_Text_LetOneHoldThisItem
 * SetVar VAR_0x8004, ITEM_HARD_STONE
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, OreburghCityNorthwestHouse3F_BagIsFull
 * SetFlag FLAG_RECEIVED_UNUSED_OREBURGH_CITY_NORTHWEST_HOUSE_3F_HARD_STONE
 * Common_GiveItemQuantityNoLineFeed
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object OreburghCityNorthwestHouse3F_Lass : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port OreburghCityNorthwestHouse3F_Lass")
}

/**
 * Not ported yet. Decomp `OreburghCityNorthwestHouse3F_Psyduck`:
 * ```
 * PokemonCryAndMessage SPECIES_PSYDUCK, OreburghCityNorthwestHouse3F_Text_PsyduckDuuuck
 * End
 * ```
 */
internal object OreburghCityNorthwestHouse3F_Psyduck : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port OreburghCityNorthwestHouse3F_Psyduck")
}

/**
 * Script ids on `MAP_HEADER_UNUSED_OREBURGH_CITY_NORTHWEST_HOUSE_3F`, keyed `region:bank:map:id`.
 */
internal val UnusedOreburghCityNorthwestHouse3fScripts: Map<String, Script> =
    mapOf(
        "3:0:52:1" to OreburghCityNorthwestHouse3F_Lass,
        "3:0:52:2" to OreburghCityNorthwestHouse3F_Psyduck,
    )
