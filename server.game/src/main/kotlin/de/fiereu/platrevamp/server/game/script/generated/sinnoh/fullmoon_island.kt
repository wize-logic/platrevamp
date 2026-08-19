package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `FullmoonIsland_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_FULLMOON_ISLAND
 * EnableHiddenLocation HIDDEN_LOCATION_FULLMOON_ISLAND
 * End
 * ```
 */
internal object FullmoonIsland_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FullmoonIsland_OnTransition")
}

/**
 * Not ported yet. Decomp `FullmoonIsland_Sailor`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GetPlayerDir VAR_0x8004
 * CheckItem ITEM_LUNAR_WING, 1, VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, FullmoonIsland_ThatsTheLunarWing
 * Message FullmoonIsland_Text_SailBackToCanalave
 * ShowYesNoMenu VAR_RESULT
 * CloseMessage
 * GoToIfEq VAR_RESULT, MENU_YES, FullmoonIsland_TakeShipToCanalave
 * GoTo FullmoonIsland_AllRightThen
 * ```
 */
internal object FullmoonIsland_Sailor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FullmoonIsland_Sailor")
}

/** Script ids on `MAP_HEADER_FULLMOON_ISLAND`, keyed `region:bank:map:id`. */
internal val FullmoonIslandScripts: Map<String, Script> =
    mapOf(
        "3:1:4:1" to FullmoonIsland_OnTransition,
        "3:1:4:2" to FullmoonIsland_Sailor,
    )
