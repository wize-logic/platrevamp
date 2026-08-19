package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object PokemonLeagueElevatorToBerthaRoom_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object PokemonLeagueElevatorToBerthaRoom_DisablePlatformLift : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object PokemonLeagueElevatorToBerthaRoom_CoordEvent_PlatformLift : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/**
 * Script ids on `MAP_HEADER_POKEMON_LEAGUE_ELEVATOR_TO_BERTHA_ROOM`, keyed `region:bank:map:id`.
 */
internal val PokemonLeagueElevatorToBerthaRoomScripts: Map<String, Script> =
    mapOf(
        "3:0:178:1" to PokemonLeagueElevatorToBerthaRoom_OnTransition,
        "3:0:178:2" to PokemonLeagueElevatorToBerthaRoom_DisablePlatformLift,
        "3:0:178:3" to PokemonLeagueElevatorToBerthaRoom_CoordEvent_PlatformLift,
    )
