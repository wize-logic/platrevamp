package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object PokemonLeagueElevatorToLucianRoom_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object PokemonLeagueElevatorToLucianRoom_DisablePlatformLift : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object PokemonLeagueElevatorToLucianRoom_CoordEvent_PlatformLift : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal val PokemonLeagueElevatorToLucianRoomScripts: Map<String, Script> =
    mapOf(
        "3:0:182:1" to PokemonLeagueElevatorToLucianRoom_OnTransition,
        "3:0:182:2" to PokemonLeagueElevatorToLucianRoom_DisablePlatformLift,
        "3:0:182:3" to PokemonLeagueElevatorToLucianRoom_CoordEvent_PlatformLift,
    )
