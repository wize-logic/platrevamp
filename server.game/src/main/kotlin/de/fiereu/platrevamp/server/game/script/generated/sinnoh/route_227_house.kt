package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route227House_ExpertF`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message Route227House_Text_RestUp
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, Route227House_RestUp
 * GoToIfEq VAR_RESULT, MENU_NO, Route227House_IsThatRight
 * End
 * ```
 */
internal object Route227House_ExpertF : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route227House_ExpertF")
}

/** Script ids on `MAP_HEADER_ROUTE_227_HOUSE`, keyed `region:bank:map:id`. */
internal val Route227HouseScripts: Map<String, Script> =
    mapOf(
        "3:1:244:1" to Route227House_ExpertF,
    )
