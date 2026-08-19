package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `CanalaveCityMart_CommonVendor`:
 * ```
 * PokeMartCommonWithGreeting
 * End
 * ```
 */
internal object CanalaveCityMart_CommonVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CanalaveCityMart_CommonVendor")
}

/**
 * Not ported yet. Decomp `CanalaveCityMart_SpecialtyVendor`:
 * ```
 * PokeMartSpecialtiesWithGreeting MART_SPECIALTIES_ID_CANALAVE
 * End
 * ```
 */
internal object CanalaveCityMart_SpecialtyVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CanalaveCityMart_SpecialtyVendor")
}

/**
 * Not ported yet. Decomp `CanalaveCityMart_Lady`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * BufferItemName 0, ITEM_MAX_POTION
 * Message CanalaveCityMart_Text_ThatsTheRepeatBall
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object CanalaveCityMart_Lady : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CanalaveCityMart_Lady")
}

/**
 * Not ported yet. Decomp `CanalaveCityMart_Pokefan`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * BufferItemName 0, ITEM_X_ATTACK
 * Message CanalaveCityMart_Text_ShouldTakeReviveToIronIsland
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object CanalaveCityMart_Pokefan : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CanalaveCityMart_Pokefan")
}

/** Script ids on `MAP_HEADER_CANALAVE_CITY_MART`, keyed `region:bank:map:id`. */
internal val CanalaveCityMartScripts: Map<String, Script> =
    mapOf(
        "3:0:34:1" to CanalaveCityMart_CommonVendor,
        "3:0:34:2" to CanalaveCityMart_SpecialtyVendor,
        "3:0:34:3" to CanalaveCityMart_Lady,
        "3:0:34:4" to CanalaveCityMart_Pokefan,
    )
