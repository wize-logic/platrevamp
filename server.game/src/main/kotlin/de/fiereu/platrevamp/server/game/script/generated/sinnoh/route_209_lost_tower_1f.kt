package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route209LostTower1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route209LostTower1F_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_LOST_TOWER
 * End
 * ```
 */
internal object Route209LostTower1F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route209LostTower1F_OnTransition")
}

internal object Route209LostTower1F_PokemonBreederF1 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(Route209LostTower1f.Route209LostTower1F_Text_ThisIsWhereSpiritsRest)
}

internal object Route209LostTower1F_PokemonBreederF2 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(Route209LostTower1f.Route209LostTower1F_Text_ThisIsTheLostTower)
}

/** Script ids on `MAP_HEADER_ROUTE_209_LOST_TOWER_1F`, keyed `region:bank:map:id`. */
internal val Route209LostTower1fScripts: Map<String, Script> =
    mapOf(
        "3:1:101:1" to Route209LostTower1F_OnTransition,
        "3:1:101:2" to Route209LostTower1F_PokemonBreederF1,
        "3:1:101:3" to Route209LostTower1F_PokemonBreederF2,
    )
