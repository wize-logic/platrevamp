package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `TwinleafTownSouthwestHouse_ExpertF`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_HAS_POKEDEX, TwinleafTownSouthwestHouse_ProfRowanGavePokedex
 * Message TwinleafTownSouthwestHouse_Text_PokemonProfessorReturned
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object TwinleafTownSouthwestHouse_ExpertF : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port TwinleafTownSouthwestHouse_ExpertF")
}

/**
 * Not ported yet. Decomp `TwinleafTownSouthwestHouse_Twin`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * BufferPlayerName 0
 * GoToIfSet FLAG_HAS_POKEDEX, TwinleafTownSouthwestHouse_CanIBeFriendsWithPokemon
 * Message TwinleafTownSouthwestHouse_Text_IWantACutePokemon
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object TwinleafTownSouthwestHouse_Twin : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port TwinleafTownSouthwestHouse_Twin")
}

/** Script ids on `MAP_HEADER_TWINLEAF_TOWN_SOUTHWEST_HOUSE`, keyed `region:bank:map:id`. */
internal val TwinleafTownSouthwestHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:161:1" to TwinleafTownSouthwestHouse_ExpertF,
        "3:1:161:2" to TwinleafTownSouthwestHouse_Twin,
    )
