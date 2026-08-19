package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route212GateToHearthomeCity
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object Route212GateToHearthomeCity_Reporter : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(Route212GateToHearthomeCity.ContestsAreInteresting)
}

internal object Route212GateToHearthomeCity_Cameraman : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route212GateToHearthomeCity.GatesClosed)
}

internal object Route212GateToHearthomeCity_Collector : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(Route212GateToHearthomeCity.TraveledLongWay)
}

internal object Route212GateToHearthomeCity_Cowgirl : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(Route212GateToHearthomeCity.GivenPokemonPoffins)
}

/** Script ids on `MAP_HEADER_ROUTE_212_GATE_TO_HEARTHOME_CITY`, keyed `region:bank:map:id`. */
internal val Route212GateToHearthomeCityScripts: Map<String, Script> =
    mapOf(
        "3:0:111:1" to Route212GateToHearthomeCity_Reporter,
        "3:0:111:2" to Route212GateToHearthomeCity_Cameraman,
        "3:0:111:3" to Route212GateToHearthomeCity_Collector,
        "3:0:111:4" to Route212GateToHearthomeCity_Cowgirl,
    )
