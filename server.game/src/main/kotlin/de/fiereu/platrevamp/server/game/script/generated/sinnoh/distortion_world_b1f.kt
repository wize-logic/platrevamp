package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.DistortionWorldB1f
import de.fiereu.platrevamp.server.game.script.MovementStep
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

internal object DistortionWorldB1F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/**
 * Cynthia leaving on the elevator. The DistWorld object (local id 128) is not a
 * map npc, so her walk is the overlay's; the words and the progress var are
 * ours.
 */
internal object DistortionWorldB1F_OnFrame_FirstEntry : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.moveSelf(MovementStep.FACE_UP)
    ctx.say(DistortionWorldB1f.DistortionWorldB1F_Text_WillWeSeeGiratina)
    ctx.moveSelf(MovementStep.DELAY_16, MovementStep.DELAY_8, MovementStep.FACE_LEFT)
    ctx.setVar(SinnohVars.VAR_DISTORTION_WORLD_PROGRESS, DistortionWorld.PROGRESS_ENTERED_B1F)
  }
}

internal object DistortionWorldB1F_CoordEvent_Mesprit : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.say(DistortionWorldB1f.DistortionWorldB1F_Text_MespritCry)
    ctx.moveSelf(MovementStep.FACE_LEFT, MovementStep.DELAY_16, MovementStep.FACE_UP)
  }
}

/** Script ids on `MAP_HEADER_DISTORTION_WORLD_B1F`, keyed `region:bank:map:id`. */
internal val DistortionWorldB1fScripts: Map<String, Script> =
    mapOf(
        "3:2:62:1" to DistortionWorldB1F_OnTransition,
        "3:2:62:2" to DistortionWorldB1F_OnFrame_FirstEntry,
        "3:2:62:3" to DistortionWorldB1F_CoordEvent_Mesprit,
    )
