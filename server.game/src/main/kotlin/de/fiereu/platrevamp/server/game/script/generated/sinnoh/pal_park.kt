package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `PalPark_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_PAL_PARK
 * End
 * ```
 */
internal object PalPark_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PalPark_OnTransition")
}

/**
 * Not ported yet. Decomp `PalPark_OnFrame_Countdown`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * MessageInstant PalPark_Text_LetTheCountdownBegin
 * WaitTime 30, VAR_RESULT
 * MessageInstant PalPark_Text_Three
 * PlaySE SEQ_SE_DP_DECIDE_sseq
 * WaitTime 30, VAR_RESULT
 * MessageInstant PalPark_Text_Two
 * PlaySE SEQ_SE_DP_DECIDE_sseq
 * WaitTime 30, VAR_RESULT
 * MessageInstant PalPark_Text_One
 * PlaySE SEQ_SE_DP_DECIDE_sseq
 * WaitTime 30, VAR_RESULT
 * MessageInstant PalPark_Text_Start
 * PlaySE SEQ_SE_DP_CON_016_sseq
 * WaitTime 30, VAR_RESULT
 * SetInCatchingShowFlag
 * SetVar VAR_PAL_PARK_STATE, 1
 * SetFlag FLAG_ALT_MUSIC_PAL_PARK
 * PlayMusic SEQ_D_SAFARI_sseq
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object PalPark_OnFrame_Countdown : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PalPark_OnFrame_Countdown")
}

/**
 * Not ported yet. Decomp `PalPark_CoordEvent_CaughtAllPokemon`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * PlaySE SEQ_SE_DP_PINPON_sseq
 * BufferPlayerName 0
 * Message PalPark_Text_DingDongCongratulations
 * PlayMusic SEQ_SILENCE_FIELD_sseq_1
 * PlayFanfare SEQ_FANFA4_sseq
 * WaitFanfare
 * CloseMessage
 * ReleaseAll
 * SetVar VAR_PAL_PARK_STATE, 1
 * Call PalPark_ClearFlagAndWarpOut
 * End
 * ```
 */
internal object PalPark_CoordEvent_CaughtAllPokemon : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PalPark_CoordEvent_CaughtAllPokemon")
}

/**
 * Not ported yet. Decomp `PalPark_RetireFromMenu`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * Message PalPark_Text_WouldYouLikeToRetire
 * ShowYesNoMenu VAR_RESULT
 * CloseMessage
 * GoToIfEq VAR_RESULT, MENU_YES, PalPark_RetireFromMenu_WarpOut
 * ReleaseAll
 * End
 * ```
 */
internal object PalPark_RetireFromMenu : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PalPark_RetireFromMenu")
}

/**
 * Not ported yet. Decomp `PalPark_CoordEvent_RetireFromGate`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * Call PalPark_AskPlayerRetireFromCatchingShow
 * CloseMessage
 * GoToIfEq VAR_RESULT, FALSE, PalPark_PlayerWalkNorth
 * SetVar VAR_PAL_PARK_STATE, 2
 * ReleaseAll
 * Call PalPark_ClearFlagAndWarpOut
 * End
 * ```
 */
internal object PalPark_CoordEvent_RetireFromGate : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PalPark_CoordEvent_RetireFromGate")
}

/**
 * Not ported yet. Decomp `PalPark_Worker`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Call PalPark_AskPlayerRetireFromCatchingShow
 * CloseMessage
 * GoToIfEq VAR_RESULT, FALSE, PalPark_WorkerWalkOnSpotWest
 * SetVar VAR_PAL_PARK_STATE, 2
 * ReleaseAll
 * Call PalPark_ClearFlagAndWarpOut
 * End
 * ```
 */
internal object PalPark_Worker : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PalPark_Worker")
}

/** Script ids on `MAP_HEADER_PAL_PARK`, keyed `region:bank:map:id`. */
internal val PalParkScripts: Map<String, Script> =
    mapOf(
        "3:0:251:1" to PalPark_OnTransition,
        "3:0:251:2" to PalPark_OnFrame_Countdown,
        "3:0:251:3" to PalPark_CoordEvent_CaughtAllPokemon,
        "3:0:251:4" to PalPark_RetireFromMenu,
        "3:0:251:5" to PalPark_CoordEvent_RetireFromGate,
        "3:0:251:6" to PalPark_Worker,
    )
