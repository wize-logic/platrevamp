package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `StarkMountainRoom3_OnTransition`:
 * ```
 * SetVar VAR_MAP_LOCAL_0x00, VAR_STARK_MOUNTAIN_ROOM_3_STATE
 * CallIfGe VAR_STARK_MOUNTAIN_ROOM_3_STATE, 1, StarkMountainRoom3_HideBuck
 * Call StarkMountainRoom3_TryHideHeatran
 * End
 * ```
 */
internal object StarkMountainRoom3_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port StarkMountainRoom3_OnTransition")
}

/**
 * Not ported yet. Decomp `StarkMountainRoom3_OnLoad`:
 * ```
 * GoToIfSet FLAG_MAP_LOCAL_REMOVE_OBJECT, StarkMountainRoom3_RemoveHeatran
 * End
 * ```
 */
internal object StarkMountainRoom3_OnLoad : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port StarkMountainRoom3_OnLoad")
}

/**
 * Not ported yet. Decomp `StarkMountainRoom3_Buck_Unused`:
 * ```
 * BufferPlayerName 1
 * NPCMessage StarkMountainRoom3_Text_ThatWasWicked
 * End
 * ```
 */
internal object StarkMountainRoom3_Buck_Unused : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port StarkMountainRoom3_Buck_Unused")
}

/**
 * Not ported yet. Decomp `StarkMountainRoom3_Heatran`:
 * ```
 * LockAll
 * PlaySE SE_CONFIRM_sseq_3
 * WaitSE SE_CONFIRM_sseq_3
 * CallIfUnset FLAG_BATTLED_STARK_MOUNTAIN_ROOM_3_HEATRAN, StarkMountainRoom3_SetFlagBattledHeatran
 * SetVar VAR_STARK_MOUNTAIN_ROOM_3_STATE, 2
 * PlayCry SPECIES_HEATRAN
 * Message StarkMountainRoom3_Text_HeatranCry
 * CloseMessage
 * SetFlag FLAG_MAP_LOCAL_REMOVE_OBJECT
 * StartLegendaryBattle SPECIES_HEATRAN, 50
 * ClearFlag FLAG_MAP_LOCAL_REMOVE_OBJECT
 * CheckWonBattle VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, StarkMountainRoom3_LostBattle
 * CheckLostBattle VAR_RESULT
 * CallIfEq VAR_RESULT, FALSE, StarkMountainRoom3_UnlockVSSeekerLvl5
 * CheckDidNotCapture VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, StarkMountainRoom3_HeatranDisappeared
 * GoTo StarkMountainRoom3_CaughtHeatran
 * End
 * ```
 */
internal object StarkMountainRoom3_Heatran : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port StarkMountainRoom3_Heatran")
}

/**
 * Not ported yet. Decomp `StarkMountainRoom3_OnFrame_Charon`:
 * ```
 * LockAll
 * Message StarkMountainRoom3_Text_MagmaStoneWillBeMine
 * CloseMessage
 * WaitSE SE_CONFIRM_sseq_3
 * PlaySE SEQ_SE_DP_FW089_sseq
 * ScrCmd_29F 0
 * StopSE SEQ_SE_DP_FW089_sseq
 * ApplyMovement LOCALID_BUCK, StarkMountainRoom3_Movement_BuckWalkNorth
 * ApplyMovement LOCALID_PLAYER, StarkMountainRoom3_Movement_PlayerWalkNorth
 * WaitMovement
 * ApplyMovement LOCALID_BUCK, StarkMountainRoom3_Movement_BuckWalkOnSpotNorth
 * WaitMovement
 * Message StarkMountainRoom3_Text_WhatsGoingOnHere
 * CloseMessage
 * ApplyMovement LOCALID_CHARON, StarkMountainRoom3_Movement_CharonGrabMagmaStone
 * WaitMovement
 * RemoveObject LOCALID_MAGMA_STONE
 * Message StarkMountainRoom3_Text_BossOfRebornGalactic
 * Message StarkMountainRoom3_Text_GoGoGo
 * PlayCry SPECIES_CROAGUNK
 * WaitCry
 * CloseMessage
 * ClearFlag FLAG_HIDE_STARK_MOUNTAIN_ROOM_3_CROAGUNK
 * AddObject LOCALID_CROAGUNK
 * ApplyMovement LOCALID_CROAGUNK, StarkMountainRoom3_Movement_CroagunkStealMagmaStone
 * WaitMovement
 * ApplyMovement LOCALID_CHARON, StarkMountainRoom3_Movement_CharonLookAround
 * ApplyMovement LOCALID_GRUNT_M_1, StarkMountainRoom3_Movement_GruntM1WalkOnSpotEast
 * ApplyMovement LOCALID_GRUNT_M_2, StarkMountainRoom3_Movement_GruntM2WalkOnSpotEast
 * WaitMovement
 * Message StarkMountainRoom3_Text_NoTheMagmaStone
 * CloseMessage
 * WaitTime 15, VAR_RESULT
 * Message StarkMountainRoom3_Text_ExcellentWorkCroagunk
 * CloseMessage
 * RemoveObject LOCALID_CROAGUNK
 * RemoveObject LOCALID_ROCK_SMASH_LOOKER
 * ClearFlag FLAG_HIDE_STARK_MOUNTAIN_ROOM_3_LOOKER
 * AddObject LOCALID_LOOKER
 * Common_SetLookerBGM
 * Message StarkMountainRoom3_Text_DisguisingWasNotEasy
 * CloseMessage
 * ApplyMovement LOCALID_LOOKER, StarkMountainRoom3_Movement_LookerWalkToCharon
 * ApplyMovement LOCALID_GRUNT_M_1, StarkMountainRoom3_Movement_GruntM1WatchLookerWalkToCharon
 * ApplyMovement LOCALID_GRUNT_M_2, StarkMountainRoom3_Movement_GruntM2WatchLookerWalkToCharon
 * WaitMovement
 * Message StarkMountainRoom3_Text_RequestCooperation
 * CloseMessage
 * ApplyMovement LOCALID_GRUNT_M_1, StarkMountainRoom3_Movement_GruntM1FaceGruntM2
 * WaitMovement
 * Message StarkMountainRoom3_Text_ItsThePolice
 * ApplyMovement LOCALID_GRUNT_M_2, StarkMountainRoom3_Movement_GruntM2FaceGruntM1
 * WaitMovement
 * Message StarkMountainRoom3_Text_OneThingToBeDone
 * CloseMessage
 * WaitTime 15, VAR_RESULT
 * ApplyMovement LOCALID_GRUNT_M_1, StarkMountainRoom3_Movement_GruntM1WalkOnSpotFastEast
 * ApplyMovement LOCALID_GRUNT_M_2, StarkMountainRoom3_Movement_GruntM2WalkOnSpotFastWest
 * WaitMovement
 * Message StarkMountainRoom3_Text_RunAway
 * … 49 more
 * ```
 */
internal object StarkMountainRoom3_OnFrame_Charon : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port StarkMountainRoom3_OnFrame_Charon")
}

/** Script ids on `MAP_HEADER_STARK_MOUNTAIN_ROOM_3`, keyed `region:bank:map:id`. */
internal val StarkMountainRoom3Scripts: Map<String, Script> =
    mapOf(
        "3:1:9:1" to StarkMountainRoom3_OnTransition,
        "3:1:9:2" to StarkMountainRoom3_OnLoad,
        "3:1:9:3" to StarkMountainRoom3_Buck_Unused,
        "3:1:9:4" to StarkMountainRoom3_Heatran,
        "3:1:9:5" to StarkMountainRoom3_OnFrame_Charon,
    )
