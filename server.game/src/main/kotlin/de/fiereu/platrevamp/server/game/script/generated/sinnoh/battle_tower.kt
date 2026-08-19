package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.BattleTower
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `BattleTower_SingleAttendant`:
 * ```
 * LockAll
 * PlaySE SE_CONFIRM_sseq_3
 * SetBattleTowerNull
 * Message BattleTower_Text_WelcomeToSingleDoubleBattleRooms
 * GoTo BattleTower_AskTakeChallenge
 * End
 * ```
 */
internal object BattleTower_SingleAttendant : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTower_SingleAttendant")
}

/**
 * Not ported yet. Decomp `BattleTower_MultiAttendant`:
 * ```
 * LockAll
 * PlaySE SE_CONFIRM_sseq_3
 * SetBattleTowerNull
 * Message BattleTower_Text_WelcomeToMultiBattleRooms
 * GoTo BattleTower_AskTakeMultiChallenge
 * End
 * ```
 */
internal object BattleTower_MultiAttendant : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTower_MultiAttendant")
}

/**
 * Not ported yet. Decomp `BattleTower_WiFiAttendant`:
 * ```
 * LockAll
 * PlaySE SE_CONFIRM_sseq_3
 * SetBattleTowerNull
 * CallBattleTowerFunction BT_FUNC_UNK_12, 0, VAR_RESULT
 * GoToIfEq VAR_RESULT, 1, BattleTower_AskSendPreviousResults
 * Message BattleTower_Text_WelcomeToWiFiBattleRooms
 * GoTo BattleTower_GoToWiFiChallengeMenu
 * End
 * ```
 */
internal object BattleTower_WiFiAttendant : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTower_WiFiAttendant")
}

/**
 * Not ported yet. Decomp `BattleTower_OnFrame_ChallengeEnded`:
 * ```
 * LockAll
 * FadeScreenIn
 * WaitFadeScreen
 * Call BattleTower_ResetVarsClearCommunication
 * CallBattleTowerFunction BT_FUNC_CHECK_IS_NULL, 0, VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, BattleTower_HopeToSeeYouAgain
 * CallBattleTowerFunction BT_FUNC_HAS_DEFEATED_SEVEN_TRAINERS, 0, VAR_RESULT
 * GoToIfEq VAR_RESULT, 1, _0F7E
 * GoTo BattleTower_ThanksForPlaying
 * End
 * ```
 */
internal object BattleTower_OnFrame_ChallengeEnded : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTower_OnFrame_ChallengeEnded")
}

/**
 * Not ported yet. Decomp `BattleTower_OnFrame_ResumeChallenge`:
 * ```
 * LockAll
 * SetVar VAR_BATTLE_TOWER_LOBBY_LOAD_ACTION, 0
 * CallBattleTowerFunction BT_FUNC_UNK_04, 0, VAR_RESULT
 * GoToIfEq VAR_RESULT, 0, BattleTower_OnFrame_DidntSaveBeforeQuit
 * Message BattleTower_Text_SaveBeforeEntering
 * InitBattleTower 1, 0xFFFF
 * CallBattleTowerFunction BT_FUNC_GET_CHALLENGE_MODE, 0, VAR_RESULT
 * GoToIfEq VAR_RESULT, BATTLE_TOWER_MODE_MULTI, BattleTower_HealAndSaveBeforeEnteringMultiBattleRoom
 * Call BattleTower_SetVarsResumeChallenge
 * CallBattleTowerFunction BT_FUNC_SET_COMMUNICATION_CLUB_ACCESSIBLE, 0, 0
 * Call BattleTower_TrySaveGame
 * Message BattleTower_Text_ShowYouToBattleRoom
 * WaitABPress
 * GoTo BattleTower_EnterBattleRoom
 * End
 * ```
 */
internal object BattleTower_OnFrame_ResumeChallenge : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTower_OnFrame_ResumeChallenge")
}

/**
 * Not ported yet. Decomp `BattleTower_OnFrame_DidntSaveBeforeQuit`:
 * ```
 * LockAll
 * Message BattleTower_Text_DidntSaveBeforeQuit
 * CallBattleTowerFunction BT_FUNC_UNK_14, 0, VAR_RESULT
 * GoToIfEq VAR_RESULT, 4, BattleTower_DidntSaveCheckDemoted
 * GoTo BattleTower_ClearCommunicationAndEnd
 * End
 * ```
 */
internal object BattleTower_OnFrame_DidntSaveBeforeQuit : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleTower_OnFrame_DidntSaveBeforeQuit")
}

/**
 * Not ported yet. Decomp `BattleTower_Teala`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * SetVar VAR_MAP_LOCAL_0x01, 0
 * ScrCmd_1DF VAR_MAP_LOCAL_0x02
 * GoTo BattleTower_TryGiveTrophy
 * End
 * ```
 */
internal object BattleTower_Teala : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTower_Teala")
}

/**
 * Not ported yet. Decomp `BattleTower_OnFrame_QuitBattleSalon`:
 * ```
 * LockAll
 * Call BattleTower_ResetVarsClearCommunication
 * CallBattleTowerFunction BT_FUNC_CHECK_IS_NULL, 0, VAR_RESULT
 * GoToIfEq VAR_RESULT, TRUE, BattleTower_HopeToSeeYouAgain
 * Message BattleTower_Text_SavingDontTurnOffPower2
 * Call BattleTower_TrySaveGame
 * GoTo BattleTower_ClearCommunicationAndEnd
 * End
 * ```
 */
internal object BattleTower_OnFrame_QuitBattleSalon : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTower_OnFrame_QuitBattleSalon")
}

/**
 * Not ported yet. Decomp `BattleTower_Dummy9`:
 * ```
 * End
 * ```
 */
internal object BattleTower_Dummy9 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTower_Dummy9")
}

/**
 * Not ported yet. Decomp `BattleTower_MachineSoloResults`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * SetVar VAR_0x8000, FALSE
 * SetVar VAR_0x8001, TOWER_RECORDS_RESULTS_SOLO
 * Call BattleTower_ResultsMachine
 * End
 * ```
 */
internal object BattleTower_MachineSoloResults : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTower_MachineSoloResults")
}

/**
 * Not ported yet. Decomp `BattleTower_MachineMultiResults`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * SetVar VAR_0x8000, FALSE
 * SetVar VAR_0x8001, TOWER_RECORDS_RESULTS_MULTI
 * Call BattleTower_ResultsMachine
 * End
 * ```
 */
internal object BattleTower_MachineMultiResults : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTower_MachineMultiResults")
}

/**
 * Not ported yet. Decomp `BattleTower_MachineWiFiResults`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * SetVar VAR_0x8000, FALSE
 * SetVar VAR_0x8001, TOWER_RECORDS_RESULTS_WIFI
 * Call BattleTower_ResultsMachine
 * End
 * ```
 */
internal object BattleTower_MachineWiFiResults : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTower_MachineWiFiResults")
}

/**
 * Not ported yet. Decomp `BattleTower_MachineWiFiLeaders`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * ScrCmd_1E4 VAR_RESULT
 * GoToIfEq VAR_RESULT, 0, BattleTower_NoDataYet
 * SetVar VAR_0x8000, TRUE
 * SetVar VAR_0x8001, TOWER_RECORDS_RESULTS_SOLO
 * Call BattleTower_ResultsMachine
 * End
 * ```
 */
internal object BattleTower_MachineWiFiLeaders : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTower_MachineWiFiLeaders")
}

internal object BattleTower_ParasolLady : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleTower.UsedToLiveInHoenn)
}

internal object BattleTower_Jogger : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleTower.FullOfSurprises)
}

internal object BattleTower_Idol : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleTower.ProfileOnTV)
}

internal object BattleTower_RichBoy : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleTower.TrainedLittleGuy)
}

internal object BattleTower_Pikachu1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleTower.PikachuDotDotDot)
}

internal object BattleTower_Artist : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleTower.YouLookPowerful)
}

internal object BattleTower_SchoolKidM1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleTower.ManyToughTrainers)
}

/**
 * Not ported yet. Decomp `BattleTower_Pikachu2`:
 * ```
 * PokemonCryAndMessage SPECIES_PIKACHU, BattleTower_Text_PikachuPichuu
 * End
 * ```
 */
internal object BattleTower_Pikachu2 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTower_Pikachu2")
}

/**
 * Not ported yet. Decomp `BattleTower_OnTransition`:
 * ```
 * CallIfEq VAR_BATTLE_TOWER_LOBBY_LOAD_ACTION, 1, BattleTower_ShowPoketch
 * CallIfEq VAR_BATTLE_TOWER_LOBBY_LOAD_ACTION, 3, BattleTower_ShowPoketch
 * CallIfEq VAR_BATTLE_TOWER_LOBBY_LOAD_ACTION, 0xFF, BattleTower_ShowPoketch
 * CheckTVInterviewEligible TV_PROGRAM_SEGMENT_BATTLE_FRONTIER_FRONTLINE_NEWS_MULTI, VAR_MAP_LOCAL_0x00
 * CallIfEq VAR_MAP_LOCAL_0x00, FALSE, BattleTower_HideBattleFrontierReporter
 * CallIfNe VAR_MAP_LOCAL_0x00, FALSE, BattleTower_ShowBattleFrontierReporter
 * ScrCmd_1E0 VAR_MAP_LOCAL_0x00
 * GoToIfNe VAR_MAP_LOCAL_0x00, 0, BattleTower_ShowTealaTryShowReporter
 * SetFlag FLAG_HIDE_BATTLE_TOWER_TEALA
 * GoTo BattleTower_TryShowBattleTowerReporter
 * End
 * ```
 */
internal object BattleTower_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTower_OnTransition")
}

/**
 * Not ported yet. Decomp `BattleTower_OnResume`:
 * ```
 * GoToIfNe VAR_BATTLE_TOWER_LOBBY_LOAD_ACTION, 1, BattleTower_OnResumeEnd
 * ScrCmd_1E0 VAR_MAP_LOCAL_0x00
 * GoToIfNe VAR_MAP_LOCAL_0x00, 0, BattleTower_SetTealaDirectionWest
 * GoToIfEq VAR_MAP_LOCAL_0x00, 1, BattleTower_SetTealaDirectionWest
 * GoToIfEq VAR_MAP_LOCAL_0x00, 2, BattleTower_SetTealaDirectionWest
 * GoToIfEq VAR_MAP_LOCAL_0x00, 3, BattleTower_SetTealaDirectionWest
 * ```
 */
internal object BattleTower_OnResume : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTower_OnResume")
}

/**
 * Not ported yet. Decomp `BattleTower_StatsJudge`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * CallIfUnset FLAG_TALKED_TO_STATS_JUDGE, BattleTower_JudgeExplanation
 * CallIfSet FLAG_TALKED_TO_STATS_JUDGE, BattleTower_ICouldJudgeYourPokemon
 * SetFlag FLAG_TALKED_TO_STATS_JUDGE
 * GoTo BattleTower_ChoosePokemonToJudge
 * End
 * ```
 */
internal object BattleTower_StatsJudge : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleTower_StatsJudge")
}

/** Script ids on `MAP_HEADER_BATTLE_TOWER`, keyed `region:bank:map:id`. */
internal val BattleTowerScripts: Map<String, Script> =
    mapOf(
        "3:1:70:1" to BattleTower_SingleAttendant,
        "3:1:70:2" to BattleTower_MultiAttendant,
        "3:1:70:3" to BattleTower_WiFiAttendant,
        "3:1:70:4" to BattleTower_OnFrame_ChallengeEnded,
        "3:1:70:5" to BattleTower_OnFrame_ResumeChallenge,
        "3:1:70:6" to BattleTower_OnFrame_DidntSaveBeforeQuit,
        "3:1:70:7" to BattleTower_Teala,
        "3:1:70:8" to BattleTower_OnFrame_QuitBattleSalon,
        "3:1:70:9" to BattleTower_Dummy9,
        "3:1:70:10" to BattleTower_MachineSoloResults,
        "3:1:70:11" to BattleTower_MachineMultiResults,
        "3:1:70:12" to BattleTower_MachineWiFiResults,
        "3:1:70:13" to BattleTower_MachineWiFiLeaders,
        "3:1:70:14" to BattleTower_ParasolLady,
        "3:1:70:15" to BattleTower_Jogger,
        "3:1:70:16" to BattleTower_Idol,
        "3:1:70:17" to BattleTower_RichBoy,
        "3:1:70:18" to BattleTower_Pikachu1,
        "3:1:70:19" to BattleTower_Artist,
        "3:1:70:20" to BattleTower_SchoolKidM1,
        "3:1:70:21" to BattleTower_Pikachu2,
        "3:1:70:22" to BattleTower_OnTransition,
        "3:1:70:23" to BattleTower_OnResume,
        "3:1:70:24" to BattleTower_StatsJudge,
    )
