package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.UnusedJubilifeCityHouse2
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object JubilifeCityHouse2_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(UnusedJubilifeCityHouse2.JubilifeCityHouse2_Text_Dummy0)
}

/** Script ids on `MAP_HEADER_UNUSED_JUBILIFE_CITY_HOUSE_2`, keyed `region:bank:map:id`. */
internal val UnusedJubilifeCityHouse2Scripts: Map<String, Script> =
    mapOf(
        "3:0:23:1" to JubilifeCityHouse2_Dummy1,
    )
