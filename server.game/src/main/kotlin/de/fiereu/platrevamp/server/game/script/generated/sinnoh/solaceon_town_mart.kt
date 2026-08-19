package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SolaceonTownMart
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SolaceonTownMart_CommonVendor`:
 * ```
 * PokeMartCommonWithGreeting
 * End
 * ```
 */
internal object SolaceonTownMart_CommonVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SolaceonTownMart_CommonVendor")
}

/**
 * Not ported yet. Decomp `SolaceonTownMart_SpecialtyVendor`:
 * ```
 * PokeMartSpecialtiesWithGreeting MART_SPECIALTIES_ID_SOLACEON
 * End
 * ```
 */
internal object SolaceonTownMart_SpecialtyVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SolaceonTownMart_SpecialtyVendor")
}

internal object SolaceonTownMart_NinjaBoy : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SolaceonTownMart.NeedPCToSealPokeBalls)
}

internal object SolaceonTownMart_Pokefan : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SolaceonTownMart.ConsiderSuperRepels)
}

/** Script ids on `MAP_HEADER_SOLACEON_TOWN_MART`, keyed `region:bank:map:id`. */
internal val SolaceonTownMartScripts: Map<String, Script> =
    mapOf(
        "3:1:178:1" to SolaceonTownMart_CommonVendor,
        "3:1:178:2" to SolaceonTownMart_SpecialtyVendor,
        "3:1:178:3" to SolaceonTownMart_NinjaBoy,
        "3:1:178:4" to SolaceonTownMart_Pokefan,
    )
