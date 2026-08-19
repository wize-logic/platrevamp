package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.BattleArcade
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `BattleArcade_SingleAttendant`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * SetVar VAR_MAP_LOCAL_0x03, 0
 * SetVar VAR_MAP_LOCAL_0x04, 0
 * GoTo BattleArcade_Attendant
 * End
 * ```
 */
internal object BattleArcade_SingleAttendant : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleArcade_SingleAttendant")
}

/**
 * Not ported yet. Decomp `BattleArcade_OnFrame_ResumeChallenge`:
 * ```
 * RecordHeapMemory
 * SetVar VAR_MAP_LOCAL_0x03, 1
 * SetVar VAR_BATTLE_ARCADE_LOBBY_LOAD_ACTION, 0
 * Message BattleArcade_Text_MustSaveBeforeResuming
 * Call BattleArcade_SetChallengeInProgress
 * Call BattleArcade_SaveGame
 * GoTo BattleArcade_WalkIntoCorridor
 * End
 * ```
 */
internal object BattleArcade_OnFrame_ResumeChallenge : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleArcade_OnFrame_ResumeChallenge")
}

/**
 * Not ported yet. Decomp `BattleArcade_OnFrame_DidntSaveBeforeQuit`:
 * ```
 * Message BattleArcade_Text_DidntSaveBeforeQuit
 * ScrCmd_2DC VAR_BATTLE_ARCADE_CHALLENGE_TYPE
 * GoTo BattleArcade_EndChallenge
 * End
 * ```
 */
internal object BattleArcade_OnFrame_DidntSaveBeforeQuit : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleArcade_OnFrame_DidntSaveBeforeQuit")
}

/**
 * Not ported yet. Decomp `BattleArcade_OnFrame_ChallengeEndedCompletedRound`:
 * ```
 * CallIfEq VAR_BATTLE_ARCADE_CHALLENGE_TYPE, FRONTIER_CHALLENGE_SINGLE, BattleArcade_IncrementTrainerScoreRoundCompleted
 * CallIfEq VAR_BATTLE_ARCADE_CHALLENGE_TYPE, FRONTIER_CHALLENGE_DOUBLE, BattleArcade_IncrementTrainerScoreRoundCompleted
 * CallIfEq VAR_BATTLE_ARCADE_PRINT_STATE, 1, BattleArcade_EarnedSilverPrint
 * CallIfEq VAR_BATTLE_ARCADE_PRINT_STATE, 3, BattleArcade_EarnedGoldPrint
 * GoTo BattleArcade_EndChallenge
 * End
 * ```
 */
internal object BattleArcade_OnFrame_ChallengeEndedCompletedRound : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleArcade_OnFrame_ChallengeEndedCompletedRound")
}

/**
 * Not ported yet. Decomp `BattleArcade_OnFrame_ChallengeEnded`:
 * ```
 * GoTo BattleArcade_EndChallenge
 * End
 * ```
 */
internal object BattleArcade_OnFrame_ChallengeEnded : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleArcade_OnFrame_ChallengeEnded")
}

/**
 * Not ported yet. Decomp `BattleArcade_MultiAttendant`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * SetVar VAR_MAP_LOCAL_0x03, 0
 * SetVar VAR_MAP_LOCAL_0x04, 1
 * GoTo BattleArcade_Attendant
 * End
 * ```
 */
internal object BattleArcade_MultiAttendant : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleArcade_MultiAttendant")
}

internal object BattleArcade_Worker : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleArcade.RuleGameBoard)
}

internal object BattleArcade_ParasolLady : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleArcade.ComesDownToLuck)
}

internal object BattleArcade_Psychic : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleArcade.NothingToDoAboutLuck)
}

internal object BattleArcade_BugCatcher : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleArcade.DontBeAwestruck)
}

internal object BattleArcade_Waitress : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleArcade.PeculiarFashionSense)
}

internal object BattleArcade_Camper : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleArcade.StartBattlesWithTrickRoom)
}

internal object BattleArcade_Beauty : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleArcade.ThrilledByUnknownHand)
}

internal object BattleArcade_TuberF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleArcade.BlamingGameBoardIsPitiful)
}

/**
 * Not ported yet. Decomp `BattleArcade_OnTransition`:
 * ```
 * CheckTVInterviewEligible TV_PROGRAM_SEGMENT_BATTLE_FRONTIER_FRONTLINE_NEWS_MULTI, VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, FALSE, BattleArcade_HideBattleFrontierReporter
 * ClearFlag FLAG_HIDE_BATTLE_FRONTIER_REPORTER
 * End
 * ```
 */
internal object BattleArcade_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleArcade_OnTransition")
}

internal object BattleArcade_Hiker1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(BattleArcade.FigureThisOneOut)
}

internal object BattleArcade_Hiker2 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(BattleArcade.GroundTypesArentAffected)
}

/** Script ids on `MAP_HEADER_BATTLE_ARCADE`, keyed `region:bank:map:id`. */
internal val BattleArcadeScripts: Map<String, Script> =
    mapOf(
        "3:2:53:1" to BattleArcade_SingleAttendant,
        "3:2:53:2" to BattleArcade_OnFrame_ResumeChallenge,
        "3:2:53:3" to BattleArcade_OnFrame_DidntSaveBeforeQuit,
        "3:2:53:4" to BattleArcade_OnFrame_ChallengeEndedCompletedRound,
        "3:2:53:5" to BattleArcade_OnFrame_ChallengeEnded,
        "3:2:53:6" to BattleArcade_MultiAttendant,
        "3:2:53:7" to BattleArcade_Worker,
        "3:2:53:8" to BattleArcade_ParasolLady,
        "3:2:53:9" to BattleArcade_Psychic,
        "3:2:53:10" to BattleArcade_BugCatcher,
        "3:2:53:11" to BattleArcade_Waitress,
        "3:2:53:12" to BattleArcade_Camper,
        "3:2:53:13" to BattleArcade_Beauty,
        "3:2:53:14" to BattleArcade_TuberF,
        "3:2:53:15" to BattleArcade_OnTransition,
        "3:2:53:16" to BattleArcade_Hiker1,
        "3:2:53:17" to BattleArcade_Hiker2,
    )
