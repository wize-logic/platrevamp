package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.UnusedJubilifeCityHouse4
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object JubilifeCityHouse4_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(UnusedJubilifeCityHouse4.JubilifeCityHouse4_Text_Dummy0)
}

/** Script ids on `MAP_HEADER_UNUSED_JUBILIFE_CITY_HOUSE_4`, keyed `region:bank:map:id`. */
internal val UnusedJubilifeCityHouse4Scripts: Map<String, Script> =
    mapOf(
        "3:0:32:1" to JubilifeCityHouse4_Dummy1,
    )
