package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.BattleFrontier
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `BattleFrontier_Dummy1`:
 * ```
 * End
 * ```
 */
internal object BattleFrontier_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleFrontier_Dummy1")
}

internal object BattleFrontier_NinjaBoy : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFrontier.HeightIsSymbolOfChallenge)
}

internal object BattleFrontier_BlackBelt : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFrontier.TeamUpWithFriend)
}

internal object BattleFrontier_Idol : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFrontier.LearnAboutPokemon)
}

internal object BattleFrontier_AceTrainerSnowF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFrontier.BattleWithWorldsBest)
}

internal object BattleFrontier_Twin : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFrontier.MostImportantIsLady)
}

internal object BattleFrontier_ParasolLady : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFrontier.PokemonAlwaysWithMe)
}

internal object BattleFrontier_ExpertM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFrontier.StoryBehindEveryPokemon)
}

internal object BattleFrontier_ExpertF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFrontier.BeenTogetherLongTime)
}

internal object BattleFrontier_Waitress : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFrontier.ExpectSoMuchFromMaid)
}

internal object BattleFrontier_Cowgirl : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFrontier.StrongIsWeak)
}

internal object BattleFrontier_Roughneck : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFrontier.ThoseWhoLoveBattling)
}

internal object BattleFrontier_PokefanM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFrontier.HowManyYears)
}

internal object BattleFrontier_Collector : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFrontier.CommandInConfidence)
}

internal object BattleFrontier_Gentleman : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFrontier.TreatEveryBattleAsLast)
}

internal object BattleFrontier_AceTrainerM2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFrontier.CantOverlookSingleDetail)
}

internal object BattleFrontier_Picnicker : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFrontier.LookForWhoToBlame)
}

internal object BattleFrontier_PokemonBreederF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFrontier.WinToChallengeTheBoss)
}

internal object BattleFrontier_AceTrainerM1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFrontier.WayOfPokemonIsDeep)
}

internal object BattleFrontier_SchoolKidM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFrontier.WinningWithRentalPokemon)
}

internal object BattleFrontier_Fisherman : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFrontier.MagikarpHasShotAtNo1)
}

internal object BattleFrontier_TuberM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFrontier.RideEbbsAndFlows)
}

/**
 * Not ported yet. Decomp `BattleFrontier_AttendantSouthwest`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message BattleFrontier_Text_TradeBPForPrizes
 * CloseMessageWithoutErasing
 * PokeMartFrontier MART_FRONTIER_ID_EXCHANGE_SERVICE_CORNER_LEFT
 * ReleaseAll
 * End
 * ```
 */
internal object BattleFrontier_AttendantSouthwest : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleFrontier_AttendantSouthwest")
}

/**
 * Not ported yet. Decomp `BattleFrontier_ScratchOffCards_Unused`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * FadeScreenOut
 * WaitFadeScreen
 * ScrCmd_2E2
 * ReturnToField
 * FadeScreenIn
 * WaitFadeScreen
 * ReleaseAll
 * End
 * ```
 */
internal object BattleFrontier_ScratchOffCards_Unused : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleFrontier_ScratchOffCards_Unused")
}

/**
 * Not ported yet. Decomp `BattleFrontier_AttendantSoutheast`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message BattleFrontier_Text_TradeBPForPrizes2
 * CloseMessageWithoutErasing
 * PokeMartFrontier MART_FRONTIER_ID_EXCHANGE_SERVICE_CORNER_RIGHT
 * ReleaseAll
 * End
 * ```
 */
internal object BattleFrontier_AttendantSoutheast : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleFrontier_AttendantSoutheast")
}

/**
 * Not ported yet. Decomp `BattleFrontier_TrainerTipsSignpostBattleTower`:
 * ```
 * ShowLandmarkSign BattleFrontier_Text_SignBattleTower
 * End
 * ```
 */
internal object BattleFrontier_TrainerTipsSignpostBattleTower : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleFrontier_TrainerTipsSignpostBattleTower")
}

/**
 * Not ported yet. Decomp `BattleFrontier_TrainerTipsSignpostBattleHall`:
 * ```
 * ShowLandmarkSign BattleFrontier_Text_SignBattleHall
 * End
 * ```
 */
internal object BattleFrontier_TrainerTipsSignpostBattleHall : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleFrontier_TrainerTipsSignpostBattleHall")
}

/**
 * Not ported yet. Decomp `BattleFrontier_TrainerTipsSignpostBattleCastle`:
 * ```
 * ShowLandmarkSign BattleFrontier_Text_SignBattleCastle
 * End
 * ```
 */
internal object BattleFrontier_TrainerTipsSignpostBattleCastle : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleFrontier_TrainerTipsSignpostBattleCastle")
}

/**
 * Not ported yet. Decomp `BattleFrontier_TrainerTipsSignpostBattleArcade`:
 * ```
 * ShowLandmarkSign BattleFrontier_Text_SignBattleArcade
 * End
 * ```
 */
internal object BattleFrontier_TrainerTipsSignpostBattleArcade : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleFrontier_TrainerTipsSignpostBattleArcade")
}

/**
 * Not ported yet. Decomp `BattleFrontier_TrainerTipsSignpostBattleFactory`:
 * ```
 * ShowLandmarkSign BattleFrontier_Text_SignBattleFactory
 * End
 * ```
 */
internal object BattleFrontier_TrainerTipsSignpostBattleFactory : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleFrontier_TrainerTipsSignpostBattleFactory")
}

internal object BattleFrontier_StatueWest : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(BattleFrontier.StatueRepresentsTrainer)
}

internal object BattleFrontier_StatueEast : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(BattleFrontier.TitleBoastfulOfCapture)
}

internal object BattleFrontier_ScaleModel : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(BattleFrontier.ScaleModelBattleFrontier)
}

/**
 * Not ported yet. Decomp `BattleFrontier_CoordEvent_EnterBattleHall`:
 * ```
 * LockAll
 * ApplyMovement LOCALID_PLAYER, BattleFrontier_Movement_PlayerEnterBattleHall
 * WaitMovement
 * PlaySE SEQ_SE_DP_KAIDAN2_sseq
 * FadeScreenOut
 * WaitFadeScreen
 * Warp MAP_HEADER_BATTLE_HALL, 25, 9, DIR_WEST
 * FadeScreenIn
 * WaitFadeScreen
 * End
 * ```
 */
internal object BattleFrontier_CoordEvent_EnterBattleHall : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleFrontier_CoordEvent_EnterBattleHall")
}

/**
 * Not ported yet. Decomp `BattleFrontier_CoordEvent_EnterBattleCastle`:
 * ```
 * LockAll
 * ApplyMovement LOCALID_PLAYER, BattleFrontier_Movement_PlayerEnterBattleCastle
 * WaitMovement
 * PlaySE SEQ_SE_DP_KAIDAN2_sseq
 * FadeScreenOut
 * WaitFadeScreen
 * Warp MAP_HEADER_BATTLE_CASTLE, 21, 9, DIR_WEST
 * FadeScreenIn
 * WaitFadeScreen
 * End
 * ```
 */
internal object BattleFrontier_CoordEvent_EnterBattleCastle : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleFrontier_CoordEvent_EnterBattleCastle")
}

/**
 * Not ported yet. Decomp `BattleFrontier_CoordEvent_EnterBattleArcade`:
 * ```
 * LockAll
 * ApplyMovement LOCALID_PLAYER, BattleFrontier_Movement_PlayerEnterBattleArcade
 * WaitMovement
 * PlaySE SEQ_SE_DP_KAIDAN2_sseq
 * FadeScreenOut
 * WaitFadeScreen
 * Warp MAP_HEADER_BATTLE_ARCADE, 1, 6, DIR_EAST
 * FadeScreenIn
 * WaitFadeScreen
 * End
 * ```
 */
internal object BattleFrontier_CoordEvent_EnterBattleArcade : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleFrontier_CoordEvent_EnterBattleArcade")
}

/**
 * Not ported yet. Decomp `BattleFrontier_CoordEvent_EnterBattleFactory`:
 * ```
 * LockAll
 * ApplyMovement LOCALID_PLAYER, BattleFrontier_Movement_PlayerEnterBattleFactory
 * WaitMovement
 * PlaySE SEQ_SE_DP_KAIDAN2_sseq
 * FadeScreenOut
 * WaitFadeScreen
 * Warp MAP_HEADER_BATTLE_FACTORY, 1, 7, DIR_EAST
 * FadeScreenIn
 * WaitFadeScreen
 * End
 * ```
 */
internal object BattleFrontier_CoordEvent_EnterBattleFactory : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleFrontier_CoordEvent_EnterBattleFactory")
}

/**
 * Not ported yet. Decomp `BattleFrontier_OnTransition`:
 * ```
 * SetFlag FLAG_HIDE_BATTLE_HALL_MAJOR_NPC
 * CheckTVInterviewEligible TV_PROGRAM_SEGMENT_BATTLE_FRONTIER_FRONTLINE_NEWS_MULTI, VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, FALSE, BattleFrontier_HideReporter
 * GetBattleFrontierReporterPosition VAR_MAP_LOCAL_0x01, VAR_MAP_LOCAL_0x02, VAR_MAP_LOCAL_0x03, VAR_MAP_LOCAL_0x04
 * SetObjectEventPos LOCALID_REPORTER, VAR_MAP_LOCAL_0x01, VAR_MAP_LOCAL_0x02
 * SetObjectEventDir LOCALID_REPORTER, VAR_MAP_LOCAL_0x03
 * SetObjectEventMovementType LOCALID_REPORTER, VAR_MAP_LOCAL_0x04
 * ClearFlag FLAG_HIDE_BATTLE_FRONTIER_REPORTER
 * End
 * ```
 */
internal object BattleFrontier_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleFrontier_OnTransition")
}

/** Script ids on `MAP_HEADER_BATTLE_FRONTIER`, keyed `region:bank:map:id`. */
internal val BattleFrontierScripts: Map<String, Script> =
    mapOf(
        "3:2:47:1" to BattleFrontier_Dummy1,
        "3:2:47:2" to BattleFrontier_NinjaBoy,
        "3:2:47:3" to BattleFrontier_BlackBelt,
        "3:2:47:4" to BattleFrontier_Idol,
        "3:2:47:5" to BattleFrontier_AceTrainerSnowF,
        "3:2:47:6" to BattleFrontier_Twin,
        "3:2:47:7" to BattleFrontier_ParasolLady,
        "3:2:47:8" to BattleFrontier_ExpertM,
        "3:2:47:9" to BattleFrontier_ExpertF,
        "3:2:47:10" to BattleFrontier_Waitress,
        "3:2:47:11" to BattleFrontier_Cowgirl,
        "3:2:47:12" to BattleFrontier_Roughneck,
        "3:2:47:13" to BattleFrontier_PokefanM,
        "3:2:47:14" to BattleFrontier_Collector,
        "3:2:47:15" to BattleFrontier_Gentleman,
        "3:2:47:16" to BattleFrontier_AceTrainerM2,
        "3:2:47:17" to BattleFrontier_Picnicker,
        "3:2:47:18" to BattleFrontier_PokemonBreederF,
        "3:2:47:19" to BattleFrontier_AceTrainerM1,
        "3:2:47:20" to BattleFrontier_SchoolKidM,
        "3:2:47:21" to BattleFrontier_Fisherman,
        "3:2:47:22" to BattleFrontier_TuberM,
        "3:2:47:23" to BattleFrontier_AttendantSouthwest,
        "3:2:47:24" to BattleFrontier_ScratchOffCards_Unused,
        "3:2:47:25" to BattleFrontier_AttendantSoutheast,
        "3:2:47:26" to BattleFrontier_TrainerTipsSignpostBattleTower,
        "3:2:47:27" to BattleFrontier_TrainerTipsSignpostBattleHall,
        "3:2:47:28" to BattleFrontier_TrainerTipsSignpostBattleCastle,
        "3:2:47:29" to BattleFrontier_TrainerTipsSignpostBattleArcade,
        "3:2:47:30" to BattleFrontier_TrainerTipsSignpostBattleFactory,
        "3:2:47:31" to BattleFrontier_StatueWest,
        "3:2:47:32" to BattleFrontier_StatueEast,
        "3:2:47:33" to BattleFrontier_ScaleModel,
        "3:2:47:34" to BattleFrontier_CoordEvent_EnterBattleHall,
        "3:2:47:35" to BattleFrontier_CoordEvent_EnterBattleCastle,
        "3:2:47:36" to BattleFrontier_CoordEvent_EnterBattleArcade,
        "3:2:47:37" to BattleFrontier_CoordEvent_EnterBattleFactory,
        "3:2:47:38" to BattleFrontier_OnTransition,
    )
