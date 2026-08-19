package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `IronIslandB2FLeftRoom_OnTransition`:
 * ```
 * InitPersistedMapFeaturesForPlatformLift
 * GoToIfUnset FLAG_RECEIVED_RIOLU_EGG_FROM_RILEY, IronIslandB2FLeftRoom_TrySetRileyPositionAtExit
 * End
 * ```
 */
internal object IronIslandB2FLeftRoom_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IronIslandB2FLeftRoom_OnTransition")
}

/**
 * Not ported yet. Decomp `IronIslandB2FLeftRoom_CoordEvent_PlatformLift`:
 * ```
 * TriggerPlatformLift
 * End
 * ```
 */
internal object IronIslandB2FLeftRoom_CoordEvent_PlatformLift : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/**
 * Not ported yet. Decomp `IronIslandB2FLeftRoom_CoordEvent_RileyStartFollowing`:
 * ```
 * LockAll
 * SetPlayerBike FALSE
 * GetPlayerMapPos VAR_0x8004, VAR_0x8005
 * CallIfEq VAR_0x8005, 2, IronIslandB2FLeftRoom_RileyNoticeWalkToPlayer
 * CallIfEq VAR_0x8005, 3, IronIslandB2FLeftRoom_RileyNoticeFacePlayer
 * BufferPlayerName 0
 * CallIfUnset FLAG_TALKED_TO_IRON_ISLAND_B2F_LEFT_ROOM_RILEY, IronIslandB2FLeftRoom_LetsTeamUp
 * CallIfSet FLAG_TALKED_TO_IRON_ISLAND_B2F_LEFT_ROOM_RILEY, IronIslandB2FLeftRoom_HiLetsTeamUp
 * BufferPlayerName 0
 * PlayFanfare SEQ_GONIN_sseq
 * Message IronIslandB2FLeftRoom_Text_DecidedToGoWithRiley
 * WaitFanfare
 * SetFlag FLAG_TALKED_TO_IRON_ISLAND_B2F_LEFT_ROOM_RILEY
 * SetVar VAR_IRON_ISLAND_B2F_LEFT_ROOM_FOLLOWER_RILEY_STATE, 1
 * Message IronIslandB2FLeftRoom_Text_IllHealYourPokemon
 * WaitButton
 * CloseMessage
 * SetVar VAR_PARTNER_TRAINER_ID, TRAINER_RILEY_IRON_ISLAND
 * SetHasPartner
 * SetMovementType LOCALID_RILEY, MOVEMENT_TYPE_FOLLOW_PLAYER
 * ReleaseAll
 * End
 * ```
 */
internal object IronIslandB2FLeftRoom_CoordEvent_RileyStartFollowing : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port IronIslandB2FLeftRoom_CoordEvent_RileyStartFollowing")
}

/**
 * Not ported yet. Decomp `IronIslandB2FLeftRoom_CoordEvent_PlayerLeaveRiley`:
 * ```
 * LockAll
 * ApplyMovement LOCALID_PLAYER, IronIslandB2FLeftRoom_Movement_PlayerWalkOnSpotWest
 * ApplyMovement LOCALID_RILEY, IronIslandB2FLeftRoom_Movement_RileyFaceEast
 * WaitMovement
 * Message IronIslandB2FLeftRoom_Text_GoodIfYouCameBack
 * CloseMessage
 * SetVar VAR_IRON_ISLAND_B2F_LEFT_ROOM_FOLLOWER_RILEY_STATE, 0
 * ClearHasPartner
 * SetMovementType LOCALID_RILEY, MOVEMENT_TYPE_LOOK_WEST
 * GetPlayerMapPos VAR_0x8004, VAR_0x8005
 * CallIfEq VAR_0x8005, 2, IronIslandB2FLeftRoom_RileyWalkBackZ2
 * CallIfEq VAR_0x8005, 3, IronIslandB2FLeftRoom_RileyWalkBackZ3
 * ReleaseAll
 * End
 * ```
 */
internal object IronIslandB2FLeftRoom_CoordEvent_PlayerLeaveRiley : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port IronIslandB2FLeftRoom_CoordEvent_PlayerLeaveRiley")
}

/**
 * Not ported yet. Decomp `IronIslandB2FLeftRoom_Dummy5`:
 * ```
 * End
 * ```
 */
internal object IronIslandB2FLeftRoom_Dummy5 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IronIslandB2FLeftRoom_Dummy5")
}

/**
 * Not ported yet. Decomp `IronIslandB2FLeftRoom_Dummy6`:
 * ```
 * End
 * ```
 */
internal object IronIslandB2FLeftRoom_Dummy6 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IronIslandB2FLeftRoom_Dummy6")
}

/**
 * Not ported yet. Decomp `IronIslandB2FLeftRoom_Dummy7`:
 * ```
 * End
 * ```
 */
internal object IronIslandB2FLeftRoom_Dummy7 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IronIslandB2FLeftRoom_Dummy7")
}

/**
 * Not ported yet. Decomp `IronIslandB2FLeftRoom_Riley`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_COULD_NOT_RECEIVE_RIOLU_EGG, IronIslandB2FLeftRoom_TryGiveEgg
 * GoToIfEq VAR_IRON_ISLAND_B2F_LEFT_ROOM_FOLLOWER_RILEY_STATE, 2, IronIslandB2FLeftRoom_LetsMeetAgain
 * GoToIfGe VAR_FOLLOWER_RILEY_TIMES_TALKED, 4, IronIslandB2FLeftRoom_WhatsGoingOnHere
 * GoToIfEq VAR_FOLLOWER_RILEY_TIMES_TALKED, 3, IronIslandB2FLeftRoom_ImagineSteelVsSteel
 * GoToIfEq VAR_FOLLOWER_RILEY_TIMES_TALKED, 2, IronIslandB2FLeftRoom_HaveYouMetByron
 * GoToIfEq VAR_FOLLOWER_RILEY_TIMES_TALKED, 1, IronIslandB2FLeftRoom_SteelOresPlayedOut
 * BufferPlayerName 0
 * Message IronIslandB2FLeftRoom_Text_IdAgree
 * GoTo IronIslandB2FLeftRoom_RileyEnd
 * End
 * ```
 */
internal object IronIslandB2FLeftRoom_Riley : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port IronIslandB2FLeftRoom_Riley")
}

/**
 * Not ported yet. Decomp `IronIslandB2FLeftRoom_CoordEvent_Grunts`:
 * ```
 * LockAll
 * ClearHasPartner
 * SetMovementType LOCALID_RILEY, MOVEMENT_TYPE_LOOK_WEST
 * GetPlayerMapPos VAR_0x8004, VAR_0x8005
 * CallIfEq VAR_0x8005, 40, IronIslandB2FLeftRoom_PlayerRileyWalkToGruntsZ40
 * CallIfEq VAR_0x8005, 41, IronIslandB2FLeftRoom_PlayerRileyWalkToGruntsZ41
 * Message IronIslandB2FLeftRoom_Text_YoureResponsible
 * CloseMessage
 * ApplyMovement LOCALID_GRUNT_M_WEST, IronIslandB2FLeftRoom_Movement_GruntMWestWalkOnSpotEast
 * WaitMovement
 * Message IronIslandB2FLeftRoom_Text_WellTakeAllPokemon
 * CloseMessage
 * ApplyMovement LOCALID_GRUNT_M_EAST, IronIslandB2FLeftRoom_Movement_GruntMEastWalkOnSpotEast
 * WaitMovement
 * Message IronIslandB2FLeftRoom_Text_WereAbductingPokemon
 * CloseMessage
 * ApplyMovement LOCALID_RILEY, IronIslandB2FLeftRoom_Movement_RileyWalkOnSpotWest
 * WaitMovement
 * BufferPlayerName 0
 * Message IronIslandB2FLeftRoom_Text_WeCantLose
 * CloseMessage
 * SetHasPartner
 * StartTrainerBattle TRAINER_GALACTIC_GRUNT_IRON_ISLAND_1, TRAINER_GALACTIC_GRUNT_IRON_ISLAND_2
 * ClearHasPartner
 * CheckWonBattle VAR_RESULT
 * GoToIfEq VAR_RESULT, FALSE, IronIslandB2FLeftRoom_BlackOut
 * ApplyMovement LOCALID_GRUNT_M_WEST, IronIslandB2FLeftRoom_Movement_GruntMEastWalkOnSpotSouth
 * WaitMovement
 * Message IronIslandB2FLeftRoom_Text_LetsBeatItPartner
 * CloseMessage
 * ApplyMovement LOCALID_GRUNT_M_EAST, IronIslandB2FLeftRoom_Movement_GruntMEastWalkOnSpotNorth
 * WaitMovement
 * Message IronIslandB2FLeftRoom_Text_WeDontKnowBigPlan
 * CloseMessage
 * FadeScreenOut
 * WaitFadeScreen
 * RemoveObject LOCALID_GRUNT_M_WEST
 * RemoveObject LOCALID_GRUNT_M_EAST
 * FadeScreenIn
 * WaitFadeScreen
 * GetPlayerMapPos VAR_0x8004, VAR_0x8005
 * CallIfEq VAR_0x8005, 40, IronIslandB2FLeftRoom_PlayerRileyFaceEachOtherZ40
 * CallIfEq VAR_0x8005, 41, IronIslandB2FLeftRoom_PlayerRileyFaceEachOtherZ41
 * Call IronIslandB2FLeftRoom_WouldYouTakeEgg
 * ScrCmd_2B6 LOCALID_RILEY, 1
 * ReleaseAll
 * End
 * ```
 */
internal object IronIslandB2FLeftRoom_CoordEvent_Grunts : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port IronIslandB2FLeftRoom_CoordEvent_Grunts")
}

/** Script ids on `MAP_HEADER_IRON_ISLAND_B2F_LEFT_ROOM`, keyed `region:bank:map:id`. */
internal val IronIslandB2fLeftRoomScripts: Map<String, Script> =
    mapOf(
        "3:1:37:1" to IronIslandB2FLeftRoom_OnTransition,
        "3:1:37:2" to IronIslandB2FLeftRoom_CoordEvent_PlatformLift,
        "3:1:37:3" to IronIslandB2FLeftRoom_CoordEvent_RileyStartFollowing,
        "3:1:37:4" to IronIslandB2FLeftRoom_CoordEvent_PlayerLeaveRiley,
        "3:1:37:5" to IronIslandB2FLeftRoom_Dummy5,
        "3:1:37:6" to IronIslandB2FLeftRoom_Dummy6,
        "3:1:37:7" to IronIslandB2FLeftRoom_Dummy7,
        "3:1:37:8" to IronIslandB2FLeftRoom_Riley,
        "3:1:37:9" to IronIslandB2FLeftRoom_CoordEvent_Grunts,
    )
