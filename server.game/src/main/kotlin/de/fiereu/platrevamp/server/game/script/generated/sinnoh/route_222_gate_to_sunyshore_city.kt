package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route222GateToSunyshoreCity
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object Route222GateToSunyshoreCity_Worker : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(Route222GateToSunyshoreCity.ShockinglyElectric)
}

internal object Route222GateToSunyshoreCity_PokefanM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(Route222GateToSunyshoreCity.VolknersBoredLately)
}

/** Script ids on `MAP_HEADER_ROUTE_222_GATE_TO_SUNYSHORE_CITY`, keyed `region:bank:map:id`. */
internal val Route222GateToSunyshoreCityScripts: Map<String, Script> =
    mapOf(
        "3:1:142:1" to Route222GateToSunyshoreCity_Worker,
        "3:1:142:2" to Route222GateToSunyshoreCity_PokefanM,
    )
