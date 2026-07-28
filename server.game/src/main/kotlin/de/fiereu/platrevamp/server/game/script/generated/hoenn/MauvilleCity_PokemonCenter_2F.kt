package de.fiereu.platrevamp.server.game.script.generated.hoenn

import de.fiereu.platrevamp.dialog.generated.hoenn.MauvilleCity_PokemonCenter_2F
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object MauvilleCity_PokemonCenter_2F_EventScript_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(MauvilleCity_PokemonCenter_2F.Youngster)
}

internal val MauvilleCity_PokemonCenter_2FScripts: Map<String, Script> =
    mapOf(
        "MauvilleCity_PokemonCenter_2F_EventScript_Youngster" to
            MauvilleCity_PokemonCenter_2F_EventScript_Youngster,
    )
