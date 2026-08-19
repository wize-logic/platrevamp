package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `StarkMountainOutside_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_STARK_MOUNTAIN_EXTERIOR
 * End
 * ```
 */
internal object StarkMountainOutside_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port StarkMountainOutside_OnTransition")
}

/**
 * Not ported yet. Decomp `StarkMountainOutside_SignboardStarkMountain`:
 * ```
 * ShowLandmarkSign StarkMountainOutside_Text_SignStarkMountain
 * End
 * ```
 */
internal object StarkMountainOutside_SignboardStarkMountain : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port StarkMountainOutside_SignboardStarkMountain")
}

/**
 * Not ported yet. Decomp `StarkMountainOutside_CoordEvent_Grunts`:
 * ```
 * LockAll
 * ApplyMovement LOCALID_GRUNT_M_1, StarkMountainOutside_Movement_GruntM1Enter
 * ApplyMovement LOCALID_GRUNT_M_2, StarkMountainOutside_Movement_GruntM2Enter
 * WaitMovement
 * Message StarkMountainOutside_Text_LetsDoThis
 * CloseMessage
 * ApplyMovement LOCALID_GRUNT_M_1, StarkMountainOutside_Movement_GruntM1WalkToEntrance
 * ApplyMovement LOCALID_GRUNT_M_2, StarkMountainOutside_Movement_GruntM2WalkToEntrance
 * WaitMovement
 * ApplyMovement LOCALID_GRUNT_M_2, StarkMountainOutside_Movement_GruntM2WalkOnSpotEast
 * WaitMovement
 * Message StarkMountainOutside_Text_CanHeReplaceCyrus
 * CloseMessage
 * ApplyMovement LOCALID_GRUNT_M_1, StarkMountainOutside_Movement_GruntM1WalkOnSpotWestNorth
 * WaitMovement
 * Message StarkMountainOutside_Text_GoodTimeToBeDone
 * CloseMessage
 * ApplyMovement LOCALID_GRUNT_M_1, StarkMountainOutside_Movement_GruntM1EnterStarkMountain
 * ApplyMovement LOCALID_GRUNT_M_2, StarkMountainOutside_Movement_GruntM2EnterStarkMountain
 * WaitMovement
 * PlaySE SEQ_SE_DP_KAIDAN2_sseq
 * RemoveObject LOCALID_GRUNT_M_1
 * RemoveObject LOCALID_GRUNT_M_2
 * WaitSE SEQ_SE_DP_KAIDAN2_sseq
 * SetVar VAR_STARK_MOUNTAIN_OUTSIDE_STATE, 1
 * ReleaseAll
 * End
 * ```
 */
internal object StarkMountainOutside_CoordEvent_Grunts : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port StarkMountainOutside_CoordEvent_Grunts")
}

/**
 * Not ported yet. Decomp `StarkMountainOutside_OnFrame_LookerBuck`:
 * ```
 * LockAll
 * Message StarkMountainOutside_Text_InhaledVolcanicAsh
 * CloseMessage
 * WaitTime 15, VAR_RESULT
 * Message StarkMountainOutside_Text_MagmaStone
 * ApplyMovement LOCALID_BUCK, StarkMountainOutside_Movement_BuckWalkOnSpotEast
 * WaitMovement
 * Message StarkMountainOutside_Text_IllPutItBack
 * CloseMessage
 * ApplyMovement LOCALID_BUCK, StarkMountainOutside_Movement_BuckEnterStarkMountain
 * WaitMovement
 * ApplyMovement LOCALID_LOOKER, StarkMountainOutside_Movement_LookerWalkOnSpotWestSouth
 * WaitMovement
 * BufferPlayerName 0
 * Message StarkMountainOutside_Text_WorkIsFinished
 * CloseMessage
 * WaitTime 15, VAR_RESULT
 * ApplyMovement LOCALID_BUCK, StarkMountainOutside_Movement_BuckExitStarkMountain
 * ApplyMovement LOCALID_LOOKER, StarkMountainOutside_Movement_LookerWalkOnSpotWest
 * WaitMovement
 * BufferPlayerName 0
 * Message StarkMountainOutside_Text_SwingByMyPlace
 * CloseMessage
 * ApplyMovement LOCALID_BUCK, StarkMountainOutside_Movement_BuckLeave
 * ApplyMovement LOCALID_PLAYER, StarkMountainOutside_Movement_PlayerWalkOnSpotWest
 * WaitMovement
 * RemoveObject LOCALID_BUCK
 * ApplyMovement LOCALID_LOOKER, StarkMountainOutside_Movement_LookerWalkOnSpotSouth
 * ApplyMovement LOCALID_PLAYER, StarkMountainOutside_Movement_PlayerWalkOnSpotNorth
 * WaitMovement
 * BufferPlayerName 0
 * Message StarkMountainOutside_Text_FarewellMyFriend
 * CloseMessage
 * FadeScreenOut
 * WaitFadeScreen
 * RemoveObject LOCALID_LOOKER
 * FadeScreenIn
 * WaitFadeScreen
 * SetVar VAR_STARK_MOUNTAIN_OUTSIDE_STATE, 3
 * ReleaseAll
 * End
 * ```
 */
internal object StarkMountainOutside_OnFrame_LookerBuck : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port StarkMountainOutside_OnFrame_LookerBuck")
}

/** Script ids on `MAP_HEADER_STARK_MOUNTAIN_OUTSIDE`, keyed `region:bank:map:id`. */
internal val StarkMountainOutsideScripts: Map<String, Script> =
    mapOf(
        "3:1:6:1" to StarkMountainOutside_OnTransition,
        "3:1:6:2" to StarkMountainOutside_SignboardStarkMountain,
        "3:1:6:3" to StarkMountainOutside_CoordEvent_Grunts,
        "3:1:6:4" to StarkMountainOutside_OnFrame_LookerBuck,
    )
