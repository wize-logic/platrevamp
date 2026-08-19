package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `CanalaveCityHarborInn_OnTransition`:
 * ```
 * SetFlag FLAG_HIDE_CANALAVE_CITY_HARBOR_INN_GYM_GUIDE
 * GoToIfUnset FLAG_CAUGHT_DARKRAI, CanalaveCityHarborInn_CheckGameCompleted
 * End
 * ```
 */
internal object CanalaveCityHarborInn_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CanalaveCityHarborInn_OnTransition")
}

/**
 * Not ported yet. Decomp `CanalaveCityHarborInn_OnFrame_Sleep`:
 * ```
 * LockAll
 * WaitTime 30, VAR_RESULT
 * Message CanalaveCityHarborInn_Text_ReservationForYou
 * CloseMessage
 * ApplyMovement LOCALID_GYM_GUIDE, CanalaveCityHarborInn_Movement_GymGuideWalkToBed
 * ApplyMovement LOCALID_PLAYER, CanalaveCityHarborInn_Movement_PlayerLayDownOnBed
 * WaitMovement
 * WaitTime 15, VAR_RESULT
 * BufferPlayerName 0
 * Message CanalaveCityHarborInn_Text_PlayerLayDown
 * CloseMessage
 * PlaySE SEQ_SE_DP_MAZYO2_sseq
 * SetFlag FLAG_TRAVELED_TO_NEWMOON_ISLAND
 * SetFlag FLAG_HIDE_CANALAVE_CITY_HARBOR_INN_GYM_GUIDE
 * SetVar VAR_DARKRAI_EVENT_STATE, 2
 * FadeScreenOut FADE_SCREEN_SPEED_MEDIUM
 * WaitFadeScreen
 * FadeScreenIn FADE_SCREEN_SPEED_MEDIUM
 * WaitFadeScreen
 * FadeScreenOut FADE_SCREEN_SPEED_MEDIUM
 * WaitFadeScreen
 * FadeScreenIn FADE_SCREEN_SPEED_MEDIUM
 * WaitFadeScreen
 * FadeScreenOut FADE_SCREEN_SPEED_SLOW
 * WaitFadeScreen
 * WaitTime 120, VAR_RESULT
 * Warp MAP_HEADER_NEWMOON_ISLAND, 152, 277, DIR_SOUTH
 * FadeScreenIn FADE_SCREEN_SPEED_SLOW
 * WaitFadeScreen
 * ReleaseAll
 * End
 * ```
 */
internal object CanalaveCityHarborInn_OnFrame_Sleep : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CanalaveCityHarborInn_OnFrame_Sleep")
}

/**
 * Not ported yet. Decomp `CanalaveCityHarborInn_OnFrame_Awaken`:
 * ```
 * LockAll
 * Call CanalaveCityHarborInn_ResetOrFinishDarkraiEvent
 * ScrCmd_2B5 MAP_HEADER_CANALAVE_CITY, 58, 714
 * PlayFanfare SEQ_ASA_sseq
 * WaitFanfare
 * BufferPlayerName 0
 * Message CanalaveCityHarborInn_Text_PlayerAwakened
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object CanalaveCityHarborInn_OnFrame_Awaken : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port CanalaveCityHarborInn_OnFrame_Awaken")
}

/** Script ids on `MAP_HEADER_CANALAVE_CITY_HARBOR_INN`, keyed `region:bank:map:id`. */
internal val CanalaveCityHarborInnScripts: Map<String, Script> =
    mapOf(
        "3:0:43:1" to CanalaveCityHarborInn_OnTransition,
        "3:0:43:2" to CanalaveCityHarborInn_OnFrame_Sleep,
        "3:0:43:3" to CanalaveCityHarborInn_OnFrame_Awaken,
    )
