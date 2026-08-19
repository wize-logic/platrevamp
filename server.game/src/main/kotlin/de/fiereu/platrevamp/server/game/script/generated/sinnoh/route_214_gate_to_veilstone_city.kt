package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route214GateToVeilstoneCity_MiddleAgedMan`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GetUnownFormsSeenCount VAR_MAP_LOCAL_0x00
 * GoToIfGe VAR_MAP_LOCAL_0x00, 26, Route214GateToVeilstoneCity_ThatRuinManiac
 * Message Route214GateToVeilstoneCity_Text_RouteIsChewedUp
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object Route214GateToVeilstoneCity_MiddleAgedMan : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port Route214GateToVeilstoneCity_MiddleAgedMan")
}

/**
 * Not ported yet. Decomp `Route214GateToVeilstoneCity_OnTransition`:
 * ```
 * GetRandom VAR_RANDOM_INTERVIEW_QUESTION, 4
 * CheckTVInterviewEligible TV_PROGRAM_SEGMENT_IN_YOUR_FACE_INTERVIEW_QUESTION_1, VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, FALSE, Route214GateToVeilstoneCity_HideReporter
 * CheckTVInterviewEligible TV_PROGRAM_SEGMENT_IN_YOUR_FACE_INTERVIEW_QUESTION_2, VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, FALSE, Route214GateToVeilstoneCity_HideReporter
 * CheckTVInterviewEligible TV_PROGRAM_SEGMENT_IN_YOUR_FACE_INTERVIEW_QUESTION_3, VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, FALSE, Route214GateToVeilstoneCity_HideReporter
 * CheckTVInterviewEligible TV_PROGRAM_SEGMENT_IN_YOUR_FACE_INTERVIEW_QUESTION_4, VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, FALSE, Route214GateToVeilstoneCity_HideReporter
 * ClearFlag FLAG_HIDE_ROUTE_214_GATE_TO_VEILSTONE_CITY_REPORTER
 * End
 * ```
 */
internal object Route214GateToVeilstoneCity_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port Route214GateToVeilstoneCity_OnTransition")
}

/** Script ids on `MAP_HEADER_ROUTE_214_GATE_TO_VEILSTONE_CITY`, keyed `region:bank:map:id`. */
internal val Route214GateToVeilstoneCityScripts: Map<String, Script> =
    mapOf(
        "3:1:125:1" to Route214GateToVeilstoneCity_MiddleAgedMan,
        "3:1:125:2" to Route214GateToVeilstoneCity_OnTransition,
    )
