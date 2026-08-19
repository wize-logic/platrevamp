package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.JubilifeTv2f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object JubilifeTV2F_Idol : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeTv2f.JubilifeTV2F_Text_WhatAccessoriesWillGoWell)
}

/**
 * Not ported yet. Decomp `JubilifeTV2F_GymGuide`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * GoToIfSet FLAG_RECEIVED_JUBILIFE_TV_2F_ACCESSORY_STARTER_MASK, JubilifeTV2F_IHopeYouCollectAccessories
 * GetPlayerStarterSpecies VAR_RESULT
 * CallIfEq VAR_RESULT, SPECIES_TURTWIG, JubilifeTV2F_SetAccessoryTurtwigMask
 * CallIfEq VAR_RESULT, SPECIES_CHIMCHAR, JubilifeTV2F_SetAccessoryChimcharMask
 * CallIfEq VAR_RESULT, SPECIES_PIPLUP, JubilifeTV2F_SetAccessoryPiplupMask
 * SetVar VAR_JUBILIFE_TV_2F_ACCESSORY_STARTER_MASK, VAR_0x8004
 * BufferAccessoryNameWithArticle 0, VAR_0x8004
 * Message JubilifeTV2F_Text_GiftForFutureStar
 * SetVar VAR_0x8005, 1
 * Common_GiveAccessoryWaitForConfirm
 * SetFlag FLAG_RECEIVED_JUBILIFE_TV_2F_ACCESSORY_STARTER_MASK
 * CloseMessage
 * ReleaseAll
 * End
 * ```
 */
internal object JubilifeTV2F_GymGuide : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeTV2F_GymGuide")
}

internal object JubilifeTV2F_Roughneck : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(JubilifeTv2f.JubilifeTV2F_Text_FittingRoomAtTheBack)
}

/**
 * Not ported yet. Decomp `JubilifeTV2F_OnTransition`:
 * ```
 * CheckTVInterviewEligible TV_PROGRAM_SEGMENT_RIGHT_ON_PHOTO_CORNER, VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, 0, JubilifeTV2F_SetFlagHideReporter
 * ClearFlag FLAG_HIDE_JUBILIFE_TV_2F_REPORTER
 * End
 * ```
 */
internal object JubilifeTV2F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port JubilifeTV2F_OnTransition")
}

/** Script ids on `MAP_HEADER_JUBILIFE_TV_2F`, keyed `region:bank:map:id`. */
internal val JubilifeTv2fScripts: Map<String, Script> =
    mapOf(
        "3:0:12:1" to JubilifeTV2F_Idol,
        "3:0:12:2" to JubilifeTV2F_GymGuide,
        "3:0:12:3" to JubilifeTV2F_Roughneck,
        "3:0:12:4" to JubilifeTV2F_OnTransition,
    )
