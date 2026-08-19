package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.common.enums.Region
import de.fiereu.platrevamp.dialog.generated.sinnoh.PokemonLeague
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/** Indoor League map ids, bank 0. Header numbers match `map_headers.txt` minus one. */
internal object PokemonLeagueMaps {
  val REGION = Region.SINNOH.wireValue.toInt()
  const val BANK = 0
  const val HALLWAY = 186
  const val HALL_OF_FAME = 187
}

/**
 * Not ported yet. Decomp `PokemonLeague_ArrowSignpostPokemonleague`:
 * ```
 * ShowArrowSign PokemonLeague_Text_PokemonLeagueAhead
 * End
 * ```
 */
internal object PokemonLeague_ArrowSignpostPokemonleague : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port PokemonLeague_ArrowSignpostPokemonleague")
}

/**
 * Not ported yet. Decomp `PokemonLeague_SignboardVictoryRoad`:
 * ```
 * ShowLandmarkSign PokemonLeague_Text_VictoryRoadAhead
 * End
 * ```
 */
internal object PokemonLeague_SignboardVictoryRoad : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PokemonLeague_SignboardVictoryRoad")
}

internal object PokemonLeague_Statue : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(PokemonLeague.PinnacleOfTrainerdom)
}

/** Script ids on `MAP_HEADER_POKEMON_LEAGUE`, keyed `region:bank:map:id`. */
internal val PokemonLeagueScripts: Map<String, Script> =
    mapOf(
        "3:0:172:1" to PokemonLeague_ArrowSignpostPokemonleague,
        "3:0:172:2" to PokemonLeague_SignboardVictoryRoad,
        "3:0:172:3" to PokemonLeague_Statue,
    )
