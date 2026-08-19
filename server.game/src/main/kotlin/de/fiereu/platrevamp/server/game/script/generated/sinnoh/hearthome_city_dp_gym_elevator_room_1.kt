package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `HearthomeCityDPGymElevatorRoom1_OnTransition`:
 * ```
 * InitPersistedMapFeaturesForHearthomeGym
 * End
 * ```
 */
internal object HearthomeCityDPGymElevatorRoom1_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port HearthomeCityDPGymElevatorRoom1_OnTransition")
}

/**
 * Not ported yet. Decomp `HearthomeCityDPGymElevatorRoom1_CoordEvent_MoveLift`:
 * ```
 * MoveHearthomeGymDPLift
 * End
 * ```
 */
internal object HearthomeCityDPGymElevatorRoom1_CoordEvent_MoveLift : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port HearthomeCityDPGymElevatorRoom1_CoordEvent_MoveLift")
}

/**
 * Not ported yet. Decomp `HearthomeCityDPGymElevatorRoom1_BgSignCorrect`:
 * ```
 * LockAll
 * PlaySE SEQ_SE_DP_UG_020_sseq
 * Message HearthomeCityDPGymElevatorRoom1_Text_Correct
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object HearthomeCityDPGymElevatorRoom1_BgSignCorrect : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port HearthomeCityDPGymElevatorRoom1_BgSignCorrect")
}

/**
 * Not ported yet. Decomp `HearthomeCityDPGymElevatorRoom1_BgSignQuestion`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * Message HearthomeCityDPGymElevatorRoom1_Text_WhatIs3Times13
 * PlaySE SEQ_SE_DP_MAZYO4_sseq
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object HearthomeCityDPGymElevatorRoom1_BgSignQuestion : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port HearthomeCityDPGymElevatorRoom1_BgSignQuestion")
}

/** Script ids on `MAP_HEADER_HEARTHOME_CITY_DP_GYM_ELEVATOR_ROOM_1`, keyed `region:bank:map:id`. */
internal val HearthomeCityDpGymElevatorRoom1Scripts: Map<String, Script> =
    mapOf(
        "3:0:93:1" to HearthomeCityDPGymElevatorRoom1_OnTransition,
        "3:0:93:2" to HearthomeCityDPGymElevatorRoom1_CoordEvent_MoveLift,
        "3:0:93:3" to HearthomeCityDPGymElevatorRoom1_BgSignCorrect,
        "3:0:93:4" to HearthomeCityDPGymElevatorRoom1_BgSignQuestion,
    )
