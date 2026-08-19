package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `PokemonLeagueSouthPokecenter2F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object PokemonLeagueSouthPokecenter2F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PokemonLeagueSouthPokecenter2F_Dummy1")
}

/** Script ids on `MAP_HEADER_POKEMON_LEAGUE_SOUTH_POKECENTER_2F`, keyed `region:bank:map:id`. */
internal val PokemonLeagueSouthPokecenter2fScripts: Map<String, Script> =
    mapOf(
        "3:0:174:1" to PokemonLeagueSouthPokecenter2F_Dummy1,
    )
