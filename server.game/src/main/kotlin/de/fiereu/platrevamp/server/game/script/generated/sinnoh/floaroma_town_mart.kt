package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.FloaromaTownMart
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `FloaromaTownMart_CommonVendor`:
 * ```
 * PokeMartCommonWithGreeting
 * End
 * ```
 */
internal object FloaromaTownMart_CommonVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FloaromaTownMart_CommonVendor")
}

/**
 * Not ported yet. Decomp `FloaromaTownMart_SpecialtyVendor`:
 * ```
 * PokeMartSpecialtiesWithGreeting MART_SPECIALTIES_ID_FLOAROMA
 * End
 * ```
 */
internal object FloaromaTownMart_SpecialtyVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FloaromaTownMart_SpecialtyVendor")
}

internal object FloaromaTownMart_Beauty : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(FloaromaTownMart.DressUpPokemonWithAccessories)
}

internal object FloaromaTownMart_SchoolGirl : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(FloaromaTownMart.CantBuyBerriesAtMarts)
}

/** Script ids on `MAP_HEADER_FLOAROMA_TOWN_MART`, keyed `region:bank:map:id`. */
internal val FloaromaTownMartScripts: Map<String, Script> =
    mapOf(
        "3:1:171:1" to FloaromaTownMart_CommonVendor,
        "3:1:171:2" to FloaromaTownMart_SpecialtyVendor,
        "3:1:171:3" to FloaromaTownMart_Beauty,
        "3:1:171:4" to FloaromaTownMart_SchoolGirl,
    )
