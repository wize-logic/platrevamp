package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Battleground_ExpertM`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_BATTLED_STARK_MOUNTAIN_ROOM_3_HEATRAN, Battleground_MakeYourselfAtHome
 * Message Battleground_Text_TalkAboutStarkMountain
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object Battleground_ExpertM : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Battleground_ExpertM")
}

/**
 * Not ported yet. Decomp `Battleground_Buck`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * SetFlag FLAG_TALKED_TO_BATTLEGROUND_BUCK
 * Message Battleground_Text_OpenToToughestTrainers
 * CloseMessage
 * GetPlayerMapPos VAR_0x8004, VAR_0x8005
 * CallIfEq VAR_0x8005, 7, Battleground_BuckLeaveZ7
 * CallIfEq VAR_0x8005, 8, Battleground_BuckLeaveZ8
 * CallIfEq VAR_0x8005, 9, Battleground_BuckLeaveZ9
 * PlaySE SEQ_SE_DP_KAIDAN2_sseq
 * RemoveObject LOCALID_BUCK
 * SetFlag FLAG_BUCK_LEFT_BATTLEGROUND
 * SetFlag FLAG_HIDE_BATTLEGROUND_BUCK
 * ReleaseAll
 * End
 * ```
 */
internal object Battleground_Buck : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Battleground_Buck")
}

/**
 * Not ported yet. Decomp `Battleground_OnFrame_Welcome`:
 * ```
 * LockAll
 * SetVar VAR_BATTLEGROUND_STATE, 1
 * ApplyMovement LOCALID_EXPERT_M, Battleground_Movement_ExpertFExclamationMark
 * WaitMovement
 * ApplyMovement LOCALID_PLAYER, Battleground_Movement_PlayerWalkToExpertF
 * WaitMovement
 * Message Battleground_Text_WelcomeToBattleground
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object Battleground_OnFrame_Welcome : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Battleground_OnFrame_Welcome")
}

/**
 * Not ported yet. Decomp `Battleground_OnTransition`:
 * ```
 * SetFlag FLAG_VISITED_BATTLEGROUND
 * GoToIfUnset FLAG_DAILY_SET_BATTLEGROUND_TRAINERS, Battleground_SetTrainers
 * Call Battleground_SetTrainersGraphics
 * End
 * ```
 */
internal object Battleground_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Battleground_OnTransition")
}

/**
 * Not ported yet. Decomp `Battleground_Trainer1`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * BufferPlayerName 0
 * SetVar VAR_MAP_LOCAL_0x01, VAR_OBJ_GFX_ID_1
 * GoToIfSet FLAG_DEFEATED_BATTLEGROUND_TRAINER_1, Battleground_PostBattle
 * Call Battleground_CheckDefeatedTrainer
 * GoToIfEq VAR_RESULT, TRUE, Battleground_PostBattle
 * CallIfUnset LOCAL_FLAG_DECLINED_BATTLE_TRAINER_1, Battleground_CallAskBattle
 * CallIfSet LOCAL_FLAG_DECLINED_BATTLE_TRAINER_1, Battleground_CallAskBattleAgain
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, Battleground_DeclinedBattleTrainer1
 * Call Battleground_DoBattle
 * GoToIfEq VAR_0x8000, FALSE, Battleground_LostBattle
 * SetFlag FLAG_DEFEATED_BATTLEGROUND_TRAINER_1
 * Call Battleground_SetFlagDefeatedTrainer
 * GoTo Battleground_PostBattle
 * End
 * ```
 */
internal object Battleground_Trainer1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Battleground_Trainer1")
}

/**
 * Not ported yet. Decomp `Battleground_Trainer2`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * BufferPlayerName 0
 * SetVar VAR_MAP_LOCAL_0x01, VAR_OBJ_GFX_ID_2
 * GoToIfSet FLAG_DEFEATED_BATTLEGROUND_TRAINER_2, Battleground_PostBattle
 * Call Battleground_CheckDefeatedTrainer
 * GoToIfEq VAR_RESULT, TRUE, Battleground_PostBattle
 * CallIfUnset LOCAL_FLAG_DECLINED_BATTLE_TRAINER_2, Battleground_CallAskBattle
 * CallIfSet LOCAL_FLAG_DECLINED_BATTLE_TRAINER_2, Battleground_CallAskBattleAgain
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, Battleground_DeclinedBattleTrainer2
 * Call Battleground_DoBattle
 * GoToIfEq VAR_0x8000, FALSE, Battleground_LostBattle
 * SetFlag FLAG_DEFEATED_BATTLEGROUND_TRAINER_2
 * Call Battleground_SetFlagDefeatedTrainer
 * GoTo Battleground_PostBattle
 * End
 * ```
 */
internal object Battleground_Trainer2 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Battleground_Trainer2")
}

/**
 * Not ported yet. Decomp `Battleground_Trainer3`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * BufferPlayerName 0
 * SetVar VAR_MAP_LOCAL_0x01, VAR_OBJ_GFX_ID_3
 * GoToIfSet FLAG_DEFEATED_BATTLEGROUND_TRAINER_3, Battleground_PostBattle
 * Call Battleground_CheckDefeatedTrainer
 * GoToIfEq VAR_RESULT, TRUE, Battleground_PostBattle
 * CallIfUnset LOCAL_FLAG_DECLINED_BATTLE_TRAINER_3, Battleground_CallAskBattle
 * CallIfSet LOCAL_FLAG_DECLINED_BATTLE_TRAINER_3, Battleground_CallAskBattleAgain
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, Battleground_DeclinedBattleTrainer3
 * Call Battleground_DoBattle
 * GoToIfEq VAR_0x8000, FALSE, Battleground_LostBattle
 * SetFlag FLAG_DEFEATED_BATTLEGROUND_TRAINER_3
 * Call Battleground_SetFlagDefeatedTrainer
 * GoTo Battleground_PostBattle
 * End
 * ```
 */
internal object Battleground_Trainer3 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Battleground_Trainer3")
}

/**
 * Not ported yet. Decomp `Battleground_Trainer4`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * BufferPlayerName 0
 * SetVar VAR_MAP_LOCAL_0x01, VAR_OBJ_GFX_ID_4
 * GoToIfSet FLAG_DEFEATED_BATTLEGROUND_TRAINER_4, Battleground_PostBattle
 * Call Battleground_CheckDefeatedTrainer
 * GoToIfEq VAR_RESULT, TRUE, Battleground_PostBattle
 * CallIfUnset LOCAL_FLAG_DECLINED_BATTLE_TRAINER_4, Battleground_CallAskBattle
 * CallIfSet LOCAL_FLAG_DECLINED_BATTLE_TRAINER_4, Battleground_CallAskBattleAgain
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_NO, Battleground_DeclinedBattleTrainer4
 * Call Battleground_DoBattle
 * GoToIfEq VAR_0x8000, FALSE, Battleground_LostBattle
 * SetFlag FLAG_DEFEATED_BATTLEGROUND_TRAINER_4
 * Call Battleground_SetFlagDefeatedTrainer
 * GoTo Battleground_PostBattle
 * End
 * ```
 */
internal object Battleground_Trainer4 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Battleground_Trainer4")
}

/** Script ids on `MAP_HEADER_BATTLEGROUND`, keyed `region:bank:map:id`. */
internal val BattlegroundScripts: Map<String, Script> =
    mapOf(
        "3:1:198:1" to Battleground_ExpertM,
        "3:1:198:2" to Battleground_Buck,
        "3:1:198:3" to Battleground_OnFrame_Welcome,
        "3:1:198:4" to Battleground_OnTransition,
        "3:1:198:5" to Battleground_Trainer1,
        "3:1:198:6" to Battleground_Trainer2,
        "3:1:198:7" to Battleground_Trainer3,
        "3:1:198:8" to Battleground_Trainer4,
    )
