package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `PokemonLeagueNorthPokecenterB1F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object PokemonLeagueNorthPokecenterB1F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PokemonLeagueNorthPokecenterB1F_Dummy1")
}

/** Script ids on `MAP_HEADER_POKEMON_LEAGUE_NORTH_POKECENTER_B1F`, keyed `region:bank:map:id`. */
internal val PokemonLeagueNorthPokecenterB1fScripts: Map<String, Script> =
    mapOf(
        "3:1:240:1" to PokemonLeagueNorthPokecenterB1F_Dummy1,
    )
