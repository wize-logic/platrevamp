package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.PastoriaCityMart
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `PastoriaCityMart_CommonVendor`:
 * ```
 * PokeMartCommonWithGreeting
 * End
 * ```
 */
internal object PastoriaCityMart_CommonVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PastoriaCityMart_CommonVendor")
}

/**
 * Not ported yet. Decomp `PastoriaCityMart_SpecialtyVendor`:
 * ```
 * PokeMartSpecialtiesWithGreeting MART_SPECIALTIES_ID_PASTORIA
 * End
 * ```
 */
internal object PastoriaCityMart_SpecialtyVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PastoriaCityMart_SpecialtyVendor")
}

internal object PastoriaCityMart_BugCatcher : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(PastoriaCityMart.CroagunkIsOfficialCityMascot)
}

internal object PastoriaCityMart_SchoolGirl : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(PastoriaCityMart.AreYouUsingBallCapsules)
}

internal object PastoriaCityMart_CroagunkCarving : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(PastoriaCityMart.LooksLikeItsSeepingPoison)
}

/** Script ids on `MAP_HEADER_PASTORIA_CITY_MART`, keyed `region:bank:map:id`. */
internal val PastoriaCityMartScripts: Map<String, Script> =
    mapOf(
        "3:0:121:1" to PastoriaCityMart_CommonVendor,
        "3:0:121:2" to PastoriaCityMart_SpecialtyVendor,
        "3:0:121:3" to PastoriaCityMart_BugCatcher,
        "3:0:121:4" to PastoriaCityMart_SchoolGirl,
        "3:0:121:5" to PastoriaCityMart_CroagunkCarving,
    )
