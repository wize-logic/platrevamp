package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route227
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route227_CoordEvent_WakeRival`:
 * ```
 * LockAll
 * GetPlayerMapPos VAR_0x8004, VAR_0x8005
 * CallIfEq VAR_0x8004, 739, Route227_PlayerWalkWestOnSpotNorth
 * ApplyMovement LOCALID_CRASHER_WAKE, Route227_Movement_WakeNoticePlayer
 * ApplyMovement LOCALID_RIVAL, Route227_Movement_RivalNoticePlayer
 * ApplyMovement LOCALID_PLAYER, Route227_Movement_PlayerFaceNorth
 * WaitMovement
 * BufferPlayerName 0
 * Message Route227_Text_IfItIsntPlayer
 * CloseMessage
 * ApplyMovement LOCALID_RIVAL, Route227_Movement_RivalWalkOnSpotWest
 * WaitMovement
 * WaitTime 15, VAR_RESULT
 * BufferRivalName 1
 * Message Route227_Text_ThatsMyMaster
 * CloseMessage
 * ApplyMovement LOCALID_CRASHER_WAKE, Route227_Movement_WakeWalkOnSpotEast
 * WaitMovement
 * Message Route227_Text_StillTroubleUnderstanding
 * BufferRivalName 1
 * Message Route227_Text_DontBeThatWay
 * ApplyMovement LOCALID_CRASHER_WAKE, Route227_Movement_WakeWalkOnSpotSouth
 * WaitMovement
 * BufferPlayerName 0
 * Message Route227_Text_BetterBeFullyPrepared
 * CloseMessage
 * ApplyMovement LOCALID_CRASHER_WAKE, Route227_Movement_WakeLeave
 * ApplyMovement LOCALID_PLAYER, Route227_Movement_PlayerWalkWestWatchWakeLeave
 * ApplyMovement LOCALID_RIVAL, Route227_Movement_RivalWatchWakeLeave
 * WaitMovement
 * RemoveObject LOCALID_CRASHER_WAKE
 * ApplyMovement LOCALID_RIVAL, Route227_Movement_RivalWalkOnSpotSouth
 * ApplyMovement LOCALID_PLAYER, Route227_Movement_PlayerWalkToRival
 * WaitMovement
 * WaitTime 5, VAR_RESULT
 * BufferRivalName 1
 * Message Route227_Text_OffToBattleFrontier
 * Message Route227_Text_WaitForMe
 * CloseMessage
 * ApplyMovement LOCALID_RIVAL, Route227_Movement_RivalLeave
 * ApplyMovement LOCALID_PLAYER, Route227_Movement_PlayerWatchRivalLeave
 * WaitMovement
 * RemoveObject LOCALID_RIVAL
 * SetVar VAR_ROUTE_227_WAKE_RIVAL_STATE, 1
 * ReleaseAll
 * End
 * ```
 */
internal object Route227_CoordEvent_WakeRival : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route227_CoordEvent_WakeRival")
}

/**
 * Not ported yet. Decomp `Route227_ArrowSignpostStarkMountain`:
 * ```
 * ShowArrowSign Route227_Text_SignStarkMountain
 * End
 * ```
 */
internal object Route227_ArrowSignpostStarkMountain : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route227_ArrowSignpostStarkMountain")
}

/**
 * Not ported yet. Decomp `Route227_CoordEvent_Buck`:
 * ```
 * LockAll
 * ApplyMovement LOCALID_BUCK, Route227_Movement_BuckNoticePlayer
 * ApplyMovement LOCALID_PLAYER, Route227_Movement_PlayerFaceBuck
 * WaitMovement
 * GoTo Route227_AskPatrolStarkMountain
 * End
 * ```
 */
internal object Route227_CoordEvent_Buck : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route227_CoordEvent_Buck")
}

internal object Route227_Buck : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route227.YoureInCharge)
}

/** Script ids on `MAP_HEADER_ROUTE_227`, keyed `region:bank:map:id`. */
internal val Route227Scripts: Map<String, Script> =
    mapOf(
        "3:1:147:1" to Route227_CoordEvent_WakeRival,
        "3:1:147:2" to Route227_ArrowSignpostStarkMountain,
        "3:1:147:3" to Route227_CoordEvent_Buck,
        "3:1:147:4" to Route227_Buck,
    )
