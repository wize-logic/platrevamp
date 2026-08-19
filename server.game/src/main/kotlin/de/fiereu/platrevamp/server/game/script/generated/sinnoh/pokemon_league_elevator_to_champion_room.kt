package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object PokemonLeagueElevatorToChampionRoom_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object PokemonLeagueElevatorToChampionRoom_DisablePlatformLift : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object PokemonLeagueElevatorToChampionRoom_CoordEvent_PlatformLift : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal val PokemonLeagueElevatorToChampionRoomScripts: Map<String, Script> =
    mapOf(
        "3:0:184:1" to PokemonLeagueElevatorToChampionRoom_OnTransition,
        "3:0:184:2" to PokemonLeagueElevatorToChampionRoom_DisablePlatformLift,
        "3:0:184:3" to PokemonLeagueElevatorToChampionRoom_CoordEvent_PlatformLift,
    )
