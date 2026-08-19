package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `HearthomeCityDPGymElevatorRoom2_OnTransition`:
 * ```
 * InitPersistedMapFeaturesForHearthomeGym
 * End
 * ```
 */
internal object HearthomeCityDPGymElevatorRoom2_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port HearthomeCityDPGymElevatorRoom2_OnTransition")
}

/**
 * Not ported yet. Decomp `HearthomeCityDPGymElevatorRoom2_CoordEvent_MoveLift`:
 * ```
 * MoveHearthomeGymDPLift
 * End
 * ```
 */
internal object HearthomeCityDPGymElevatorRoom2_CoordEvent_MoveLift : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port HearthomeCityDPGymElevatorRoom2_CoordEvent_MoveLift")
}

/**
 * Not ported yet. Decomp `HearthomeCityDPGymElevatorRoom2_BgSignCorrect`:
 * ```
 * LockAll
 * PlaySE SEQ_SE_DP_UG_020_sseq
 * Message HearthomeCityDPGymElevatorRoom2_Text_Correct
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object HearthomeCityDPGymElevatorRoom2_BgSignCorrect : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port HearthomeCityDPGymElevatorRoom2_BgSignCorrect")
}

/**
 * Not ported yet. Decomp `HearthomeCityDPGymElevatorRoom2_BgSignQuestion`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * Message HearthomeCityDPGymElevatorRoom2_Text_WhatsFirstRoomsAnswer
 * PlaySE SEQ_SE_DP_MAZYO4_sseq
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object HearthomeCityDPGymElevatorRoom2_BgSignQuestion : Script {
  override suspend fun run(ctx: ScriptContext) =
      TODO("port HearthomeCityDPGymElevatorRoom2_BgSignQuestion")
}

/** Script ids on `MAP_HEADER_HEARTHOME_CITY_DP_GYM_ELEVATOR_ROOM_2`, keyed `region:bank:map:id`. */
internal val HearthomeCityDpGymElevatorRoom2Scripts: Map<String, Script> =
    mapOf(
        "3:0:95:1" to HearthomeCityDPGymElevatorRoom2_OnTransition,
        "3:0:95:2" to HearthomeCityDPGymElevatorRoom2_CoordEvent_MoveLift,
        "3:0:95:3" to HearthomeCityDPGymElevatorRoom2_BgSignCorrect,
        "3:0:95:4" to HearthomeCityDPGymElevatorRoom2_BgSignQuestion,
    )
