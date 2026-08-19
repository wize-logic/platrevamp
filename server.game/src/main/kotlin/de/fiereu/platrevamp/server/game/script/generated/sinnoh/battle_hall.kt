package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.BattleHall
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `BattleHall_SingleAttendant`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * SetVar VAR_MAP_LOCAL_0x03, 0
 * SetVar VAR_MAP_LOCAL_0x04, 0
 * GoTo BattleHall_WelcomeToChallenge
 * End
 * ```
 */
internal object BattleHall_SingleAttendant : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleHall_SingleAttendant")
}

/**
 * Not ported yet. Decomp `BattleHall_OnFrame_ResumeChallenge`:
 * ```
 * RecordHeapMemory
 * SetVar VAR_MAP_LOCAL_0x03, 1
 * SetVar VAR_BATTLE_HALL_LOBBY_LOAD_ACTION, 0
 * Message BattleHall_Text_MustSaveBeforeResuming
 * Call BattleHall_SetChallengeInProgress
 * Call BattleHall_SaveGame
 * GoTo BattleHall_WalkIntoCorridor
 * End
 * ```
 */
internal object BattleHall_OnFrame_ResumeChallenge : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleHall_OnFrame_ResumeChallenge")
}

/**
 * Not ported yet. Decomp `BattleHall_OnFrame_DidntSaveBeforeQuit`:
 * ```
 * Message BattleHall_Text_DidntSaveBeforeQuit
 * DeleteActiveBattleHallStreak VAR_BATTLE_HALL_CHALLENGE_TYPE
 * GoTo BattleHall_EndChallenge
 * End
 * ```
 */
internal object BattleHall_OnFrame_DidntSaveBeforeQuit : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleHall_OnFrame_DidntSaveBeforeQuit")
}

/**
 * Not ported yet. Decomp `BattleHall_OnFrame_ChallengeEndedCompletedRound`:
 * ```
 * CallIfEq VAR_BATTLE_HALL_CHALLENGE_TYPE, FRONTIER_CHALLENGE_SINGLE, BattleHall_IncrementTrainerScoreRoundCompleted
 * CallIfEq VAR_BATTLE_HALL_CHALLENGE_TYPE, FRONTIER_CHALLENGE_DOUBLE, BattleHall_IncrementTrainerScoreRoundCompleted
 * CallIfEq VAR_BATTLE_HALL_PRINT_STATE, 1, BattleHall_EarnedSilverPrint
 * CallIfEq VAR_BATTLE_HALL_PRINT_STATE, 3, BattleHall_EarnedGoldPrint
 * GoTo BattleHall_EndChallenge
 * End
 * ```
 */
internal object BattleHall_OnFrame_ChallengeEndedCompletedRound : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleHall_OnFrame_ChallengeEndedCompletedRound")
}

/**
 * Not ported yet. Decomp `BattleHall_OnFrame_ChallengeEnded`:
 * ```
 * GoTo BattleHall_EndChallenge
 * End
 * ```
 */
internal object BattleHall_OnFrame_ChallengeEnded : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleHall_OnFrame_ChallengeEnded")
}

/**
 * Not ported yet. Decomp `BattleHall_MultiAttendant`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * SetVar VAR_MAP_LOCAL_0x03, 0
 * SetVar VAR_MAP_LOCAL_0x04, 1
 * GoTo BattleHall_WelcomeToChallenge
 * End
 * ```
 */
internal object BattleHall_MultiAttendant : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleHall_MultiAttendant")
}

internal object BattleHall_Hiker : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleHall.StartWithHardMatchups)
}

internal object BattleHall_SnowpointNPC : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleHall.TryForARecord)
}

internal object BattleHall_Twin : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleHall.PachirisusACutie)
}

/**
 * Not ported yet. Decomp `BattleHall_Pachirisu`:
 * ```
 * PokemonCryAndMessage SPECIES_PACHIRISU, BattleHall_Text_PachirisuCry
 * End
 * ```
 */
internal object BattleHall_Pachirisu : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleHall_Pachirisu")
}

internal object BattleHall_ExpertM : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleHall.TryDifferentPokemon)
}

internal object BattleHall_Idol : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleHall.TrySameSpeciesDifferentMoves)
}

internal object BattleHall_PokefanF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleHall.CroagunkHasTwoTypes)
}

internal object BattleHall_Maid : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleHall.MysteriousMaid)
}

internal object BattleHall_BugCatcher : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(BattleHall.CompeteWithAFriend)
}

/**
 * Not ported yet. Decomp `BattleHall_OnTransition`:
 * ```
 * GetPlayerGender VAR_MAP_LOCAL_0x00
 * CallIfEq VAR_MAP_LOCAL_0x00, GENDER_MALE, BattleHall_SetSerenaAsFan
 * CallIfEq VAR_MAP_LOCAL_0x00, GENDER_FEMALE, BattleHall_SetWinstonAsFan
 * Call BattleHall_UpdateMajorNPC_GFX
 * CheckTVInterviewEligible TV_PROGRAM_SEGMENT_BATTLE_FRONTIER_FRONTLINE_NEWS_SINGLE, VAR_MAP_LOCAL_0x00
 * CallIfEq VAR_MAP_LOCAL_0x00, 0, BattleHall_HideReporter
 * End
 * ```
 */
internal object BattleHall_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleHall_OnTransition")
}

/**
 * Not ported yet. Decomp `BattleHall_RecordKeeper`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfUnset FLAG_SPOKEN_TO_BATTLE_HALL_RECORD_KEEPER, BattleHall_RecordKeeperIntro
 * GetBattleHallRecordKeeperStats 1, 2, 3, 4, VAR_BATTLE_HALL_NEXT_TOTAL_RECORD_MILESTONE, VAR_RESULT
 * GoToIfEq VAR_RESULT, 0, BattleHall_RecordKeeperReplayIntro
 * GoToIfEq VAR_RESULT, 2, BattleHall_RecordKeeperNextMilestoneInfo
 * GoToIfEq VAR_RESULT, 3, BattleHall_RecordKeeperAllMilestonesMet
 * BufferPlayerName 0
 * Message BattleHall_Text_StreakRecordIsX
 * Message BattleHall_Text_BPRewardForStreak
 * PlayFanfare SEQ_PL_POINTGET3_sseq
 * Message BattleHall_Text_PlayerReceivedBP
 * WaitFanfare
 * GoTo BattleHall_RecordKeeperEnd
 * End
 * ```
 */
internal object BattleHall_RecordKeeper : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleHall_RecordKeeper")
}

/**
 * Not ported yet. Decomp `BattleHall_SerenaWinston`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GetPlayerGender VAR_RESULT
 * GoToIfEq VAR_RESULT, GENDER_MALE, BattleHall_SerenaMessages
 * GoTo BattleHall_WinstonMessages
 * End
 * ```
 */
internal object BattleHall_SerenaWinston : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleHall_SerenaWinston")
}

/**
 * Not ported yet. Decomp `BattleHall_WinstonSerena`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GetPlayerGender VAR_RESULT
 * GoToIfEq VAR_RESULT, GENDER_FEMALE, BattleHall_WinstonMessages
 * GoTo BattleHall_SerenaMessages
 * End
 * ```
 */
internal object BattleHall_WinstonSerena : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleHall_WinstonSerena")
}

/**
 * Not ported yet. Decomp `BattleHall_MajorNPC`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * BufferPlayerName 0
 * SetVar VAR_MAP_LOCAL_0x01, VAR_OBJ_GFX_ID_1
 * GoToIfEq VAR_MAP_LOCAL_0x01, OBJ_EVENT_GFX_PLAYER_M, BattleHall_Lucas
 * GoToIfEq VAR_MAP_LOCAL_0x01, OBJ_EVENT_GFX_PLAYER_F, BattleHall_Dawn
 * GoToIfEq VAR_MAP_LOCAL_0x01, OBJ_EVENT_GFX_MOM, BattleHall_Mom
 * GoToIfEq VAR_MAP_LOCAL_0x01, OBJ_EVENT_GFX_PROF_OAK, BattleHall_Oak
 * GoToIfEq VAR_MAP_LOCAL_0x01, OBJ_EVENT_GFX_JASMINE, BattleHall_Jasmine
 * End
 * ```
 */
internal object BattleHall_MajorNPC : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleHall_MajorNPC")
}

/**
 * Not ported yet. Decomp `BattleHall_OnLoad`:
 * ```
 * GoToIfEq VAR_BATTLE_HALL_LOBBY_LOAD_ACTION, 1, BattleHall_UpdateConditionalNPCs
 * End
 * ```
 */
internal object BattleHall_OnLoad : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleHall_OnLoad")
}

/**
 * Not ported yet. Decomp `BattleHall_OnResume`:
 * ```
 * GetNumSpeciesWithBattleHallRecords VAR_MAP_LOCAL_0x00
 * CallIfGe VAR_MAP_LOCAL_0x00, 11, BattleHall_SerenaWinstonMoveCloser
 * CallIfGe VAR_MAP_LOCAL_0x00, 101, BattleHall_SerenaWinstonMoveEvenCloser
 * End
 * ```
 */
internal object BattleHall_OnResume : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port BattleHall_OnResume")
}

/** Script ids on `MAP_HEADER_BATTLE_HALL`, keyed `region:bank:map:id`. */
internal val BattleHallScripts: Map<String, Script> =
    mapOf(
        "3:2:51:1" to BattleHall_SingleAttendant,
        "3:2:51:2" to BattleHall_OnFrame_ResumeChallenge,
        "3:2:51:3" to BattleHall_OnFrame_DidntSaveBeforeQuit,
        "3:2:51:4" to BattleHall_OnFrame_ChallengeEndedCompletedRound,
        "3:2:51:5" to BattleHall_OnFrame_ChallengeEnded,
        "3:2:51:6" to BattleHall_MultiAttendant,
        "3:2:51:7" to BattleHall_Hiker,
        "3:2:51:8" to BattleHall_SnowpointNPC,
        "3:2:51:9" to BattleHall_Twin,
        "3:2:51:10" to BattleHall_Pachirisu,
        "3:2:51:11" to BattleHall_ExpertM,
        "3:2:51:12" to BattleHall_Idol,
        "3:2:51:13" to BattleHall_PokefanF,
        "3:2:51:14" to BattleHall_Maid,
        "3:2:51:15" to BattleHall_BugCatcher,
        "3:2:51:16" to BattleHall_OnTransition,
        "3:2:51:17" to BattleHall_RecordKeeper,
        "3:2:51:18" to BattleHall_SerenaWinston,
        "3:2:51:19" to BattleHall_WinstonSerena,
        "3:2:51:20" to BattleHall_MajorNPC,
        "3:2:51:21" to BattleHall_OnLoad,
        "3:2:51:22" to BattleHall_OnResume,
    )
