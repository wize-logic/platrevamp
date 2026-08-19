package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SolaceonRuinsRoom7_Inscription`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * MessageUnown SolaceonRuinsRoom7_Text_AllLivesTouchOtherLives
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object SolaceonRuinsRoom7_Inscription : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SolaceonRuinsRoom7_Inscription")
}

/** Script ids on `MAP_HEADER_SOLACEON_RUINS_ROOM_7`, keyed `region:bank:map:id`. */
internal val SolaceonRuinsRoom7Scripts: Map<String, Script> =
    mapOf(
        "3:0:240:1" to SolaceonRuinsRoom7_Inscription,
    )
