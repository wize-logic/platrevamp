package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `RockPeakRuins_OnTransition`:
 * ```
 * GoToIfLt VAR_ROCK_PEAK_RUINS_STATE, RUINS_STATE_DID_NOT_CATCH_REGI, RockPeakRuins_ResetState
 * End
 * ```
 */
internal object RockPeakRuins_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port RockPeakRuins_OnTransition")
}

/**
 * Not ported yet. Decomp `RockPeakRuins_Statue`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfEq VAR_ROCK_PEAK_RUINS_STATE, RUINS_STATE_CAUGHT_REGI, RockPeakRuins_CaughtRegirockStatueStoppedEmanatingPower
 * GoToIfEq VAR_ROCK_PEAK_RUINS_STATE, RUINS_STATE_DID_NOT_CATCH_REGI, RockPeakRuins_DidNotCatchRegirockStatueStoppedEmanatingPower
 * GoToIfUnset FLAG_GAME_COMPLETED, RockPeakRuins_SeemsToExudePower
 * CheckPartyHasFatefulEncounterRegigigas VAR_RESULT
 * GoToIfEq VAR_RESULT, 0, RockPeakRuins_FromSomewhereSomethingSpokeOut
 * GoToIfEq VAR_ROCK_PEAK_RUINS_STATE, RUINS_STATE_ACTIVATED_STATUE, RockPeakRuins_EncounterRegirock
 * GoToIfLt VAR_ROCK_PEAK_RUINS_STATE, RUINS_STATE_ACTIVATED_ALL_DOTS, RockPeakRuins_FromSomewhereSomethingSpokeOut
 * WaitSE SE_CONFIRM_sseq_3
 * ScrCmd_29F 1
 * SetVar VAR_ROCK_PEAK_RUINS_STATE, RUINS_STATE_ACTIVATED_STATUE
 * Message RockPeakRuins_Text_SomethingChangedInTheAir
 * GoTo RockPeakRuins_StatueEnd
 * End
 * ```
 */
internal object RockPeakRuins_Statue : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port RockPeakRuins_Statue")
}

/**
 * Not ported yet. Decomp `RockPeakRuins_DotNorthWest`:
 * ```
 * SetVar VAR_MAP_LOCAL_0x01, 1
 * GoToIfGe VAR_ROCK_PEAK_RUINS_STATE, RUINS_STATE_ACTIVATED_ALL_DOTS, RockPeakRuins_DotEnd
 * GoTo RockPeakRuins_ActivateDot
 * End
 * ```
 */
internal object RockPeakRuins_DotNorthWest : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port RockPeakRuins_DotNorthWest")
}

/**
 * Not ported yet. Decomp `RockPeakRuins_DotNorthEast`:
 * ```
 * SetVar VAR_MAP_LOCAL_0x02, 1
 * GoToIfGe VAR_ROCK_PEAK_RUINS_STATE, RUINS_STATE_ACTIVATED_ALL_DOTS, RockPeakRuins_DotEnd
 * GoTo RockPeakRuins_ActivateDot
 * End
 * ```
 */
internal object RockPeakRuins_DotNorthEast : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port RockPeakRuins_DotNorthEast")
}

/**
 * Not ported yet. Decomp `RockPeakRuins_DotWest`:
 * ```
 * SetVar VAR_MAP_LOCAL_0x03, 1
 * GoToIfGe VAR_ROCK_PEAK_RUINS_STATE, RUINS_STATE_ACTIVATED_ALL_DOTS, RockPeakRuins_DotEnd
 * GoTo RockPeakRuins_ActivateDot
 * End
 * ```
 */
internal object RockPeakRuins_DotWest : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port RockPeakRuins_DotWest")
}

/**
 * Not ported yet. Decomp `RockPeakRuins_DotMiddle`:
 * ```
 * SetVar VAR_MAP_LOCAL_0x04, 1
 * GoToIfGe VAR_ROCK_PEAK_RUINS_STATE, RUINS_STATE_ACTIVATED_ALL_DOTS, RockPeakRuins_DotEnd
 * GoTo RockPeakRuins_ActivateDot
 * End
 * ```
 */
internal object RockPeakRuins_DotMiddle : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port RockPeakRuins_DotMiddle")
}

/**
 * Not ported yet. Decomp `RockPeakRuins_DotEast`:
 * ```
 * SetVar VAR_MAP_LOCAL_0x05, 1
 * GoToIfGe VAR_ROCK_PEAK_RUINS_STATE, RUINS_STATE_ACTIVATED_ALL_DOTS, RockPeakRuins_DotEnd
 * GoTo RockPeakRuins_ActivateDot
 * End
 * ```
 */
internal object RockPeakRuins_DotEast : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port RockPeakRuins_DotEast")
}

/**
 * Not ported yet. Decomp `RockPeakRuins_DotSouthWest`:
 * ```
 * SetVar VAR_MAP_LOCAL_0x06, 1
 * GoToIfGe VAR_ROCK_PEAK_RUINS_STATE, RUINS_STATE_ACTIVATED_ALL_DOTS, RockPeakRuins_DotEnd
 * GoTo RockPeakRuins_ActivateDot
 * End
 * ```
 */
internal object RockPeakRuins_DotSouthWest : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port RockPeakRuins_DotSouthWest")
}

/**
 * Not ported yet. Decomp `RockPeakRuins_DotSouthEast`:
 * ```
 * SetVar VAR_MAP_LOCAL_0x07, 1
 * GoToIfGe VAR_ROCK_PEAK_RUINS_STATE, RUINS_STATE_ACTIVATED_ALL_DOTS, RockPeakRuins_DotEnd
 * GoTo RockPeakRuins_ActivateDot
 * End
 * ```
 */
internal object RockPeakRuins_DotSouthEast : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port RockPeakRuins_DotSouthEast")
}

/** Script ids on `MAP_HEADER_ROCK_PEAK_RUINS`, keyed `region:bank:map:id`. */
internal val RockPeakRuinsScripts: Map<String, Script> =
    mapOf(
        "3:2:80:1" to RockPeakRuins_OnTransition,
        "3:2:80:2" to RockPeakRuins_Statue,
        "3:2:80:3" to RockPeakRuins_DotNorthWest,
        "3:2:80:4" to RockPeakRuins_DotNorthEast,
        "3:2:80:5" to RockPeakRuins_DotWest,
        "3:2:80:6" to RockPeakRuins_DotMiddle,
        "3:2:80:7" to RockPeakRuins_DotEast,
        "3:2:80:8" to RockPeakRuins_DotSouthWest,
        "3:2:80:9" to RockPeakRuins_DotSouthEast,
    )
