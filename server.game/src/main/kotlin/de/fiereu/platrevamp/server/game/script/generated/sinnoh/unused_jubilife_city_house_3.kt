package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.UnusedJubilifeCityHouse3
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object JubilifeCityHouse3_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(UnusedJubilifeCityHouse3.JubilifeCityHouse3_Text_Dummy0)
}

internal object JubilifeCityHouse3_Dummy2 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(UnusedJubilifeCityHouse3.JubilifeCityHouse3_Text_Dummy1)
}

/** Script ids on `MAP_HEADER_UNUSED_JUBILIFE_CITY_HOUSE_3`, keyed `region:bank:map:id`. */
internal val UnusedJubilifeCityHouse3Scripts: Map<String, Script> =
    mapOf(
        "3:0:31:1" to JubilifeCityHouse3_Dummy1,
        "3:0:31:2" to JubilifeCityHouse3_Dummy2,
    )
