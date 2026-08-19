package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SolaceonRuinsRoom2_Hiker`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_SOLACEON_RUINS_ROOM_2_GREEN_SHARD, SolaceonRuinsRoom2_IveFinallyGotDefog
 * GoToIfSet FLAG_DID_NOT_LOAN_HM_DEFOG, SolaceonRuinsRoom2_AskLoanHMDefog
 * CheckItem ITEM_HM05, 1, VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, SolaceonRuinsRoom2_PlayerHasHMDefog
 * Message SolaceonRuinsRoom2_Text_HMDefogInRuins
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object SolaceonRuinsRoom2_Hiker : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SolaceonRuinsRoom2_Hiker")
}

/** Script ids on `MAP_HEADER_SOLACEON_RUINS_ROOM_2`, keyed `region:bank:map:id`. */
internal val SolaceonRuinsRoom2Scripts: Map<String, Script> =
    mapOf(
        "3:0:229:1" to SolaceonRuinsRoom2_Hiker,
    )
