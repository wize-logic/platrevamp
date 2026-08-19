package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `IronIsland_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_IRON_ISLAND_EXTERIOR
 * End
 * ```
 */
internal object IronIsland_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IronIsland_OnTransition")
}

/**
 * Not ported yet. Decomp `IronIsland_Sailor`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GetPlayerDir VAR_0x8004
 * FacePlayer
 * Message IronIsland_Text_WantToSailSomewhere
 * ShowYesNoMenu VAR_RESULT
 * CloseMessage
 * GoToIfEq VAR_RESULT, MENU_YES, IronIsland_TakeShipToCanalave
 * GoTo IronIsland_TellWheneverSetSail
 * ```
 */
internal object IronIsland_Sailor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IronIsland_Sailor")
}

/**
 * Not ported yet. Decomp `IronIsland_Riley`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * BufferPlayerName 0
 * Message IronIsland_Text_ImRileyHeresAGift
 * SetVar VAR_0x8004, ITEM_HM04
 * SetVar VAR_0x8005, 1
 * Common_GiveItemQuantity
 * CheckBadgeAcquired BADGE_ID_MINE, VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, IronIsland_YouNeedMineBadge
 * GoTo IronIsland_YouCanJoinMeInside
 * End
 * ```
 */
internal object IronIsland_Riley : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IronIsland_Riley")
}

/** Script ids on `MAP_HEADER_IRON_ISLAND`, keyed `region:bank:map:id`. */
internal val IronIslandScripts: Map<String, Script> =
    mapOf(
        "3:1:32:1" to IronIsland_OnTransition,
        "3:1:32:2" to IronIsland_Sailor,
        "3:1:32:3" to IronIsland_Riley,
    )
