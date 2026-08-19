package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SolaceonTownNortheastHouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SolaceonTownNortheastHouse_PokemonBreederF`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GetFirstNonEggInParty VAR_RESULT
 * GetPartyMonNature VAR_0x8004, VAR_RESULT
 * BufferNatureName 0, VAR_0x8004
 * Message SolaceonTownNortheastHouse_Text_YourPokemonHasThisNature
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object SolaceonTownNortheastHouse_PokemonBreederF : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port SolaceonTownNortheastHouse_PokemonBreederF")
}

internal object SolaceonTownNortheastHouse_Cowgirl : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(SolaceonTownNortheastHouse.ThisAreaHadManyPokemon)
}

/** Script ids on `MAP_HEADER_SOLACEON_TOWN_NORTHEAST_HOUSE`, keyed `region:bank:map:id`. */
internal val SolaceonTownNortheastHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:182:1" to SolaceonTownNortheastHouse_PokemonBreederF,
        "3:1:182:2" to SolaceonTownNortheastHouse_Cowgirl,
    )
