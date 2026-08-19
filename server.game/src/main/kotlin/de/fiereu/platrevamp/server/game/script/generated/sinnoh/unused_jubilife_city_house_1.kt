package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.UnusedJubilifeCityHouse1
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object JubilifeCityHouse1_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(UnusedJubilifeCityHouse1.JubilifeCityHouse1_Text_Dummy0)
}

/** Script ids on `MAP_HEADER_UNUSED_JUBILIFE_CITY_HOUSE_1`, keyed `region:bank:map:id`. */
internal val UnusedJubilifeCityHouse1Scripts: Map<String, Script> =
    mapOf(
        "3:0:5:1" to JubilifeCityHouse1_Dummy1,
    )
