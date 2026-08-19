package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route208GateToHearthomeCity
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object Route208GateToHearthomeCity_PokemonBreederM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(Route208GateToHearthomeCity.HearthomeCityGreatPlace)
}

internal object Route208GateToHearthomeCity_MiddleAgedWoman : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(Route208GateToHearthomeCity.YouSayHearthomeISayContests)
}

/**
 * Not ported yet. Decomp `Route208GateToHearthomeCity_Clefairy`:
 * ```
 * PokemonCryAndMessage SPECIES_CLEFAIRY, Route208GateToHearthomeCity_Text_ClefairyCryPippii
 * End
 * ```
 */
internal object Route208GateToHearthomeCity_Clefairy : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route208GateToHearthomeCity_Clefairy")
}

/** Script ids on `MAP_HEADER_ROUTE_208_GATE_TO_HEARTHOME_CITY`, keyed `region:bank:map:id`. */
internal val Route208GateToHearthomeCityScripts: Map<String, Script> =
    mapOf(
        "3:0:109:1" to Route208GateToHearthomeCity_PokemonBreederM,
        "3:0:109:2" to Route208GateToHearthomeCity_MiddleAgedWoman,
        "3:0:109:3" to Route208GateToHearthomeCity_Clefairy,
    )
