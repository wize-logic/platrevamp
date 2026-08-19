package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.BattleFactory
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `BattleFactory_SingleAttendant`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * SetVar VAR_MAP_LOCAL_0x03, 0
 * SetVar VAR_MAP_LOCAL_0x04, 0
 * GoTo BattleFactory_Attendant
 * End
 * ```
 */
internal object BattleFactory_SingleAttendant : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleFactory_SingleAttendant")
}

/**
 * Not ported yet. Decomp `BattleFactory_OnFrame_ResumeChallenge`:
 * ```
 * RecordHeapMemory
 * SetVar VAR_MAP_LOCAL_0x03, 1
 * SetVar VAR_BATTLE_FACTORY_LOBBY_LOAD_ACTION, 0
 * Message BattleFactory_Text_MustSaveBeforeResuming
 * Call BattleFactory_SetChallengeInProgress
 * Call BattleFactory_SaveGame
 * GoTo BattleFactory_WalkIntoCorridor
 * End
 * ```
 */
internal object BattleFactory_OnFrame_ResumeChallenge : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleFactory_OnFrame_ResumeChallenge")
}

/**
 * Not ported yet. Decomp `BattleFactory_OnFrame_DidntSaveBeforeQuit`:
 * ```
 * Message BattleFactory_Text_DidntSaveBeforeQuit
 * ScrCmd_2C5 VAR_BATTLE_FACTORY_CHALLENGE_TYPE, VAR_BATTLE_FACTORY_CHALLENGE_LEVEL
 * GoTo BattleFactory_EndChallenge
 * End
 * ```
 */
internal object BattleFactory_OnFrame_DidntSaveBeforeQuit : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleFactory_OnFrame_DidntSaveBeforeQuit")
}

/**
 * Not ported yet. Decomp `BattleFactory_OnFrame_ChallengeEndedCompletedRound`:
 * ```
 * CallIfEq VAR_BATTLE_FACTORY_CHALLENGE_TYPE, FRONTIER_CHALLENGE_SINGLE, BattleFactory_IncrementTrainerScoreRoundCompleted
 * CallIfEq VAR_BATTLE_FACTORY_CHALLENGE_TYPE, FRONTIER_CHALLENGE_DOUBLE, BattleFactory_IncrementTrainerScoreRoundCompleted
 * CallIfEq VAR_BATTLE_FACTORY_PRINT_STATE, 1, BattleFactory_EarnedSilverPrint
 * CallIfEq VAR_BATTLE_FACTORY_PRINT_STATE, 3, BattleFactory_EarnedGoldPrint
 * GoTo BattleFactory_EndChallenge
 * End
 * ```
 */
internal object BattleFactory_OnFrame_ChallengeEndedCompletedRound : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleFactory_OnFrame_ChallengeEndedCompletedRound")
}

/**
 * Not ported yet. Decomp `BattleFactory_OnFrame_ChallengeEnded`:
 * ```
 * GoTo BattleFactory_EndChallenge
 * End
 * ```
 */
internal object BattleFactory_OnFrame_ChallengeEnded : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleFactory_OnFrame_ChallengeEnded")
}

/**
 * Not ported yet. Decomp `BattleFactory_MultiAttendant`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * SetVar VAR_MAP_LOCAL_0x03, 0
 * SetVar VAR_MAP_LOCAL_0x04, 1
 * GoTo BattleFactory_Attendant
 * End
 * ```
 */
internal object BattleFactory_MultiAttendant : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleFactory_MultiAttendant")
}

internal object BattleFactory_PokemonBreederF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFactory.StaffTellAboutNextTrainer)
}

internal object BattleFactory_Sailor : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFactory.GetOpponentsLineup)
}

internal object BattleFactory_Beauty : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFactory.MemorizeOpponentsMoves)
}

internal object BattleFactory_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFactory.IllTeachMyStyle)
}

internal object BattleFactory_Clown : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFactory.ChallengeWithNothing)
}

internal object BattleFactory_Lady : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFactory.AlreadySixFavorites)
}

internal object BattleFactory_Policeman : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleFactory.WonMeOverWithPower)
}

/**
 * Not ported yet. Decomp `BattleFactory_OnTransition`:
 * ```
 * CheckTVInterviewEligible TV_PROGRAM_SEGMENT_BATTLE_FRONTIER_FRONTLINE_NEWS_MULTI, VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, FALSE, BattleFactory_HideBattleFrontierReporter
 * ClearFlag FLAG_HIDE_BATTLE_FRONTIER_REPORTER
 * End
 * ```
 */
internal object BattleFactory_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleFactory_OnTransition")
}

/** Script ids on `MAP_HEADER_BATTLE_FACTORY`, keyed `region:bank:map:id`. */
internal val BattleFactoryScripts: Map<String, Script> =
    mapOf(
        "3:2:50:1" to BattleFactory_SingleAttendant,
        "3:2:50:2" to BattleFactory_OnFrame_ResumeChallenge,
        "3:2:50:3" to BattleFactory_OnFrame_DidntSaveBeforeQuit,
        "3:2:50:4" to BattleFactory_OnFrame_ChallengeEndedCompletedRound,
        "3:2:50:5" to BattleFactory_OnFrame_ChallengeEnded,
        "3:2:50:6" to BattleFactory_MultiAttendant,
        "3:2:50:7" to BattleFactory_PokemonBreederF,
        "3:2:50:8" to BattleFactory_Sailor,
        "3:2:50:9" to BattleFactory_Beauty,
        "3:2:50:10" to BattleFactory_Youngster,
        "3:2:50:11" to BattleFactory_Clown,
        "3:2:50:12" to BattleFactory_Lady,
        "3:2:50:13" to BattleFactory_Policeman,
        "3:2:50:14" to BattleFactory_OnTransition,
    )
