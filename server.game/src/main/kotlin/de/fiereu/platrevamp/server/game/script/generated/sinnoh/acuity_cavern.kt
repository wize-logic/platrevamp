package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `AcuityCavern_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_ACUITY_CAVERN
 * End
 * ```
 */
internal object AcuityCavern_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AcuityCavern_OnTransition")
}

/**
 * Not ported yet. Decomp `AcuityCavern_OnLoad`:
 * ```
 * GoToIfSet FLAG_MAP_LOCAL_REMOVE_OBJECT, AcuityCavern_RemoveUxie
 * End
 * ```
 */
internal object AcuityCavern_OnLoad : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AcuityCavern_OnLoad")
}

/**
 * Not ported yet. Decomp `AcuityCavern_Uxie`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * PlayCry SPECIES_UXIE
 * Message AcuityCavern_Text_UxieCry
 * CloseMessage
 * SetFlag FLAG_MAP_LOCAL_REMOVE_OBJECT
 * StartLegendaryBattle SPECIES_UXIE, 50
 * ClearFlag FLAG_MAP_LOCAL_REMOVE_OBJECT
 * CheckWonBattle VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, AcuityCavern_LostBattle
 * CheckDidNotCapture VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, AcuityCavern_UxieDisappeared
 * SetFlag FLAG_CAUGHT_UXIE
 * ReleaseAll
 * End
 * ```
 */
internal object AcuityCavern_Uxie : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port AcuityCavern_Uxie")
}

/** Script ids on `MAP_HEADER_ACUITY_CAVERN`, keyed `region:bank:map:id`. */
internal val AcuityCavernScripts: Map<String, Script> =
    mapOf(
        "3:1:63:1" to AcuityCavern_OnTransition,
        "3:1:63:2" to AcuityCavern_OnLoad,
        "3:1:63:3" to AcuityCavern_Uxie,
    )
