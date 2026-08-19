package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.JubilifeCityMart
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `JubilifeCityMart_CommonVendor`:
 * ```
 * PokeMartCommonWithGreeting
 * End
 * ```
 */
internal object JubilifeCityMart_CommonVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeCityMart_CommonVendor")
}

/**
 * Not ported yet. Decomp `JubilifeCityMart_SpecialtyVendor`:
 * ```
 * PokeMartSpecialtiesWithGreeting MART_SPECIALTIES_ID_JUBILIFE
 * End
 * ```
 */
internal object JubilifeCityMart_SpecialtyVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeCityMart_SpecialtyVendor")
}

internal object JubilifeCityMart_Guitarist : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(JubilifeCityMart.WastedMoneyOnPokeBalls)
}

internal object JubilifeCityMart_Pokefan : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(JubilifeCityMart.PackSomePotions)
}

internal object JubilifeCityMart_Beauty : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(JubilifeCityMart.JustUseARepel)
}

/** Script ids on `MAP_HEADER_JUBILIFE_CITY_MART`, keyed `region:bank:map:id`. */
internal val JubilifeCityMartScripts: Map<String, Script> =
    mapOf(
        "3:0:4:1" to JubilifeCityMart_CommonVendor,
        "3:0:4:2" to JubilifeCityMart_SpecialtyVendor,
        "3:0:4:3" to JubilifeCityMart_Guitarist,
        "3:0:4:4" to JubilifeCityMart_Pokefan,
        "3:0:4:5" to JubilifeCityMart_Beauty,
    )
