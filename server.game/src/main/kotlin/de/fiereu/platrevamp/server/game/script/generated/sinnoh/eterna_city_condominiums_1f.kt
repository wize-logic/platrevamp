package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `EternaCityCondominiums1F_ExpertM`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message EternaCityCondominiums1F_Text_WantMeToRateNicknames
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, EternaCityCondominiums1F_TryGiveNickname
 * GoTo EternaCityCondominiums1F_PleaseComeVisitAgain
 * End
 * ```
 */
internal object EternaCityCondominiums1F_ExpertM : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port EternaCityCondominiums1F_ExpertM")
}

/**
 * Not ported yet. Decomp `EternaCityCondominiums1F_NinjaBoy`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_TRADED_FOR_CHARAP_CHATOT, EternaCityCondominiums1F_DidChatotLearnChatter
 * Message EternaCityCondominiums1F_Text_AskTradeBuizelForChatot
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, EternaCityCondominiums1F_TryTrade
 * GoTo EternaCityCondominiums1F_OhOKTotallyGotIt
 * End
 * ```
 */
internal object EternaCityCondominiums1F_NinjaBoy : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port EternaCityCondominiums1F_NinjaBoy")
}

/**
 * Not ported yet. Decomp `EternaCityCondominiums1F_PokefanM`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GetTimeOfDay VAR_RESULT
 * GoToIfEq VAR_RESULT, TIMEOFDAY_LATE_NIGHT, EternaCityCondominiums1F_Mantain24HourWatchZzz
 * GoTo EternaCityCondominiums1F_ImBuildingSuperintented
 * End
 * ```
 */
internal object EternaCityCondominiums1F_PokefanM : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port EternaCityCondominiums1F_PokefanM")
}

/** Script ids on `MAP_HEADER_ETERNA_CITY_CONDOMINIUMS_1F`, keyed `region:bank:map:id`. */
internal val EternaCityCondominiums1fScripts: Map<String, Script> =
    mapOf(
        "3:0:76:1" to EternaCityCondominiums1F_ExpertM,
        "3:0:76:2" to EternaCityCondominiums1F_NinjaBoy,
        "3:0:76:3" to EternaCityCondominiums1F_PokefanM,
    )
