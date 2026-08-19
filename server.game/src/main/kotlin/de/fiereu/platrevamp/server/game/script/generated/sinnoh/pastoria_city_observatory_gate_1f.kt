package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `PastoriaCityObservatoryGate1F_CashierM`:
 * ```
 * End
 * ```
 */
internal object PastoriaCityObservatoryGate1F_CashierM : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PastoriaCityObservatoryGate1F_CashierM")
}

/**
 * Not ported yet. Decomp `PastoriaCityObservatoryGate1F_CoordEvent_TryStartSafariGame`:
 * ```
 * LockAll
 * ApplyMovement LOCALID_PLAYER, PastoriaCityObservatoryGate1F_Movement_PlayerWalkOnSpotWest
 * WaitMovement
 * GetPlayerMapPos VAR_MAP_LOCAL_0x00, VAR_MAP_LOCAL_0x01
 * CallIfEq VAR_MAP_LOCAL_0x00, 5, PastoriaCityObservatoryGate1F_PlayerWalkWest
 * ShowMoney 20, 2
 * Message PastoriaCityObservatoryGate1F_Text_AskPlaySafariGame
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, PastoriaCityObservatoryGate1F_CheckRoomForPokemon
 * GoToIfEq VAR_RESULT, MENU_NO, PastoriaCityObservatoryGate1F_DontPlaySafariGame
 * End
 * ```
 */
internal object PastoriaCityObservatoryGate1F_CoordEvent_TryStartSafariGame : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port PastoriaCityObservatoryGate1F_CoordEvent_TryStartSafariGame")
}

/**
 * Not ported yet. Decomp `PastoriaCityObservatoryGate1F_OnFrame_TryExitEarly`:
 * ```
 * LockAll
 * Message PastoriaCityObservatoryGate1F_Text_AskExitGreatMarsh
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, PastoriaCityObservatoryGate1F_ExitGreatMarsh
 * GoToIfEq VAR_RESULT, MENU_NO, PastoriaCityObservatoryGate1F_ReturnToGreatMarsh
 * End
 * ```
 */
internal object PastoriaCityObservatoryGate1F_OnFrame_TryExitEarly : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port PastoriaCityObservatoryGate1F_OnFrame_TryExitEarly")
}

/**
 * Not ported yet. Decomp `PastoriaCityObservatoryGate1F_OnFrame_GameEnded`:
 * ```
 * LockAll
 * ApplyMovement LOCALID_PLAYER, PastoriaCityObservatoryGate1F_Movement_PlayerExitGreatMarsh
 * WaitMovement
 * SetVar VAR_SAFARI_GAME_STATE, 0
 * GetCurrentSafariGameCaughtNum VAR_MAP_LOCAL_0x02
 * GoToIfGe VAR_MAP_LOCAL_0x02, 5, PastoriaCityObservatoryGate1F_TryGiveMatchupchecker
 * ReleaseAll
 * End
 * ```
 */
internal object PastoriaCityObservatoryGate1F_OnFrame_GameEnded : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port PastoriaCityObservatoryGate1F_OnFrame_GameEnded")
}

/**
 * Not ported yet. Decomp `PastoriaCityObservatoryGate1F_CashierF`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message PastoriaCityObservatoryGate1F_Text_IsThisFirstSafariGame
 * ShowYesNoMenu VAR_RESULT
 * GoToIfEq VAR_RESULT, MENU_YES, PastoriaCityObservatoryGate1F_ExplainSafariGame
 * GoToIfEq VAR_RESULT, MENU_NO, PastoriaCityObservatoryGate1F_EnjoySafariGame
 * End
 * ```
 */
internal object PastoriaCityObservatoryGate1F_CashierF : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PastoriaCityObservatoryGate1F_CashierF")
}

/**
 * Not ported yet. Decomp `PastoriaCityObservatoryGate1F_Cowgirl`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_PASTORIA_CITY_OBSERVATORY_GATE_1F_MATCHUPCHECKER, PastoriaCityObservatoryGate1F_ExplainMatchupChecker
 * Message PastoriaCityObservatoryGate1F_Text_CaptureFivePokemon
 * GoTo PastoriaCityObservatoryGate1F_CowgirlEnd
 * End
 * ```
 */
internal object PastoriaCityObservatoryGate1F_Cowgirl : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port PastoriaCityObservatoryGate1F_Cowgirl")
}

/**
 * Not ported yet. Decomp `PastoriaCityObservatoryGate1F_OnTransition`:
 * ```
 * End
 * ```
 */
internal object PastoriaCityObservatoryGate1F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port PastoriaCityObservatoryGate1F_OnTransition")
}

/** Script ids on `MAP_HEADER_PASTORIA_CITY_OBSERVATORY_GATE_1F`, keyed `region:bank:map:id`. */
internal val PastoriaCityObservatoryGate1fScripts: Map<String, Script> =
    mapOf(
        "3:0:125:1" to PastoriaCityObservatoryGate1F_CashierM,
        "3:0:125:2" to PastoriaCityObservatoryGate1F_CoordEvent_TryStartSafariGame,
        "3:0:125:3" to PastoriaCityObservatoryGate1F_OnFrame_TryExitEarly,
        "3:0:125:4" to PastoriaCityObservatoryGate1F_OnFrame_GameEnded,
        "3:0:125:5" to PastoriaCityObservatoryGate1F_CashierF,
        "3:0:125:6" to PastoriaCityObservatoryGate1F_Cowgirl,
        "3:0:125:7" to PastoriaCityObservatoryGate1F_OnTransition,
    )
