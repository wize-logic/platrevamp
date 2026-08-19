package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route216House
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route216House_Hiker`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message Route216House_Text_MakeYourselfAtHome
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, Route216House_HikerRest
 * GoToIfEq VAR_RESULT, MENU_NO, Route216House_YouCanNapInBed
 * End
 * ```
 */
internal object Route216House_Hiker : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route216House_Hiker")
}

internal object Route216House_SnowpointNPCF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route216House.IDontHaveThickFat)
}

/**
 * Not ported yet. Decomp `Route216House_Bed`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * Message Route216House_Text_WantToRest
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, Route216House_RestInBed
 * GoToIfEq VAR_RESULT, MENU_NO, Route216House_DontRestInBed
 * End
 * ```
 */
internal object Route216House_Bed : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route216House_Bed")
}

/** Script ids on `MAP_HEADER_ROUTE_216_HOUSE`, keyed `region:bank:map:id`. */
internal val Route216HouseScripts: Map<String, Script> =
    mapOf(
        "3:1:128:1" to Route216House_Hiker,
        "3:1:128:2" to Route216House_SnowpointNPCF,
        "3:1:128:3" to Route216House_Bed,
    )
