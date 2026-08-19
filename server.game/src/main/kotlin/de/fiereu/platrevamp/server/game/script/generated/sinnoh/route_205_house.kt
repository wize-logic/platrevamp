package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route205House
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route205House_PokefanF`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message Route205House_Text_RestAWhile
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, Route205House_Rest
 * GoToIfEq VAR_RESULT, MENU_NO, Route205House_DontPushYourself
 * End
 * ```
 */
internal object Route205House_PokefanF : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route205House_PokefanF")
}

internal object Route205House_BugCatcher : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route205House.RepelsAreUseful)
}

/** Script ids on `MAP_HEADER_ROUTE_205_HOUSE`, keyed `region:bank:map:id`. */
internal val Route205HouseScripts: Map<String, Script> =
    mapOf(
        "3:1:92:1" to Route205House_PokefanF,
        "3:1:92:2" to Route205House_BugCatcher,
    )
