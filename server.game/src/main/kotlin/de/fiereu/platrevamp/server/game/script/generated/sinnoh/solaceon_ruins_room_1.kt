package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SolaceonRuinsRoom1_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_SOLACEON_RUINS
 * End
 * ```
 */
internal object SolaceonRuinsRoom1_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SolaceonRuinsRoom1_OnTransition")
}

/**
 * Not ported yet. Decomp `SolaceonRuinsRoom1_Inscription`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * MessageUnown SolaceonRuinsRoom1_Text_Directions
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object SolaceonRuinsRoom1_Inscription : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SolaceonRuinsRoom1_Inscription")
}

/** Script ids on `MAP_HEADER_SOLACEON_RUINS_ROOM_1`, keyed `region:bank:map:id`. */
internal val SolaceonRuinsRoom1Scripts: Map<String, Script> =
    mapOf(
        "3:0:226:1" to SolaceonRuinsRoom1_OnTransition,
        "3:0:226:2" to SolaceonRuinsRoom1_Inscription,
    )
