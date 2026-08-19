package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.OreburghCityMart
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `OreburghCityMart_CommonVendor`:
 * ```
 * PokeMartCommonWithGreeting
 * End
 * ```
 */
internal object OreburghCityMart_CommonVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port OreburghCityMart_CommonVendor")
}

/**
 * Not ported yet. Decomp `OreburghCityMart_SpecialtyVendor`:
 * ```
 * PokeMartSpecialtiesWithGreeting MART_SPECIALTIES_ID_OREBURGH
 * End
 * ```
 */
internal object OreburghCityMart_SpecialtyVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port OreburghCityMart_SpecialtyVendor")
}

internal object OreburghCityMart_Hiker : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(OreburghCityMart.MoreBadgesMoreItems)
}

internal object OreburghCityMart_Collector : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(OreburghCityMart.StaffOfferDifferentMerchandise)
}

/** Script ids on `MAP_HEADER_OREBURGH_CITY_MART`, keyed `region:bank:map:id`. */
internal val OreburghCityMartScripts: Map<String, Script> =
    mapOf(
        "3:0:46:1" to OreburghCityMart_CommonVendor,
        "3:0:46:2" to OreburghCityMart_SpecialtyVendor,
        "3:0:46:3" to OreburghCityMart_Hiker,
        "3:0:46:4" to OreburghCityMart_Collector,
    )
