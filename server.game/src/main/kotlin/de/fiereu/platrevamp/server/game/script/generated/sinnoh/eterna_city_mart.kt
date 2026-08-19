package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.EternaCityMart
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `EternaCityMart_CommonVendor`:
 * ```
 * PokeMartCommonWithGreeting
 * End
 * ```
 */
internal object EternaCityMart_CommonVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port EternaCityMart_CommonVendor")
}

/**
 * Not ported yet. Decomp `EternaCityMart_SpecialtyVendor`:
 * ```
 * PokeMartSpecialtiesWithGreeting MART_SPECIALTIES_ID_ETERNA_MART
 * End
 * ```
 */
internal object EternaCityMart_SpecialtyVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port EternaCityMart_SpecialtyVendor")
}

/**
 * Not ported yet. Decomp `EternaCityMart_Guitarist`:
 * ```
 * BufferItemName 0, ITEM_SUPER_POTION
 * BufferItemName 1, ITEM_TM03
 * NPCMessage EternaCityMart_Text_GardeniaIsTooMuch
 * End
 * ```
 */
internal object EternaCityMart_Guitarist : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port EternaCityMart_Guitarist")
}

internal object EternaCityMart_Hiker : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(EternaCityMart.EscapeRopeIsIndispensable)
}

/** Script ids on `MAP_HEADER_ETERNA_CITY_MART`, keyed `region:bank:map:id`. */
internal val EternaCityMartScripts: Map<String, Script> =
    mapOf(
        "3:0:66:1" to EternaCityMart_CommonVendor,
        "3:0:66:2" to EternaCityMart_SpecialtyVendor,
        "3:0:66:3" to EternaCityMart_Guitarist,
        "3:0:66:4" to EternaCityMart_Hiker,
    )
