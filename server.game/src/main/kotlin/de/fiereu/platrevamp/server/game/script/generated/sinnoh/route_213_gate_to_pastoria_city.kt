package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route213GateToPastoriaCity
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object Route213GateToPastoriaCity_PokefanM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(Route213GateToPastoriaCity.FootprintsInSand)
}

/**
 * Not ported yet. Decomp `Route213GateToPastoriaCity_SchoolKidF`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message Route213GateToPastoriaCity_Text_DoYouKnowBattleFrontier
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, Route213GateToPastoriaCity_YouDontKnow
 * Message Route213GateToPastoriaCity_Text_YouKnow
 * GoTo Route213GateToPastoriaCity_SchoolKidFEnd
 * End
 * ```
 */
internal object Route213GateToPastoriaCity_SchoolKidF : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route213GateToPastoriaCity_SchoolKidF")
}

/** Script ids on `MAP_HEADER_ROUTE_213_GATE_TO_PASTORIA_CITY`, keyed `region:bank:map:id`. */
internal val Route213GateToPastoriaCityScripts: Map<String, Script> =
    mapOf(
        "3:1:118:1" to Route213GateToPastoriaCity_PokefanM,
        "3:1:118:2" to Route213GateToPastoriaCity_SchoolKidF,
    )
