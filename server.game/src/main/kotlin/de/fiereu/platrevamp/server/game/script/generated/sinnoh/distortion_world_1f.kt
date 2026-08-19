package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.DistortionWorld1f
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

/**
 * The decomp's `InitPersistedMapFeaturesForDistortionWorld`. The fused client
 * writes that save id from the map header; this side has nothing to store.
 */
internal object DistortionWorld1F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object DistortionWorld1F_Portal : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (!ctx.askYesNo(DistortionWorld1f.DistortionWorld1F_Text_ReturnToSpearPillar)) return
    ctx.say(DistortionWorld1f.DistortionWorld1F_Text_PlayerHeadedForSpearPillar)
    ctx.setPartyGiratinaForm(DistortionWorld.FORM_ALTERED)
    ctx.warp(
        DistortionWorld.REGION,
        DistortionWorld.SPEAR_PILLAR_DISTORTED_BANK,
        DistortionWorld.SPEAR_PILLAR_DISTORTED_MAP,
        PORTAL_RETURN_X,
        PORTAL_RETURN_Y,
        DistortionWorld.SOUTH,
    )
  }
}

/**
 * First arrival. Cynthia and the Giratina shadow are DistWorld overlay objects
 * (local ids 128+); the fused client has no handler for those, so the walk is
 * the player's and the words are Cynthia's. The shadow start/finish is visual.
 */
internal object DistortionWorld1F_OnFrame_FirstEntry : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveSelf(MovementStep.WALK_LEFT, MovementStep.DELAY_8, MovementStep.FACE_RIGHT)
    ctx.say(DistortionWorld1f.DistortionWorld1F_Text_ThisPlace)
    ctx.say(DistortionWorld1f.DistortionWorld1F_Text_SpaceCalledDistortionWorld)
    ctx.say(DistortionWorld1f.DistortionWorld1F_Text_LetsFindGiratina)
    ctx.moveSelf(MovementStep.DELAY_8, MovementStep.FACE_DOWN)
    ctx.say(DistortionWorld1f.DistortionWorld1F_Text_ThatWasGiratina)
    ctx.moveSelf(MovementStep.FACE_DOWN)
    ctx.say(DistortionWorld1f.DistortionWorld1F_Text_WeHaveToHurry)
    ctx.setVar(SinnohVars.VAR_DISTORTION_WORLD_PROGRESS, DistortionWorld.PROGRESS_ENTERED_1F)
  }
}

internal object DistortionWorld1F_CoordEvent_CynthiaElevator : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(DistortionWorld1f.DistortionWorld1F_Text_SlabMovesIfYouStep)
}

internal object DistortionWorld1F_CynthiaElevator : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(DistortionWorld1f.DistortionWorld1F_Text_WhyIsGroundColoredDifferently)
}

/** Script ids on `MAP_HEADER_DISTORTION_WORLD_1F`, keyed `region:bank:map:id`. */
internal val DistortionWorld1fScripts: Map<String, Script> =
    mapOf(
        "3:2:61:1" to DistortionWorld1F_OnTransition,
        "3:2:61:2" to DistortionWorld1F_Portal,
        "3:2:61:3" to DistortionWorld1F_OnFrame_FirstEntry,
        "3:2:61:4" to DistortionWorld1F_CoordEvent_CynthiaElevator,
        "3:2:61:5" to DistortionWorld1F_CynthiaElevator,
    )

private const val PORTAL_RETURN_X = 31
private const val PORTAL_RETURN_Y = 33
