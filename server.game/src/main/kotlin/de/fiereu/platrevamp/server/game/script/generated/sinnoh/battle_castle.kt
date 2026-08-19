package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.BattleCastle
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `BattleCastle_SingleAttendant`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * SetVar VAR_MAP_LOCAL_0x03, 0
 * SetVar VAR_MAP_LOCAL_0x04, 0
 * GoTo BattleCastle_Attendant
 * End
 * ```
 */
internal object BattleCastle_SingleAttendant : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleCastle_SingleAttendant")
}

/**
 * Not ported yet. Decomp `BattleCastle_OnFrame_ResumeChallenge`:
 * ```
 * RecordHeapMemory
 * SetVar VAR_MAP_LOCAL_0x03, 1
 * SetVar VAR_BATTLE_CASTLE_LOBBY_LOAD_ACTION, 0
 * Message BattleCastle_Text_MustSaveBeforeResuming
 * Call BattleCastle_SetChallengeInProgress
 * Call BattleCastle_SaveGame
 * GoTo BattleCastle_WalkIntoCorridor
 * End
 * ```
 */
internal object BattleCastle_OnFrame_ResumeChallenge : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleCastle_OnFrame_ResumeChallenge")
}

/**
 * Not ported yet. Decomp `BattleCastle_OnFrame_DidntSaveBeforeQuit`:
 * ```
 * Message BattleCastle_Text_DidntSaveBeforeQuit
 * DeleteActiveBattleCastleStreak VAR_BATTLE_CASTLE_CHALLENGE_TYPE
 * GoTo BattleCastle_EndChallenge
 * End
 * ```
 */
internal object BattleCastle_OnFrame_DidntSaveBeforeQuit : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleCastle_OnFrame_DidntSaveBeforeQuit")
}

/**
 * Not ported yet. Decomp `BattleCastle_OnFrame_ChallengeEndedCompletedRound`:
 * ```
 * CallIfEq VAR_BATTLE_CASTLE_CHALLENGE_TYPE, FRONTIER_CHALLENGE_SINGLE, BattleCastle_IncrementTrainerScoreRoundCompleted
 * CallIfEq VAR_BATTLE_CASTLE_CHALLENGE_TYPE, FRONTIER_CHALLENGE_DOUBLE, BattleCastle_IncrementTrainerScoreRoundCompleted
 * CallIfEq VAR_BATTLE_CASTLE_PRINT_STATE, 1, BattleCastle_EarnedSilverPrint
 * CallIfEq VAR_BATTLE_CASTLE_PRINT_STATE, 3, BattleCastle_EarnedGoldPrint
 * GoTo BattleCastle_EndChallenge
 * End
 * ```
 */
internal object BattleCastle_OnFrame_ChallengeEndedCompletedRound : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleCastle_OnFrame_ChallengeEndedCompletedRound")
}

/**
 * Not ported yet. Decomp `BattleCastle_OnFrame_ChallengeEnded`:
 * ```
 * GoTo BattleCastle_EndChallenge
 * End
 * ```
 */
internal object BattleCastle_OnFrame_ChallengeEnded : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleCastle_OnFrame_ChallengeEnded")
}

/**
 * Not ported yet. Decomp `BattleCastle_MultiAttendant`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * SetVar VAR_MAP_LOCAL_0x03, 0
 * SetVar VAR_MAP_LOCAL_0x04, 1
 * GoTo BattleCastle_Attendant
 * End
 * ```
 */
internal object BattleCastle_MultiAttendant : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleCastle_MultiAttendant")
}

internal object BattleCastle_Artist : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleCastle.NoDamageMoreCP)
}

internal object BattleCastle_Socialite : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleCastle.HigherLevelOpponentsMoreCP)
}

internal object BattleCastle_Waitress : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleCastle.CheckOpponentsLineup)
}

internal object BattleCastle_Collector : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleCastle.IPineForMrDarach)
}

internal object BattleCastle_Roughneck : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleCastle.SpendCPToRankUp)
}

internal object BattleCastle_Gentleman : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleCastle.MatterOfGraveImportance)
}

internal object BattleCastle_BlackBelt : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleCastle.IWantToLiveInCastle)
}

/**
 * Not ported yet. Decomp `BattleCastle_OnTransition`:
 * ```
 * CheckTVInterviewEligible TV_PROGRAM_SEGMENT_BATTLE_FRONTIER_FRONTLINE_NEWS_MULTI, VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, FALSE, BattleCastle_HideBattleFrontierReporter
 * ClearFlag FLAG_HIDE_BATTLE_FRONTIER_REPORTER
 * End
 * ```
 */
internal object BattleCastle_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleCastle_OnTransition")
}

/** Script ids on `MAP_HEADER_BATTLE_CASTLE`, keyed `region:bank:map:id`. */
internal val BattleCastleScripts: Map<String, Script> =
    mapOf(
        "3:2:52:1" to BattleCastle_SingleAttendant,
        "3:2:52:2" to BattleCastle_OnFrame_ResumeChallenge,
        "3:2:52:3" to BattleCastle_OnFrame_DidntSaveBeforeQuit,
        "3:2:52:4" to BattleCastle_OnFrame_ChallengeEndedCompletedRound,
        "3:2:52:5" to BattleCastle_OnFrame_ChallengeEnded,
        "3:2:52:6" to BattleCastle_MultiAttendant,
        "3:2:52:7" to BattleCastle_Artist,
        "3:2:52:8" to BattleCastle_Socialite,
        "3:2:52:9" to BattleCastle_Waitress,
        "3:2:52:10" to BattleCastle_Collector,
        "3:2:52:11" to BattleCastle_Roughneck,
        "3:2:52:12" to BattleCastle_Gentleman,
        "3:2:52:13" to BattleCastle_BlackBelt,
        "3:2:52:14" to BattleCastle_OnTransition,
    )
