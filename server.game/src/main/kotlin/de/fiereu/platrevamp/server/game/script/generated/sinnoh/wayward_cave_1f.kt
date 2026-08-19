package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `WaywardCave1F_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_WAYWARD_CAVE
 * GoToIfUnset FLAG_TRAVELED_WITH_MIRA, WaywardCave1F_ResetFollowerMiraState
 * End
 * ```
 */
internal object WaywardCave1F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port WaywardCave1F_OnTransition")
}

/**
 * Not ported yet. Decomp `WaywardCave1F_Mira`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * SetPlayerBike FALSE
 * GoToIfGe VAR_WAYWARD_CAVE_1F_FOLLOWER_MIRA_STATE, 1, WaywardCave1F_MiraMessage
 * BufferPlayerName 0
 * CallIfUnset FLAG_TALKED_TO_WAYWARD_CAVE_1F_MIRA, WaywardCave1F_PleaseTakeMeToTheExit
 * CallIfSet FLAG_TALKED_TO_WAYWARD_CAVE_1F_MIRA, WaywardCave1F_ILikeYourName
 * BufferPlayerName 0
 * PlayFanfare SEQ_GONIN_sseq
 * Message WaywardCave1F_Text_PlayerDecidedToGoWithMira
 * WaitFanfare
 * SetFlag FLAG_TALKED_TO_WAYWARD_CAVE_1F_MIRA
 * SetVar VAR_WAYWARD_CAVE_1F_FOLLOWER_MIRA_STATE, 1
 * Message WaywardCave1F_Text_IllKeepYourPokemonHealthy
 * WaitButton
 * CloseMessage
 * SetVar VAR_PARTNER_TRAINER_ID, TRAINER_MIRA_WAYWARD_CAVE
 * SetHasPartner
 * SetMovementType LOCALID_MIRA, MOVEMENT_TYPE_FOLLOW_PLAYER
 * ReleaseAll
 * End
 * ```
 */
internal object WaywardCave1F_Mira : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port WaywardCave1F_Mira")
}

/**
 * Not ported yet. Decomp `WaywardCave1F_Dummy3`:
 * ```
 * End
 * ```
 */
internal object WaywardCave1F_Dummy3 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port WaywardCave1F_Dummy3")
}

/**
 * Not ported yet. Decomp `WaywardCave1F_CoordEvent_Exit`:
 * ```
 * LockAll
 * ClearHasPartner
 * SetMovementType LOCALID_MIRA, MOVEMENT_TYPE_LOOK_WEST
 * GetPlayerDir VAR_RESULT
 * GoToIfEq VAR_RESULT, DIR_WEST, WaywardCave1F_NoticeExitWest
 * GoTo WaywardCave1F_NoticeExitSouth
 * ```
 */
internal object WaywardCave1F_CoordEvent_Exit : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port WaywardCave1F_CoordEvent_Exit")
}

/** Script ids on `MAP_HEADER_WAYWARD_CAVE_1F`, keyed `region:bank:map:id`. */
internal val WaywardCave1fScripts: Map<String, Script> =
    mapOf(
        "3:1:28:1" to WaywardCave1F_OnTransition,
        "3:1:28:2" to WaywardCave1F_Mira,
        "3:1:28:3" to WaywardCave1F_Dummy3,
        "3:1:28:4" to WaywardCave1F_CoordEvent_Exit,
    )
