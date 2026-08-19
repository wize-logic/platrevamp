package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.CelesticTownNortheastHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object CelesticTownNortheastHouse_PokefanM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(CelesticTownNortheastHouse.MtCoronetCenter)
}

internal object CelesticTownNortheastHouse_NinjaBoy : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(CelesticTownNortheastHouse.SeeAllOfSinnoh)
}

/** Script ids on `MAP_HEADER_CELESTIC_TOWN_NORTHEAST_HOUSE`, keyed `region:bank:map:id`. */
internal val CelesticTownNortheastHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:191:1" to CelesticTownNortheastHouse_PokefanM,
        "3:1:191:2" to CelesticTownNortheastHouse_NinjaBoy,
    )
