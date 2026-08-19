package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.JubilifeTv3f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `JubilifeTV3F_Beauty1`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * ApplyMovement LOCALID_BEAUTY_1, JubilifeTV3F_Movement_BeautyFaceEastGroupRankingRoom
 * WaitMovement
 * Message JubilifeTV3F_Text_ClosestToStairsIsGroupRankingRoom
 * CloseMessage
 * WaitTime 8, VAR_RESULT
 * ApplyMovement LOCALID_BEAUTY_1, JubilifeTV3F_Movement_BeautyFaceWestGlobalRankingRoom
 * WaitMovement
 * Message JubilifeTV3F_Text_OppositeSideIsGlobalRankingRoom
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object JubilifeTV3F_Beauty1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeTV3F_Beauty1")
}

internal object JubilifeTV3F_Beauty2 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeTv3f.JubilifeTV3F_Text_BetterOddsOfWinningLottery)
}

internal object JubilifeTV3F_GymGuide1 : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeTv3f.JubilifeTV3F_Text_RecordsAreFineThings)
}

/**
 * Not ported yet. Decomp `JubilifeTV3F_GymGuide2`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message JubilifeTV3F_Text_TellMeYourOpinionOnTV
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, JubilifeTV3F_ChooseCustomMessageWords
 * GoTo JubilifeTV3F_OhAllRight
 * ```
 */
internal object JubilifeTV3F_GymGuide2 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeTV3F_GymGuide2")
}

/** Script ids on `MAP_HEADER_JUBILIFE_TV_3F`, keyed `region:bank:map:id`. */
internal val JubilifeTv3fScripts: Map<String, Script> =
    mapOf(
        "3:0:13:1" to JubilifeTV3F_Beauty1,
        "3:0:13:2" to JubilifeTV3F_Beauty2,
        "3:0:13:3" to JubilifeTV3F_GymGuide1,
        "3:0:13:4" to JubilifeTV3F_GymGuide2,
    )
