package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `PokemonLeagueSouthPokecenterB1F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object PokemonLeagueSouthPokecenterB1F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PokemonLeagueSouthPokecenterB1F_Dummy1")
}

/** Script ids on `MAP_HEADER_POKEMON_LEAGUE_SOUTH_POKECENTER_B1F`, keyed `region:bank:map:id`. */
internal val PokemonLeagueSouthPokecenterB1fScripts: Map<String, Script> =
    mapOf(
        "3:1:227:1" to PokemonLeagueSouthPokecenterB1F_Dummy1,
    )
