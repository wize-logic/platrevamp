package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * The decomp's `InitPersistedMapFeaturesForPlatformLift`. The fused client writes
 * that save id from the map header; the lift itself is engine height, not a
 * server tile.
 */
internal object PokemonLeagueElevatorToAaronRoom_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object PokemonLeagueElevatorToAaronRoom_DisablePlatformLift : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object PokemonLeagueElevatorToAaronRoom_CoordEvent_PlatformLift : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** Script ids on `MAP_HEADER_POKEMON_LEAGUE_ELEVATOR_TO_AARON_ROOM`, keyed `region:bank:map:id`. */
internal val PokemonLeagueElevatorToAaronRoomScripts: Map<String, Script> =
    mapOf(
        "3:0:176:1" to PokemonLeagueElevatorToAaronRoom_OnTransition,
        "3:0:176:2" to PokemonLeagueElevatorToAaronRoom_DisablePlatformLift,
        "3:0:176:3" to PokemonLeagueElevatorToAaronRoom_CoordEvent_PlatformLift,
    )
