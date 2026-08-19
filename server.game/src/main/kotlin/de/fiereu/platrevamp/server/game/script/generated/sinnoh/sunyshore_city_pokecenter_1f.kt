package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SunyshoreCityPokecenter1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SunyshoreCityPokecenter1F_Nurse`:
 * ```
 * Common_CallPokecenterNurse LOCALID_SUNYSHORE_NURSE
 * End
 * ```
 */
internal object SunyshoreCityPokecenter1F_Nurse : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreCityPokecenter1F_Nurse")
}

internal object SunyshoreCityPokecenter1F_OldMan : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(SunyshoreCityPokecenter1f.SunyshoreCityPokecenter1F_Text_DreamedBecomingGymLeader)
}

/**
 * Not ported yet. Decomp `SunyshoreCityPokecenter1F_NinjaBoy`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfBadgeAcquired BADGE_ID_BEACON, SunyshoreCityPokecenter1F_AwesomelyCoolEightBadges
 * Message SunyshoreCityPokecenter1F_Text_ReallyCoolSevenBadges
 * WaitButton
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object SunyshoreCityPokecenter1F_NinjaBoy : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SunyshoreCityPokecenter1F_NinjaBoy")
}

internal object SunyshoreCityPokecenter1F_MiddleAgedMan : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(SunyshoreCityPokecenter1f.SunyshoreCityPokecenter1F_Text_RoadsOutOfSolarPanels)
}

/** Script ids on `MAP_HEADER_SUNYSHORE_CITY_POKECENTER_1F`, keyed `region:bank:map:id`. */
internal val SunyshoreCityPokecenter1fScripts: Map<String, Script> =
    mapOf(
        "3:0:151:1" to SunyshoreCityPokecenter1F_Nurse,
        "3:0:151:2" to SunyshoreCityPokecenter1F_OldMan,
        "3:0:151:3" to SunyshoreCityPokecenter1F_NinjaBoy,
        "3:0:151:4" to SunyshoreCityPokecenter1F_MiddleAgedMan,
    )
