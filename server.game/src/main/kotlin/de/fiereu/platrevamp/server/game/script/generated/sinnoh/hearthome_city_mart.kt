package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.HearthomeCityMart
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `HearthomeCityMart_CommonVendor`:
 * ```
 * PokeMartCommonWithGreeting
 * End
 * ```
 */
internal object HearthomeCityMart_CommonVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port HearthomeCityMart_CommonVendor")
}

/**
 * Not ported yet. Decomp `HearthomeCityMart_SpecialtyVendor`:
 * ```
 * PokeMartSpecialtiesWithGreeting MART_SPECIALTIES_ID_HEARTHOME
 * End
 * ```
 */
internal object HearthomeCityMart_SpecialtyVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port HearthomeCityMart_SpecialtyVendor")
}

internal object HearthomeCityMart_Hiker : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(HearthomeCityMart.CantBuyRevivesWithTwoBadges)
}

internal object HearthomeCityMart_Beauty : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(HearthomeCityMart.FindAccessoriesInAmitySquare)
}

/** Script ids on `MAP_HEADER_HEARTHOME_CITY_MART`, keyed `region:bank:map:id`. */
internal val HearthomeCityMartScripts: Map<String, Script> =
    mapOf(
        "3:0:87:1" to HearthomeCityMart_CommonVendor,
        "3:0:87:2" to HearthomeCityMart_SpecialtyVendor,
        "3:0:87:3" to HearthomeCityMart_Hiker,
        "3:0:87:4" to HearthomeCityMart_Beauty,
    )
