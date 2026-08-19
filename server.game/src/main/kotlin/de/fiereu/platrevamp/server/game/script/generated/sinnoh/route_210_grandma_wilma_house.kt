package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route210GrandmaWilmaHouse_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_DRAGON_MASTERS_HOUSE
 * End
 * ```
 */
internal object Route210GrandmaWilmaHouse_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route210GrandmaWilmaHouse_OnTransition")
}

/**
 * Not ported yet. Decomp `Route210GrandmaWilmaHouse_Wilma`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_TALKED_TO_ROUTE_210_GRANDMA_WILMA, Route210GrandmaWilmaHouse_AskTeachDracoMeteor
 * SetFlag FLAG_TALKED_TO_ROUTE_210_GRANDMA_WILMA
 * Message Route210GrandmaWilmaHouse_Text_ImWilmaTeachDracoMeteor
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, Route210GrandmaWilmaHouse_DoComeBack
 * GoTo Route210GrandmaWilmaHouse_CheckCanAnyMonLearn
 * ```
 */
internal object Route210GrandmaWilmaHouse_Wilma : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route210GrandmaWilmaHouse_Wilma")
}

/** Script ids on `MAP_HEADER_ROUTE_210_GRANDMA_WILMA_HOUSE`, keyed `region:bank:map:id`. */
internal val Route210GrandmaWilmaHouseScripts: Map<String, Script> =
    mapOf(
        "3:1:108:1" to Route210GrandmaWilmaHouse_OnTransition,
        "3:1:108:2" to Route210GrandmaWilmaHouse_Wilma,
    )
