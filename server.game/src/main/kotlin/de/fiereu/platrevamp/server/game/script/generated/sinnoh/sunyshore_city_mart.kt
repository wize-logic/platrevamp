package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SunyshoreCityMart
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SunyshoreCityMart_CommonVendor`:
 * ```
 * PokeMartCommonWithGreeting
 * End
 * ```
 */
internal object SunyshoreCityMart_CommonVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreCityMart_CommonVendor")
}

/**
 * Not ported yet. Decomp `SunyshoreCityMart_SpecialtyVendor`:
 * ```
 * PokeMartSpecialtiesWithGreeting MART_SPECIALTIES_ID_SUNYSHORE
 * End
 * ```
 */
internal object SunyshoreCityMart_SpecialtyVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreCityMart_SpecialtyVendor")
}

internal object SunyshoreCityMart_RuinManiac : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SunyshoreCityMart.VictoryRoadIsHarrowing)
}

internal object SunyshoreCityMart_Sailor : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SunyshoreCityMart.BuySealsAtMarket)
}

/** Script ids on `MAP_HEADER_SUNYSHORE_CITY_MART`, keyed `region:bank:map:id`. */
internal val SunyshoreCityMartScripts: Map<String, Script> =
    mapOf(
        "3:0:153:1" to SunyshoreCityMart_CommonVendor,
        "3:0:153:2" to SunyshoreCityMart_SpecialtyVendor,
        "3:0:153:3" to SunyshoreCityMart_RuinManiac,
        "3:0:153:4" to SunyshoreCityMart_Sailor,
    )
