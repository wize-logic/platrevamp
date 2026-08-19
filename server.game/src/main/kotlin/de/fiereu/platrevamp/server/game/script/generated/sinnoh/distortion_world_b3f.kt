package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.DistortionWorldB3f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

internal object DistortionWorldB3F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/**
 * Cyrus on B3F. His DistWorld object (local id 128) is not a map npc, so the
 * walk in and out is the overlay's; the words and the progress var are ours.
 */
internal object DistortionWorldB3F_CoordEvent_Cyrus : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.askYesNo(DistortionWorldB3f.DistortionWorldB3F_Text_DoYouUnderstandGenes)) {
      ctx.say(DistortionWorldB3f.DistortionWorldB3F_Text_YouveImpressedMe)
    } else {
      ctx.say(DistortionWorldB3f.DistortionWorldB3F_Text_OfCourseYouWouldnt)
    }
    ctx.say(DistortionWorldB3f.DistortionWorldB3F_Text_TwoWorldsMustBalance)
    ctx.say(DistortionWorldB3f.DistortionWorldB3F_Text_DefeatingThatPokemonMatters)
    ctx.setVar(
        SinnohVars.VAR_DISTORTION_WORLD_PROGRESS, DistortionWorld.PROGRESS_TALKED_TO_B3F_CYRUS)
  }
}

/** Script ids on `MAP_HEADER_DISTORTION_WORLD_B3F`, keyed `region:bank:map:id`. */
internal val DistortionWorldB3fScripts: Map<String, Script> =
    mapOf(
        "3:2:64:1" to DistortionWorldB3F_OnTransition,
        "3:2:64:2" to DistortionWorldB3F_CoordEvent_Cyrus,
    )
