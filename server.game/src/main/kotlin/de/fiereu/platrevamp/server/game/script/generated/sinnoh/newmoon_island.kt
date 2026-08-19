package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `NewmoonIsland_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_NEWMOON_ISLAND
 * EnableHiddenLocation HIDDEN_LOCATION_NEWMOON_ISLAND
 * ClearFlag FLAG_HIDE_NEWMOON_ISLAND_SAILOR
 * CallIfUnset FLAG_CAUGHT_DARKRAI, NewmoonIsland_TryHideSailor
 * End
 * ```
 */
internal object NewmoonIsland_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port NewmoonIsland_OnTransition")
}

/**
 * Not ported yet. Decomp `NewmoonIsland_Sailor`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GetPlayerDir VAR_0x8004
 * Message NewmoonIsland_Text_SailBackToCanalave
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, NewmoonIsland_TakeShipToCanalave
 * GoTo NewmoonIsland_AllRightThen
 * ```
 */
internal object NewmoonIsland_Sailor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port NewmoonIsland_Sailor")
}

/** Script ids on `MAP_HEADER_NEWMOON_ISLAND`, keyed `region:bank:map:id`. */
internal val NewmoonIslandScripts: Map<String, Script> =
    mapOf(
        "3:1:64:1" to NewmoonIsland_OnTransition,
        "3:1:64:2" to NewmoonIsland_Sailor,
    )
