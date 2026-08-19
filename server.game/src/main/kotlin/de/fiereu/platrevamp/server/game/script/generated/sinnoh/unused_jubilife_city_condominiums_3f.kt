package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.UnusedJubilifeCityCondominiums3f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object JubilifeCityCondominiums3F_Collector : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(UnusedJubilifeCityCondominiums3f.JubilifeCityCondominiums3F_Text_TradeAroundTheWorld)
}

internal object JubilifeCityCondominiums3F_Lass : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(UnusedJubilifeCityCondominiums3f.JubilifeCityCondominiums3F_Text_TheWorldYouCanReach)
}

/** Script ids on `MAP_HEADER_UNUSED_JUBILIFE_CITY_CONDOMINIUMS_3F`, keyed `region:bank:map:id`. */
internal val UnusedJubilifeCityCondominiums3fScripts: Map<String, Script> =
    mapOf(
        "3:0:26:1" to JubilifeCityCondominiums3F_Collector,
        "3:0:26:2" to JubilifeCityCondominiums3F_Lass,
    )
