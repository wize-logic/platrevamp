package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object PokemonLeagueElevatorToFlintRoom_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object PokemonLeagueElevatorToFlintRoom_DisablePlatformLift : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object PokemonLeagueElevatorToFlintRoom_CoordEvent_PlatformLift : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal val PokemonLeagueElevatorToFlintRoomScripts: Map<String, Script> =
    mapOf(
        "3:0:180:1" to PokemonLeagueElevatorToFlintRoom_OnTransition,
        "3:0:180:2" to PokemonLeagueElevatorToFlintRoom_DisablePlatformLift,
        "3:0:180:3" to PokemonLeagueElevatorToFlintRoom_CoordEvent_PlatformLift,
    )
