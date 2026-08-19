package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `PokemonLeagueNorthPokecenter2F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object PokemonLeagueNorthPokecenter2F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PokemonLeagueNorthPokecenter2F_Dummy1")
}

/** Script ids on `MAP_HEADER_POKEMON_LEAGUE_NORTH_POKECENTER_2F`, keyed `region:bank:map:id`. */
internal val PokemonLeagueNorthPokecenter2fScripts: Map<String, Script> =
    mapOf(
        "3:1:239:1" to PokemonLeagueNorthPokecenter2F_Dummy1,
    )
