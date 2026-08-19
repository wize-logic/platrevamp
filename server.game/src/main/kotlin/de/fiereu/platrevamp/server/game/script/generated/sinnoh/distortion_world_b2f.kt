package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.DistortionWorldB2f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

internal object DistortionWorldB2F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/**
 * Cynthia splitting up. The decomp branches on a 3D Y the server does not have;
 * both arms say the same line. Her DistWorld object is not a map npc.
 */
internal object DistortionWorldB2F_OnFrame_FirstEntry : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.getVar(SinnohVars.VAR_DISTORTION_WORLD_PROGRESS) ==
        DistortionWorld.PROGRESS_TALKED_TO_B2F_CYNTHIA) {
      DistortionWorldB2F_Cynthia.run(ctx)
      return
    }
    ctx.say(DistortionWorldB2f.DistortionWorldB2F_Text_LetsSplitUp)
    ctx.setVar(
        SinnohVars.VAR_DISTORTION_WORLD_PROGRESS, DistortionWorld.PROGRESS_TALKED_TO_B2F_CYNTHIA)
  }
}

internal object DistortionWorldB2F_Cynthia : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.say(DistortionWorldB2f.DistortionWorldB2F_Text_DontNeedToGoTogether)
  }
}

/** Script ids on `MAP_HEADER_DISTORTION_WORLD_B2F`, keyed `region:bank:map:id`. */
internal val DistortionWorldB2fScripts: Map<String, Script> =
    mapOf(
        "3:2:63:1" to DistortionWorldB2F_OnTransition,
        "3:2:63:2" to DistortionWorldB2F_OnFrame_FirstEntry,
        "3:2:63:3" to DistortionWorldB2F_Cynthia,
    )
