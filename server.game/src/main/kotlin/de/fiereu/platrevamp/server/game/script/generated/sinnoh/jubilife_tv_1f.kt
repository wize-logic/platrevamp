package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.JubilifeTv1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `JubilifeTV1F_Dummy1`:
 * ```
 * End
 * ```
 */
internal object JubilifeTV1F_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeTV1F_Dummy1")
}

internal object JubilifeTV1F_GymGuide : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeTv1f.JubilifeTV1F_Text_TryDressingUpPokemon)
}

/**
 * Not ported yet. Decomp `JubilifeTV1F_Dummy3`:
 * ```
 * End
 * ```
 */
internal object JubilifeTV1F_Dummy3 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeTV1F_Dummy3")
}

/**
 * Not ported yet. Decomp `JubilifeTV1F_AceTrainerSnowF`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfNe VAR_LOTTERY_PRIZE_ITEM, 0, JubilifeTV1F_GiveStoredLotteryPrize
 * GoToIfSet FLAG_DAILY_RECEIVED_LOTTERY_PRIZE, JubilifeTV1F_AlreadyDrawnTicketToday
 * GoToIfSet FLAG_DAILY_CHECKED_LUCKY_NUMBER, JubilifeTV1F_AskCheckLuckyNumberAgain
 * Message JubilifeTV1F_Text_ThisIsLotteryCorner
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, JubilifeTV1F_CheckTodaysLuckyNumber
 * GoTo JubilifeTV1F_PleaseVisitAgain
 * ```
 */
internal object JubilifeTV1F_AceTrainerSnowF : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeTV1F_AceTrainerSnowF")
}

internal object JubilifeTV1F_Beauty : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeTv1f.JubilifeTV1F_Text_TheyKeepTrackOfRecords)
}

internal object JubilifeTV1F_MiddleAgedMan : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeTv1f.JubilifeTV1F_Text_CommercialsShownOnTV)
}

/**
 * Not ported yet. Decomp `JubilifeTV1F_Dummy7`:
 * ```
 * End
 * ```
 */
internal object JubilifeTV1F_Dummy7 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeTV1F_Dummy7")
}

/**
 * Not ported yet. Decomp `JubilifeTV1F_OnTransition`:
 * ```
 * End
 * ```
 */
internal object JubilifeTV1F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeTV1F_OnTransition")
}

internal object JubilifeTV1F_AceTrainerM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeTv1f.JubilifeTV1F_Text_InterviewsAllSortsOfTrainers)
}

/** Script ids on `MAP_HEADER_JUBILIFE_TV_1F`, keyed `region:bank:map:id`. */
internal val JubilifeTv1fScripts: Map<String, Script> =
    mapOf(
        "3:0:11:1" to JubilifeTV1F_Dummy1,
        "3:0:11:2" to JubilifeTV1F_GymGuide,
        "3:0:11:3" to JubilifeTV1F_Dummy3,
        "3:0:11:4" to JubilifeTV1F_AceTrainerSnowF,
        "3:0:11:5" to JubilifeTV1F_Beauty,
        "3:0:11:6" to JubilifeTV1F_MiddleAgedMan,
        "3:0:11:7" to JubilifeTV1F_Dummy7,
        "3:0:11:8" to JubilifeTV1F_OnTransition,
        "3:0:11:9" to JubilifeTV1F_AceTrainerM,
    )
