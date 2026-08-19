package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `FuegoIronworksBuilding_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_FUEGO_IRONWORKS
 * End
 * ```
 */
internal object FuegoIronworksBuilding_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FuegoIronworksBuilding_OnTransition")
}

/**
 * Not ported yet. Decomp `FuegoIronworksBuilding_MrFuego`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_MR_FUEGO_ASKED_FOR_TRADE, FuegoIronworksBuilding_CheckStarPieceForTradeAgain
 * GoToIfSet FLAG_RECEIVED_FUEGO_IRONWORKS_BUILDING_STAR_PIECE, FuegoIronworksBuilding_CheckStarPieceForTrade
 * Message FuegoIronworksBuilding_Text_HeresASouvenir
 * SetVar VAR_0x8004, ITEM_STAR_PIECE
 * SetVar VAR_0x8005, 1
 * GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, FuegoIronworksBuilding_BagIsFull
 * SetFlag FLAG_RECEIVED_FUEGO_IRONWORKS_BUILDING_STAR_PIECE
 * Common_GiveItemQuantity
 * GoTo FuegoIronworksBuilding_CheckStarPieceForTrade
 * End
 * ```
 */
internal object FuegoIronworksBuilding_MrFuego : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FuegoIronworksBuilding_MrFuego")
}

/** Script ids on `MAP_HEADER_FUEGO_IRONWORKS_BUILDING`, keyed `region:bank:map:id`. */
internal val FuegoIronworksBuildingScripts: Map<String, Script> =
    mapOf(
        "3:0:205:1" to FuegoIronworksBuilding_OnTransition,
        "3:0:205:2" to FuegoIronworksBuilding_MrFuego,
    )
