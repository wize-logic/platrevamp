package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `StarkMountainOutside_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_STARK_MOUNTAIN_INTERIOR
 * SetFlag FLAG_HIDE_ROUTE_227_BUCK
 * End
 * ```
 */
internal object StarkMountainRoom1_StarkMountainOutside_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port StarkMountainOutside_OnTransition")
}

/**
 * Not ported yet. Decomp `StarkMountainOutside_OnFrame_TeamGalactic`:
 * ```
 * LockAll
 * ApplyMovement LOCALID_MARS, StarkMountainRoom1_Movement_MarsWalkOnSpotSouth
 * WaitMovement
 * Message StarkMountainRoom1_Text_IllMakeYouTalk
 * CloseMessage
 * ApplyMovement LOCALID_MARS, StarkMountainRoom1_Movement_MarsWalkSouth
 * WaitMovement
 * StartTrainerBattle TRAINER_COMMANDER_MARS_STARK_MOUNTAIN
 * CheckWonBattle VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, StarkMountainRoom1_LostBattle
 * Message StarkMountainRoom1_Text_PokemonLetMeDown
 * CloseMessage
 * ApplyMovement LOCALID_MARS, StarkMountainRoom1_Movement_MarsWalkBack
 * WaitMovement
 * ApplyMovement LOCALID_JUPITER, StarkMountainRoom1_Movement_JupiterWalkOnSpotWestSouth
 * WaitMovement
 * Message StarkMountainRoom1_Text_IllGoUpNext
 * CloseMessage
 * ApplyMovement LOCALID_JUPITER, StarkMountainRoom1_Movement_JupiterWalkSouth
 * WaitMovement
 * StartTrainerBattle TRAINER_COMMANDER_JUPITER_STARK_MOUNTAIN
 * CheckWonBattle VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, StarkMountainRoom1_LostBattle
 * Message StarkMountainRoom1_Text_HowDareYou
 * CloseMessage
 * WaitTime 15, VAR_RESULT
 * ApplyMovement LOCALID_MARS, StarkMountainRoom1_Movement_MarsExclamationMark
 * ApplyMovement LOCALID_JUPITER, StarkMountainRoom1_Movement_JupiterFaceMars
 * WaitMovement
 * Message StarkMountainRoom1_Text_ThatsItForMe
 * ApplyMovement LOCALID_JUPITER, StarkMountainRoom1_Movement_JupiterWalkOnSpotNorth
 * WaitMovement
 * Message StarkMountainRoom1_Text_ImQuittingToo
 * CloseMessage
 * ApplyMovement LOCALID_MARS, StarkMountainRoom1_Movement_MarsWalkOnSpotNorthSouth
 * WaitMovement
 * Message StarkMountainRoom1_Text_BackToOrdinaryGirls
 * CloseMessage
 * ApplyMovement LOCALID_MARS, StarkMountainRoom1_Movement_MarsLeave
 * ApplyMovement LOCALID_PLAYER, StarkMountainRoom1_Movement_PlayerMoveAside
 * WaitMovement
 * PlaySE SEQ_SE_DP_KAIDAN2_sseq
 * WaitSE SEQ_SE_DP_KAIDAN2_sseq
 * ApplyMovement LOCALID_JUPITER, StarkMountainRoom1_Movement_JupiterWalkOnSpotEast
 * WaitMovement
 * Message StarkMountainRoom1_Text_NotOrdinaryGirl
 * CloseMessage
 * ApplyMovement LOCALID_JUPITER, StarkMountainRoom1_Movement_JupiterLeave
 * WaitMovement
 * PlaySE SEQ_SE_DP_KAIDAN2_sseq
 * WaitSE SEQ_SE_DP_KAIDAN2_sseq
 * ApplyMovement LOCALID_CHARON, StarkMountainRoom1_Movement_CharonWalkOnSpotSouth
 * ApplyMovement LOCALID_PLAYER, StarkMountainRoom1_Movement_PlayerWalkOnSpotNorth
 * WaitMovement
 * Message StarkMountainRoom1_Text_ImpressionableAndImpetuous
 * Message StarkMountainRoom1_Text_OffToCollectMagmaStone
 * CloseMessage
 * ApplyMovement LOCALID_CHARON, StarkMountainRoom1_Movement_CharonLeave
 * ApplyMovement LOCALID_GRUNT_M_1, StarkMountainRoom1_Movement_GruntM1Leave
 * ApplyMovement LOCALID_GRUNT_M_2, StarkMountainRoom1_Movement_GruntM2Leave
 * … 9 more
 * ```
 */
internal object StarkMountainOutside_OnFrame_TeamGalactic : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port StarkMountainOutside_OnFrame_TeamGalactic")
}

/** Script ids on `MAP_HEADER_STARK_MOUNTAIN_ROOM_1`, keyed `region:bank:map:id`. */
internal val StarkMountainRoom1Scripts: Map<String, Script> =
    mapOf(
        "3:1:7:1" to StarkMountainRoom1_StarkMountainOutside_OnTransition,
        "3:1:7:2" to StarkMountainOutside_OnFrame_TeamGalactic,
    )
