package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `NewmoonIslandForest_OnTransition`:
 * ```
 * GetNationalDexEnabled VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, FALSE, NewmoonIslandForest_HideDarkrai
 * CheckItem ITEM_MEMBER_CARD, 1, VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, FALSE, NewmoonIslandForest_HideDarkrai
 * CheckDistributionEvent DISTRIBUTION_EVENT_DARKRAI, VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, FALSE, NewmoonIslandForest_HideDarkrai
 * GoToIfSet FLAG_CAUGHT_DARKRAI, NewmoonIslandForest_HideDarkrai
 * ClearFlag FLAG_HIDE_NEWMOON_ISLAND_FOREST_DARKRAI
 * End
 * ```
 */
internal object NewmoonIslandForest_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port NewmoonIslandForest_OnTransition")
}

/**
 * Not ported yet. Decomp `NewmoonIslandForest_OnLoad`:
 * ```
 * GoToIfSet FLAG_MAP_LOCAL_REMOVE_OBJECT, NewmoonIslandForest_RemoveDarkrai
 * End
 * ```
 */
internal object NewmoonIslandForest_OnLoad : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port NewmoonIslandForest_OnLoad")
}

/**
 * Not ported yet. Decomp `NewmoonIslandForest_Darkrai`:
 * ```
 * LockAll
 * PlaySE SE_CONFIRM_sseq_3
 * WaitSE SE_CONFIRM_sseq_3
 * Message NewmoonIslandForest_Text_Ellipses
 * CloseMessage
 * SetFlag FLAG_MAP_LOCAL_REMOVE_OBJECT
 * StartLegendaryBattle SPECIES_DARKRAI, 50
 * ClearFlag FLAG_MAP_LOCAL_REMOVE_OBJECT
 * CheckWonBattle VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, NewmoonIslandForest_BlackOut
 * CheckDidNotCapture VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, NewmoonIslandForest_DidNotCatchDarkrai
 * SetFlag FLAG_CAUGHT_DARKRAI
 * ```
 */
internal object NewmoonIslandForest_Darkrai : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port NewmoonIslandForest_Darkrai")
}

/** Script ids on `MAP_HEADER_NEWMOON_ISLAND_FOREST`, keyed `region:bank:map:id`. */
internal val NewmoonIslandForestScripts: Map<String, Script> =
    mapOf(
        "3:1:65:1" to NewmoonIslandForest_OnTransition,
        "3:1:65:2" to NewmoonIslandForest_OnLoad,
        "3:1:65:3" to NewmoonIslandForest_Darkrai,
    )
