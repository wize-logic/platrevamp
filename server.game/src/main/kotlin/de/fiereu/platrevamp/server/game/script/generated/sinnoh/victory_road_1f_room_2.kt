package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `VictoryRoad1FRoom2_CoordEvent_MarleyStartFollowing`:
 * ```
 * LockAll
 * SetPlayerBike FALSE
 * ApplyMovement LOCALID_MARLEY, VictoryRoad1FRoom2_Movement_MarleyNoticePlayer
 * WaitMovement
 * GetPlayerMapPos VAR_0x8004, VAR_0x8005
 * GoToIfEq VAR_0x8005, 55, VictoryRoad1FRoom2_MarleyWalkToPlayerZ55
 * GoToIfEq VAR_0x8005, 56, VictoryRoad1FRoom2_MarleyWalkToPlayerZ56
 * GoToIfEq VAR_0x8005, 57, VictoryRoad1FRoom2_MarleyWalkToPlayerZ57
 * GoToIfEq VAR_0x8005, 58, VictoryRoad1FRoom2_MarleyWalkToPlayerZ58
 * GoToIfEq VAR_0x8005, 59, VictoryRoad1FRoom2_MarleyWalkToPlayerZ59
 * GoToIfEq VAR_0x8005, 60, VictoryRoad1FRoom2_MarleyWalkToPlayerZ60
 * End
 * ```
 */
internal object VictoryRoad1FRoom2_CoordEvent_MarleyStartFollowing : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port VictoryRoad1FRoom2_CoordEvent_MarleyStartFollowing")
}

/**
 * Not ported yet. Decomp `VictoryRoad1FRoom2_CoordEvent_PlayerLeaveMarley`:
 * ```
 * LockAll
 * ApplyMovement LOCALID_PLAYER, VictoryRoad1FRoom2_Movement_PlayerWalkOnSpotEast
 * ApplyMovement LOCALID_MARLEY, VictoryRoad1FRoom2_Movement_MarleyFaceWest
 * WaitMovement
 * Message VictoryRoad1FRoom2_Text_YoureGoingBack
 * CloseMessage
 * SetVar VAR_VICTORY_ROAD_1F_ROOM_2_FOLLOWER_MARLEY_STATE, 0
 * ClearHasPartner
 * SetMovementType LOCALID_MARLEY, MOVEMENT_TYPE_LOOK_NORTH
 * GetPlayerMapPos VAR_0x8004, VAR_0x8005
 * GoToIfEq VAR_0x8005, 55, VictoryRoad1FRoom2_MarleyWalkBackZ55
 * GoToIfEq VAR_0x8005, 56, VictoryRoad1FRoom2_MarleyWalkBackZ56
 * GoToIfEq VAR_0x8005, 57, VictoryRoad1FRoom2_MarleyWalkBackZ57
 * GoToIfEq VAR_0x8005, 58, VictoryRoad1FRoom2_MarleyWalkBackZ58
 * GoToIfEq VAR_0x8005, 59, VictoryRoad1FRoom2_MarleyWalkBackZ59
 * GoToIfEq VAR_0x8005, 60, VictoryRoad1FRoom2_MarleyWalkBackZ60
 * End
 * ```
 */
internal object VictoryRoad1FRoom2_CoordEvent_PlayerLeaveMarley : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port VictoryRoad1FRoom2_CoordEvent_PlayerLeaveMarley")
}

/**
 * Not ported yet. Decomp `VictoryRoad1FRoom2_CoordEvent_MarleyLeavePlayer`:
 * ```
 * LockAll
 * ClearHasPartner
 * SetMovementType LOCALID_MARLEY, MOVEMENT_TYPE_LOOK_NORTH
 * ApplyMovement LOCALID_PLAYER, VictoryRoad1FRoom2_Movement_PlayerFaceMarley
 * ApplyMovement LOCALID_MARLEY, VictoryRoad1FRoom2_Movement_MarleyFacePlayer
 * WaitMovement
 * Message VictoryRoad1FRoom2_Text_IAppreciateEscorting
 * CloseMessage
 * GetPlayerMapPos VAR_0x8004, VAR_0x8005
 * GoToIfEq VAR_0x8004, 51, VictoryRoad1FRoom2_MarleyLeaveX51
 * GoToIfEq VAR_0x8004, 52, VictoryRoad1FRoom2_MarleyLeaveX52
 * GoToIfEq VAR_0x8004, 53, VictoryRoad1FRoom2_MarleyLeaveX53
 * GoToIfEq VAR_0x8004, 54, VictoryRoad1FRoom2_MarleyLeaveX54
 * End
 * ```
 */
internal object VictoryRoad1FRoom2_CoordEvent_MarleyLeavePlayer : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port VictoryRoad1FRoom2_CoordEvent_MarleyLeavePlayer")
}

/**
 * Not ported yet. Decomp `VictoryRoad1FRoom2_OnTransition`:
 * ```
 * GoToIfUnset FLAG_TRAVELED_WITH_MARLEY, VictoryRoad1FRoom2_ResetFollowerMarleyState
 * End
 * ```
 */
internal object VictoryRoad1FRoom2_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VictoryRoad1FRoom2_OnTransition")
}

/** Script ids on `MAP_HEADER_VICTORY_ROAD_1F_ROOM_2`, keyed `region:bank:map:id`. */
internal val VictoryRoad1fRoom2Scripts: Map<String, Script> =
    mapOf(
        "3:0:247:1" to VictoryRoad1FRoom2_CoordEvent_MarleyStartFollowing,
        "3:0:247:2" to VictoryRoad1FRoom2_CoordEvent_PlayerLeaveMarley,
        "3:0:247:3" to VictoryRoad1FRoom2_CoordEvent_MarleyLeavePlayer,
        "3:0:247:4" to VictoryRoad1FRoom2_OnTransition,
    )
