package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route218GateToJubilifeCity
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object Route218GateToJubilifeCity_Policeman : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(Route218GateToJubilifeCity.GreatFishingHole)
}

/**
 * Not ported yet. Decomp `Route218GateToJubilifeCity_Fisherman`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * SetVar VAR_0x8004, ITEM_OLD_ROD
 * BufferItemName 0, VAR_0x8004
 * GoToIfSet FLAG_RECEIVED_OLD_ROD, Route218GateToJubilifeCity_DidYouNeedTips
 * Message Route218GateToJubilifeCity_Text_OldRodGoodRight
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, Route218GateToJubilifeCity_AcceptOldRod
 * GoToIfEq VAR_RESULT, MENU_NO, Route218GateToJubilifeCity_RefuseOldRod
 * End
 * ```
 */
internal object Route218GateToJubilifeCity_Fisherman : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route218GateToJubilifeCity_Fisherman")
}

/** Script ids on `MAP_HEADER_ROUTE_218_GATE_TO_JUBILIFE_CITY`, keyed `region:bank:map:id`. */
internal val Route218GateToJubilifeCityScripts: Map<String, Script> =
    mapOf(
        "3:1:133:1" to Route218GateToJubilifeCity_Policeman,
        "3:1:133:2" to Route218GateToJubilifeCity_Fisherman,
    )
