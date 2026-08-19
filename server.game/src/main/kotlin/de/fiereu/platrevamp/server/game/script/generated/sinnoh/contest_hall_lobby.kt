package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.ContestHallLobby
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `ContestHallLobby_OnFrame_FirstEntry`:
 * ```
 * LockAll
 * ApplyMovement LOCALID_KEIRA, ContestHallLobby_Movement_KeiraNoticePlayer
 * WaitMovement
 * Message ContestHallLobby_Text_OhMyHero
 * CloseMessage
 * ApplyMovement LOCALID_MOM, ContestHallLobby_Movement_MomWalkOnSpotSouth
 * WaitMovement
 * BufferPlayerName 0
 * Message ContestHallLobby_Text_OhHiPlayer
 * CloseMessage
 * ApplyMovement LOCALID_PLAYER, ContestHallLobby_Movement_PlayerWalkNorth
 * WaitMovement
 * ApplyMovement LOCALID_KEIRA, ContestHallLobby_Movement_KeiraWalkOnSpotWestSouth
 * WaitMovement
 * Message ContestHallLobby_Text_WaitJohannaIsYourMom
 * BufferPlayerName 0
 * Message ContestHallLobby_Text_NeverSpokenAboutContests
 * Message ContestHallLobby_Text_ThankYouForEarlier
 * SetVar VAR_0x8004, ACCESSORY_GLITTER_POWDER
 * SetVar VAR_0x8005, 1
 * Common_GiveAccessory
 * Message ContestHallLobby_Text_PutAccessoryOnPokemon
 * ApplyMovement LOCALID_KEIRA, ContestHallLobby_Movement_KeiraFaceMom
 * ApplyMovement LOCALID_MOM, ContestHallLobby_Movement_MomFaceKeira
 * WaitMovement
 * Message ContestHallLobby_Text_JohannaIllSeeYou
 * CloseMessage
 * ApplyMovement LOCALID_KEIRA, ContestHallLobby_Movement_KeiraLeave
 * ApplyMovement LOCALID_PLAYER, ContestHallLobby_Movement_PlayerWatchKeiraLeave
 * WaitMovement
 * RemoveObject LOCALID_KEIRA
 * SetVar VAR_CONTEST_HALL_LOBBY_STATE, 1
 * ApplyMovement LOCALID_MOM, ContestHallLobby_Movement_MomFacePlayer
 * ApplyMovement LOCALID_PLAYER, ContestHallLobby_Movement_PlayerFaceMom
 * WaitMovement
 * BufferPlayerName 0
 * Message ContestHallLobby_Text_WereYouSurprised
 * CloseMessage
 * PlayFanfare SEQ_FANFA4_sseq
 * GetPlayerGender VAR_RESULT
 * GoToIfEq VAR_RESULT, GENDER_MALE, ContestHallLobby_PlayerObtainedATuxedo
 * GoTo ContestHallLobby_PlayerObtainedADress
 * End
 * ```
 */
internal object ContestHallLobby_OnFrame_FirstEntry : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ContestHallLobby_OnFrame_FirstEntry")
}

/**
 * Not ported yet. Decomp `ContestHallLobby_Frame0`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * ContestPhotoHasData 0, VAR_RESULT
 * GoToIfEq VAR_RESULT, 0, ContestHallLobby_ItsAPhotoFrame
 * FadeScreenOut
 * WaitFadeScreen
 * ScrCmd_0A8 0, VAR_RESULT
 * ReturnToField
 * FadeScreenIn
 * WaitFadeScreen
 * ReleaseAll
 * End
 * ```
 */
internal object ContestHallLobby_Frame0 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ContestHallLobby_Frame0")
}

/**
 * Not ported yet. Decomp `ContestHallLobby_Frame1`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * ContestPhotoHasData 1, VAR_RESULT
 * GoToIfEq VAR_RESULT, 0, ContestHallLobby_ItsAPhotoFrame
 * FadeScreenOut
 * WaitFadeScreen
 * ScrCmd_0A8 1, VAR_RESULT
 * ReturnToField
 * FadeScreenIn
 * WaitFadeScreen
 * ReleaseAll
 * End
 * ```
 */
internal object ContestHallLobby_Frame1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ContestHallLobby_Frame1")
}

/**
 * Not ported yet. Decomp `ContestHallLobby_Frame2`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * ContestPhotoHasData 2, VAR_RESULT
 * GoToIfEq VAR_RESULT, 0, ContestHallLobby_ItsAPhotoFrame
 * FadeScreenOut
 * WaitFadeScreen
 * ScrCmd_0A8 2, VAR_RESULT
 * ReturnToField
 * FadeScreenIn
 * WaitFadeScreen
 * ReleaseAll
 * End
 * ```
 */
internal object ContestHallLobby_Frame2 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ContestHallLobby_Frame2")
}

/**
 * Not ported yet. Decomp `ContestHallLobby_Frame3`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * ContestPhotoHasData 3, VAR_RESULT
 * GoToIfEq VAR_RESULT, 0, ContestHallLobby_ItsAPhotoFrame
 * FadeScreenOut
 * WaitFadeScreen
 * ScrCmd_0A8 3, VAR_RESULT
 * ReturnToField
 * FadeScreenIn
 * WaitFadeScreen
 * ReleaseAll
 * End
 * ```
 */
internal object ContestHallLobby_Frame3 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ContestHallLobby_Frame3")
}

/**
 * Not ported yet. Decomp `ContestHallLobby_Frame4`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * ContestPhotoHasData 4, VAR_RESULT
 * GoToIfEq VAR_RESULT, 0, ContestHallLobby_ItsAPhotoFrame
 * FadeScreenOut
 * WaitFadeScreen
 * ScrCmd_0A8 4, VAR_RESULT
 * ReturnToField
 * FadeScreenIn
 * WaitFadeScreen
 * ReleaseAll
 * End
 * ```
 */
internal object ContestHallLobby_Frame4 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ContestHallLobby_Frame4")
}

internal object ContestHallLobby_AceTrainerF : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(ContestHallLobby.APokemonFedPoffinsDoesBetter)
}

internal object ContestHallLobby_Clown : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(ContestHallLobby.ContestHasParts)
}

internal object ContestHallLobby_SchoolKidF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(ContestHallLobby.PhotosOfWinners)
}

/**
 * Not ported yet. Decomp `ContestHallLobby_RichBoy`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfUnset FLAG_TALKED_TO_CONTEST_HALL_LOBBY_RICH_BOY, ContestHallLobby_RichBoyFirstInteraction
 * GoToIfUnset FLAG_RECEIVED_CONTEST_HALL_LOBBY_MILD_POFFIN, ContestHallLobby_HasNotReceivedPoffinYet
 * ```
 */
internal object ContestHallLobby_RichBoy : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ContestHallLobby_RichBoy")
}

/**
 * Not ported yet. Decomp `ContestHallLobby_Fantina`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * WaitTime 30, VAR_RESULT
 * GetPlayerDir VAR_RESULT
 * GoToIfEq VAR_RESULT, DIR_NORTH, ContestHallLobby_FantinaSpinNorth
 * GoToIfEq VAR_RESULT, DIR_SOUTH, ContestHallLobby_FantinaSpinSouth
 * GoToIfEq VAR_RESULT, DIR_WEST, ContestHallLobby_FantinaSpinWest
 * GoToIfEq VAR_RESULT, DIR_EAST, ContestHallLobby_FantinaSpinEast
 * End
 * ```
 */
internal object ContestHallLobby_Fantina : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ContestHallLobby_Fantina")
}

/** Script ids on `MAP_HEADER_CONTEST_HALL_LOBBY`, keyed `region:bank:map:id`. */
internal val ContestHallLobbyScripts: Map<String, Script> =
    mapOf(
        "3:0:117:1" to ContestHallLobby_OnFrame_FirstEntry,
        "3:0:117:2" to ContestHallLobby_Frame0,
        "3:0:117:3" to ContestHallLobby_Frame1,
        "3:0:117:4" to ContestHallLobby_Frame2,
        "3:0:117:5" to ContestHallLobby_Frame3,
        "3:0:117:6" to ContestHallLobby_Frame4,
        "3:0:117:7" to ContestHallLobby_AceTrainerF,
        "3:0:117:8" to ContestHallLobby_Clown,
        "3:0:117:9" to ContestHallLobby_SchoolKidF,
        "3:0:117:10" to ContestHallLobby_RichBoy,
        "3:0:117:11" to ContestHallLobby_Fantina,
    )
