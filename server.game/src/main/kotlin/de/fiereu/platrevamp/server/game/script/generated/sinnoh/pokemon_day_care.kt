package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.PokemonDayCare
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `PokemonDayCare_OnTransition`:
 * ```
 * CallIfSet FLAG_STORED_POKEMON_AT_DAY_CARE, PokemonDayCare_ShowGymGuide
 * End
 * ```
 */
internal object PokemonDayCare_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PokemonDayCare_OnTransition")
}

/**
 * Not ported yet. Decomp `PokemonDayCare_GymGuide`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * CheckPoketchAppRegistered POKETCH_APPID_DAYCARECHECKER, VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, PokemonDayCare_CheckOnDayCarePokemon
 * Message PokemonDayCare_Text_SharePoketchApp
 * SetVar VAR_0x8004, POKETCH_APPID_DAYCARECHECKER
 * Common_GivePoketchApp
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object PokemonDayCare_GymGuide : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PokemonDayCare_GymGuide")
}

internal object PokemonDayCare_BgSign : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(PokemonDayCare.PokemonGrowsWithYou)
}

/** Script ids on `MAP_HEADER_POKEMON_DAY_CARE`, keyed `region:bank:map:id`. */
internal val PokemonDayCareScripts: Map<String, Script> =
    mapOf(
        "3:1:181:1" to PokemonDayCare_OnTransition,
        "3:1:181:2" to PokemonDayCare_GymGuide,
        "3:1:181:3" to PokemonDayCare_BgSign,
    )
