package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.VistaLighthouse
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object VistaLighthouse_Sailor : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(VistaLighthouse.LighthouseRepresentsSafety)
}

internal object VistaLighthouse_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(VistaLighthouse.GoingFarAwayOneDay)
}

/**
 * Not ported yet. Decomp `VistaLighthouse_Binoculars`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * BufferPlayerName 0
 * Message VistaLighthouse_Text_PlayerLookedThroughBinoculars
 * CloseMessage
 * UseVistaLighthouseBinoculars
 * ReleaseAll
 * End
 * ```
 */
internal object VistaLighthouse_Binoculars : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VistaLighthouse_Binoculars")
}

/**
 * Not ported yet. Decomp `VistaLighthouse_Volkner`:
 * ```
 * PlaySE SE_CONFIRM_sseq_3
 * LockAll
 * FacePlayer
 * Message VistaLighthouse_Text_YoureTheLatestChallenger
 * Message VistaLighthouse_Text_IWantThrillAgain
 * Message VistaLighthouse_Text_UnleashArsenalAtYou
 * CloseMessage
 * WaitTime 15, VAR_RESULT
 * GetPlayerDir VAR_RESULT
 * GoToIfEq VAR_RESULT, DIR_NORTH, VistaLighthouse_VolknerWalkToDoorNorth
 * GoToIfEq VAR_RESULT, DIR_WEST, VistaLighthouse_VolknerWalkToDoorWest
 * GoToIfEq VAR_RESULT, DIR_EAST, VistaLighthouse_VolknerWalkToDoorEast
 * End
 * ```
 */
internal object VistaLighthouse_Volkner : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port VistaLighthouse_Volkner")
}

/** Script ids on `MAP_HEADER_VISTA_LIGHTHOUSE`, keyed `region:bank:map:id`. */
internal val VistaLighthouseScripts: Map<String, Script> =
    mapOf(
        "3:0:164:1" to VistaLighthouse_Sailor,
        "3:0:164:2" to VistaLighthouse_Youngster,
        "3:0:164:3" to VistaLighthouse_Binoculars,
        "3:0:164:4" to VistaLighthouse_Volkner,
    )
