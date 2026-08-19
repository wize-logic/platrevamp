package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.FightArea
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `FightArea_OnFrame_Rival`:
 * ```
 * LockAll
 * ScrCmd_32D
 * ApplyMovement LOCALID_RIVAL, FightArea_Movement_RivalNoticePlayer
 * WaitMovement
 * ApplyMovement LOCALID_PLAYER, FightArea_Movement_PlayerWalkToRival
 * WaitMovement
 * BufferRivalName 0
 * BufferPlayerName 1
 * Message FightArea_Text_ComeWithMe
 * CloseMessage
 * Common_SetFollowMeBGM
 * ApplyMovement LOCALID_PLAYER, FightArea_Movement_PlayerWalkToVolknerFlint
 * ApplyMovement LOCALID_RIVAL, FightArea_Movement_RivalWalkToVolknerFlint
 * WaitMovement
 * Common_FadeToDefaultMusic3
 * SetVar VAR_FIGHT_AREA_STATE, 1
 * ScrCmd_32E
 * Message FightArea_Text_LetsTeamUp
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, FightArea_INeedYourHelp
 * Call FightArea_BattleVolknerFlint
 * GoToIfEq VAR_RESULT, FALSE, FightArea_LostBattleVolknerFlint
 * Call FightArea_PostBattleVolknerFlint
 * ReleaseAll
 * End
 * ```
 */
internal object FightArea_OnFrame_Rival : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FightArea_OnFrame_Rival")
}

internal object FightArea_AceTrainerM1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(FightArea.BattleTowerLooms)
}

internal object FightArea_AceTrainerF1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(FightArea.BattledManyTrainers)
}

internal object FightArea_PokemonBreederM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(FightArea.LandIsCraggy)
}

internal object FightArea_Twin : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(FightArea.EliteFourComeSometimes)
}

internal object FightArea_BattleGirl1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(FightArea.NotUsedToSinnohPokemon)
}

internal object FightArea_Sailor1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(FightArea.ThrillWithNewDiscoveries)
}

/**
 * Not ported yet. Decomp `FightArea_Fisherman`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * BufferItemName 0, ITEM_SUPER_ROD
 * GoToIfSet FLAG_RECEIVED_SUPER_ROD, FightArea_AdviceForFishing
 * Message FightArea_Text_SuperRoodReallyGood
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, FightArea_DontYouLikeToFish
 * Message FightArea_Text_TakeThisSuperRod
 * SetVar VAR_0x8004, ITEM_SUPER_ROD
 * SetVar VAR_0x8005, 1
 * Common_GiveItemQuantity
 * SetFlag FLAG_RECEIVED_SUPER_ROD
 * Message FightArea_Text_TryLuckAtFishing
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object FightArea_Fisherman : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FightArea_Fisherman")
}

/**
 * Not ported yet. Decomp `FightArea_MapSignpost`:
 * ```
 * ShowMapSign FightArea_Text_MapSign
 * End
 * ```
 */
internal object FightArea_MapSignpost : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FightArea_MapSignpost")
}

/**
 * Not ported yet. Decomp `FightArea_ArrowSignpostBattleFrontier`:
 * ```
 * ShowArrowSign FightArea_Text_SignBattleFrontierAhead
 * End
 * ```
 */
internal object FightArea_ArrowSignpostBattleFrontier : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FightArea_ArrowSignpostBattleFrontier")
}

/**
 * Not ported yet. Decomp `FightArea_ArrowSignpostRt225`:
 * ```
 * ShowArrowSign FightArea_Text_SignRt225Ahead
 * End
 * ```
 */
internal object FightArea_ArrowSignpostRt225 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FightArea_ArrowSignpostRt225")
}

/**
 * Not ported yet. Decomp `FightArea_Sailor2`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * FacePlayer
 * GetPlayerDir VAR_0x8004
 * Message FightArea_Text_SailToSnowpointCity
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, FightArea_SailToSnowpointCity
 * GoToIfEq VAR_RESULT, MENU_NO, FightArea_YoudRatherFly
 * End
 * ```
 */
internal object FightArea_Sailor2 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FightArea_Sailor2")
}

internal object FightArea_BlackBelt1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(FightArea.NoEndToBecomingTough)
}

/**
 * Not ported yet. Decomp `FightArea_Rival`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * ApplyMovement LOCALID_RIVAL, FightArea_Movement_RivalWalkOnSpotNorth
 * WaitMovement
 * GetPlayerDir VAR_0x8004
 * CallIfEq VAR_0x8004, DIR_EAST, FightArea_PlayerWalkToBattlePositionEast
 * CallIfEq VAR_0x8004, DIR_WEST, FightArea_PlayerWalkToBattlePositionWest
 * CallIfEq VAR_0x8004, DIR_SOUTH, FightArea_PlayerWalkToBattlePositionSouth
 * CallIfEq VAR_0x8004, DIR_NORTH, FightArea_PlayerWalkToBattlePositionNorth
 * BufferRivalName 0
 * Message FightArea_Text_LetsShowThem
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, FightArea_INeedYourHelp
 * Call FightArea_BattleVolknerFlint
 * GoToIfEq VAR_RESULT, FALSE, FightArea_LostBattleVolknerFlint
 * Call FightArea_PostBattleVolknerFlint
 * ReleaseAll
 * End
 * ```
 */
internal object FightArea_Rival : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FightArea_Rival")
}

/**
 * Not ported yet. Decomp `FightArea_OnTransition`:
 * ```
 * GoToIfEq VAR_FIGHT_AREA_STATE, 1, FightArea_SetRivalPositionBattleFrontierGate
 * GoToIfGe VAR_STARK_MOUNTAIN_ROOM_3_STATE, 1, FightArea_HideRival
 * End
 * ```
 */
internal object FightArea_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FightArea_OnTransition")
}

internal object FightArea_AceTrainerM2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(FightArea.YouHavePokedexDoYou)
}

internal object FightArea_BlackBelt2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(FightArea.HaveYouBeenToFrontier)
}

/**
 * Not ported yet. Decomp `FightArea_Flint`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message FightArea_Text_UpToTheChallenge
 * WaitButton
 * ApplyMovement LOCALID_FLINT, FightArea_Movement_FlintFaceSouth
 * WaitMovement
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object FightArea_Flint : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FightArea_Flint")
}

/**
 * Not ported yet. Decomp `FightArea_Volkner`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message FightArea_Text_SorryAboutMyFriend
 * WaitButton
 * ApplyMovement LOCALID_VOLKNER, FightArea_Movement_VolknerFaceSouth
 * WaitMovement
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object FightArea_Volkner : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FightArea_Volkner")
}

internal object FightArea_AceTrainerM3 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(FightArea.LearnALotByWatching)
}

internal object FightArea_AceTrainerF2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(FightArea.IMustBeLucky)
}

internal object FightArea_BlackBelt3 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(FightArea.LotToThink)
}

internal object FightArea_BattleGirl2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(FightArea.AreVolknerAndFlintFriends)
}

internal object FightArea_Sailor3 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(FightArea.ThatCombinationsIntriguing)
}

/**
 * Not ported yet. Decomp `FightArea_Buck`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message FightArea_Text_WhoAreYouGuys
 * WaitButton
 * ApplyMovement LOCALID_BUCK, FightArea_Movement_BuckWalkOnSpotWest
 * WaitMovement
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object FightArea_Buck : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port FightArea_Buck")
}

/** Script ids on `MAP_HEADER_FIGHT_AREA`, keyed `region:bank:map:id`. */
internal val FightAreaScripts: Map<String, Script> =
    mapOf(
        "3:0:188:1" to FightArea_OnFrame_Rival,
        "3:0:188:2" to FightArea_AceTrainerM1,
        "3:0:188:3" to FightArea_AceTrainerF1,
        "3:0:188:4" to FightArea_PokemonBreederM,
        "3:0:188:5" to FightArea_Twin,
        "3:0:188:6" to FightArea_BattleGirl1,
        "3:0:188:7" to FightArea_Sailor1,
        "3:0:188:8" to FightArea_Fisherman,
        "3:0:188:9" to FightArea_MapSignpost,
        "3:0:188:10" to FightArea_ArrowSignpostBattleFrontier,
        "3:0:188:11" to FightArea_ArrowSignpostRt225,
        "3:0:188:12" to FightArea_Sailor2,
        "3:0:188:13" to FightArea_BlackBelt1,
        "3:0:188:14" to FightArea_Rival,
        "3:0:188:15" to FightArea_OnTransition,
        "3:0:188:16" to FightArea_AceTrainerM2,
        "3:0:188:17" to FightArea_BlackBelt2,
        "3:0:188:18" to FightArea_Flint,
        "3:0:188:19" to FightArea_Volkner,
        "3:0:188:20" to FightArea_AceTrainerM3,
        "3:0:188:21" to FightArea_AceTrainerF2,
        "3:0:188:22" to FightArea_BlackBelt3,
        "3:0:188:23" to FightArea_BattleGirl2,
        "3:0:188:24" to FightArea_Sailor3,
        "3:0:188:25" to FightArea_Buck,
    )
