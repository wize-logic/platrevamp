package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.BattleFrontierGateToFightArea
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `BattleFrontierGateToFightArea_OnFrame_FirstEntry`:
 * ```
 * LockAll
 * SetVar VAR_BATTLE_FRONTIER_GATE_TO_FIGHT_AREA_STATE, 1
 * SetFlag FLAG_HIDE_JUBILIFE_TV_3F_GLOBAL_RANKING_ROOM_WORKER
 * SetFlag FLAG_HIDE_JUBILIFE_TV_3F_GROUP_RANKING_ROOM_WORKER
 * Call BattleFrontierGateToFightArea_AttendantsFaceSouth
 * Message BattleFrontierGateToFightArea_Text_RightThisWay
 * CloseMessage
 * Call BattleFrontierGateToFightArea_PlayerWalkToAttendant
 * Message BattleFrontierGateToFightArea_Text_BorrowVsRecorder
 * BufferPlayerName 0
 * PlayFanfare SEQ_FANFA4_sseq
 * Message BattleFrontierGateToFightArea_Text_VsRecorderWasUpgraded
 * WaitFanfare
 * Message BattleFrontierGateToFightArea_Text_AnyQuestions
 * Call BattleFrontierGateToFightArea_QuestionsMenu
 * Message BattleFrontierGateToFightArea_Text_EnjoyYourVisit
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object BattleFrontierGateToFightArea_OnFrame_FirstEntry : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleFrontierGateToFightArea_OnFrame_FirstEntry")
}

/**
 * Not ported yet. Decomp `BattleFrontierGateToFightArea_AttendantGeneral`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message BattleFrontierGateToFightArea_Text_ExplainWhichTopic
 * Call BattleFrontierGateToFightArea_QuestionsMenu
 * GoTo BattleFrontierGateToFightArea_EnjoyYourVisit
 * End
 * ```
 */
internal object BattleFrontierGateToFightArea_AttendantGeneral : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleFrontierGateToFightArea_AttendantGeneral")
}

/**
 * Not ported yet. Decomp `BattleFrontierGateToFightArea_AttendantBattleTower`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message BattleFrontierGateToFightArea_Text_ShouldIExplainBattleTower
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, BattleFrontierGateToFightArea_ExplainBattleTower
 * GoToIfEq VAR_RESULT, MENU_NO, BattleFrontierGateToFightArea_EnjoyVisitBattleTower
 * End
 * ```
 */
internal object BattleFrontierGateToFightArea_AttendantBattleTower : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleFrontierGateToFightArea_AttendantBattleTower")
}

/**
 * Not ported yet. Decomp `BattleFrontierGateToFightArea_AttendantBattleFactory`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message BattleFrontierGateToFightArea_Text_ShouldIExplainBattleFactory
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, BattleFrontierGateToFightArea_ExplainBattleFactory
 * GoToIfEq VAR_RESULT, MENU_NO, BattleFrontierGateToFightArea_EnjoyVisitBattleFactory
 * End
 * ```
 */
internal object BattleFrontierGateToFightArea_AttendantBattleFactory : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleFrontierGateToFightArea_AttendantBattleFactory")
}

/**
 * Not ported yet. Decomp `BattleFrontierGateToFightArea_AttendantBattleHall`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message BattleFrontierGateToFightArea_Text_ShouldIExplainBattleHall
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, BattleFrontierGateToFightArea_ExplainBattleHall
 * GoToIfEq VAR_RESULT, MENU_NO, BattleFrontierGateToFightArea_EnjoyVisitBattleHall
 * End
 * ```
 */
internal object BattleFrontierGateToFightArea_AttendantBattleHall : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleFrontierGateToFightArea_AttendantBattleHall")
}

/**
 * Not ported yet. Decomp `BattleFrontierGateToFightArea_AttendantBattleCastle`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message BattleFrontierGateToFightArea_Text_ShouldIExplainBattleCastle
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, BattleFrontierGateToFightArea_ExplainBattleCastle
 * GoToIfEq VAR_RESULT, MENU_NO, BattleFrontierGateToFightArea_EnjoyVisitBattleCastle
 * End
 * ```
 */
internal object BattleFrontierGateToFightArea_AttendantBattleCastle : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleFrontierGateToFightArea_AttendantBattleCastle")
}

/**
 * Not ported yet. Decomp `BattleFrontierGateToFightArea_AttendantBattleArcade`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message BattleFrontierGateToFightArea_Text_ShouldIExplainBattleArcade
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, BattleFrontierGateToFightArea_ExplainBattleArcade
 * GoToIfEq VAR_RESULT, MENU_NO, BattleFrontierGateToFightArea_EnjoyVisitBattleArcade
 * End
 * ```
 */
internal object BattleFrontierGateToFightArea_AttendantBattleArcade : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleFrontierGateToFightArea_AttendantBattleArcade")
}

internal object BattleFrontierGateToFightArea_RuinManiac : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(BattleFrontierGateToFightArea.FrontierUpAhead)
}

internal object BattleFrontierGateToFightArea_ExpertM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(BattleFrontierGateToFightArea.NoAcronymFacilities)
}

internal object BattleFrontierGateToFightArea_PokemonBreederM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(BattleFrontierGateToFightArea.VsRecorderIsNifty)
}

internal object BattleFrontierGateToFightArea_Beauty : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(BattleFrontierGateToFightArea.DreamToBattlePalmer)
}

/**
 * Not ported yet. Decomp `BattleFrontierGateToFightArea_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_BATTLE_PARK
 * End
 * ```
 */
internal object BattleFrontierGateToFightArea_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port BattleFrontierGateToFightArea_OnTransition")
}

/** Script ids on `MAP_HEADER_BATTLE_FRONTIER_GATE_TO_FIGHT_AREA`, keyed `region:bank:map:id`. */
internal val BattleFrontierGateToFightAreaScripts: Map<String, Script> =
    mapOf(
        "3:2:48:1" to BattleFrontierGateToFightArea_OnFrame_FirstEntry,
        "3:2:48:2" to BattleFrontierGateToFightArea_AttendantGeneral,
        "3:2:48:3" to BattleFrontierGateToFightArea_AttendantBattleTower,
        "3:2:48:4" to BattleFrontierGateToFightArea_AttendantBattleFactory,
        "3:2:48:5" to BattleFrontierGateToFightArea_AttendantBattleHall,
        "3:2:48:6" to BattleFrontierGateToFightArea_AttendantBattleCastle,
        "3:2:48:7" to BattleFrontierGateToFightArea_AttendantBattleArcade,
        "3:2:48:8" to BattleFrontierGateToFightArea_RuinManiac,
        "3:2:48:9" to BattleFrontierGateToFightArea_ExpertM,
        "3:2:48:10" to BattleFrontierGateToFightArea_PokemonBreederM,
        "3:2:48:11" to BattleFrontierGateToFightArea_Beauty,
        "3:2:48:12" to BattleFrontierGateToFightArea_OnTransition,
    )
