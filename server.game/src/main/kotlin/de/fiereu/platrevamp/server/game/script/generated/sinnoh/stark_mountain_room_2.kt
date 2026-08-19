package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.StarkMountainRoom2
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `StarkMountainRoom2_CoordEvent_BuckStartFollowing`:
 * ```
 * LockAll
 * SetPlayerBike FALSE
 * CallIfUnset FLAG_TALKED_TO_STARK_MOUNTAIN_ROOM_2_BUCK, StarkMountainRoom2_BuckEnterStartFollowing
 * CallIfSet FLAG_TALKED_TO_STARK_MOUNTAIN_ROOM_2_BUCK, StarkMountainRoom2_BuckStartFollowing
 * BufferPlayerName 0
 * PlayFanfare SEQ_GONIN_sseq
 * Message StarkMountainRoom2_Text_DecidedToGoWithBuck
 * WaitFanfare
 * SetFlag FLAG_TALKED_TO_STARK_MOUNTAIN_ROOM_2_BUCK
 * SetVar VAR_STARK_MOUNTAIN_ROOM_2_FOLLOWER_BUCK_STATE, 1
 * Message StarkMountainRoom2_Text_IllKeepPokemonHealthy
 * WaitButton
 * CloseMessage
 * SetVar VAR_PARTNER_TRAINER_ID, TRAINER_BUCK_STARK_MOUNTAIN
 * SetHasPartner
 * SetMovementType LOCALID_BUCK, MOVEMENT_TYPE_FOLLOW_PLAYER
 * ReleaseAll
 * End
 * ```
 */
internal object StarkMountainRoom2_CoordEvent_BuckStartFollowing : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port StarkMountainRoom2_CoordEvent_BuckStartFollowing")
}

/**
 * Not ported yet. Decomp `StarkMountainRoom2_CoordEvent_PlayerLeaveBuck`:
 * ```
 * LockAll
 * ApplyMovement LOCALID_BUCK, StarkMountainRoom2_Movement_BuckWalkOnSpotSouth2
 * ApplyMovement LOCALID_PLAYER, StarkMountainRoom2_Movement_PlayerWalkOnSpotNorth
 * WaitMovement
 * Message StarkMountainRoom2_Text_IllStickAround
 * CloseMessage
 * SetVar VAR_STARK_MOUNTAIN_ROOM_2_FOLLOWER_BUCK_STATE, 0
 * ClearHasPartner
 * SetMovementType LOCALID_BUCK, MOVEMENT_TYPE_LOOK_SOUTH
 * ApplyMovement LOCALID_BUCK, StarkMountainRoom2_Movement_BuckWalkNorth
 * WaitMovement
 * ReleaseAll
 * End
 * ```
 */
internal object StarkMountainRoom2_CoordEvent_PlayerLeaveBuck : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port StarkMountainRoom2_CoordEvent_PlayerLeaveBuck")
}

/**
 * Not ported yet. Decomp `StarkMountainRoom2_CoordEvent_BuckLeavePlayer`:
 * ```
 * LockAll
 * ClearHasPartner
 * SetMovementType LOCALID_BUCK, MOVEMENT_TYPE_LOOK_SOUTH
 * GetPlayerDir VAR_RESULT
 * GoToIfEq VAR_RESULT, DIR_NORTH, StarkMountainRoom2_BuckWalkToRoom3EntranceNorth
 * GoTo StarkMountainRoom2_BuckWalkToRoom3Entrance
 * End
 * ```
 */
internal object StarkMountainRoom2_CoordEvent_BuckLeavePlayer : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port StarkMountainRoom2_CoordEvent_BuckLeavePlayer")
}

internal object StarkMountainRoom2_Dummy4 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(StarkMountainRoom2.Dummy6)
}

internal object StarkMountainRoom2_Dummy5 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(StarkMountainRoom2.Dummy7)
}

/**
 * Not ported yet. Decomp `StarkMountainRoom2_OnTransition`:
 * ```
 * GoToIfLt VAR_STARK_MOUNTAIN_ROOM_2_FOLLOWER_BUCK_STATE, 2, StarkMountainRoom2_ResetFollowerBuckState
 * End
 * ```
 */
internal object StarkMountainRoom2_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port StarkMountainRoom2_OnTransition")
}

/** Script ids on `MAP_HEADER_STARK_MOUNTAIN_ROOM_2`, keyed `region:bank:map:id`. */
internal val StarkMountainRoom2Scripts: Map<String, Script> =
    mapOf(
        "3:1:8:1" to StarkMountainRoom2_CoordEvent_BuckStartFollowing,
        "3:1:8:2" to StarkMountainRoom2_CoordEvent_PlayerLeaveBuck,
        "3:1:8:3" to StarkMountainRoom2_CoordEvent_BuckLeavePlayer,
        "3:1:8:4" to StarkMountainRoom2_Dummy4,
        "3:1:8:5" to StarkMountainRoom2_Dummy5,
        "3:1:8:6" to StarkMountainRoom2_OnTransition,
    )
