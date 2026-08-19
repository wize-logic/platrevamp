package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.DistortionWorldB6f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohVars

internal object DistortionWorldB6F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object DistortionWorldB6F_Cynthia : Script {
  override suspend fun run(ctx: ScriptContext) {
    if (ctx.getVar(SinnohVars.VAR_DISTORTION_WORLD_PROGRESS) ==
        DistortionWorld.PROGRESS_FINISHED_BOULDER_PUZZLE) {
      DistortionWorldB6F_WereGettingClose.run(ctx)
      return
    }
    if (ctx.isFlagSet(SinnohFlags.FLAG_DISTORTION_WORLD_PUZZLE_FINISHED)) {
      DistortionWorldB6F_CynthiaPuzzleFinished.run(ctx)
      return
    }
    ctx.say(DistortionWorldB6f.DistortionWorldB6F_Text_ThisPlaceGiantPuzzle)
  }
}

/**
 * After the overlay boulder puzzle. Cynthia's DistWorld object is not a map
 * npc, so the jump onto the platform is the overlay's.
 */
internal object DistortionWorldB6F_CynthiaPuzzleFinished : Script {
  override suspend fun run(ctx: ScriptContext) {
    ctx.say(DistortionWorldB6f.DistortionWorldB6F_Text_LakePokemonWentHome)
    ctx.setFlag(SinnohFlags.FLAG_DISTORTION_WORLD_STEPPING_STONES)
    ctx.setVar(
        SinnohVars.VAR_DISTORTION_WORLD_PROGRESS,
        DistortionWorld.PROGRESS_FINISHED_BOULDER_PUZZLE,
    )
  }
}

internal object DistortionWorldB6F_WereGettingClose : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(DistortionWorldB6f.DistortionWorldB6F_Text_WereGettingClose)
}

internal object DistortionWorldB6F_CoordEvent_MespritBoulderInPit : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(DistortionWorldB6f.DistortionWorldB6F_Text_MespritCry)
}

internal object DistortionWorldB6F_CoordEvent_UxieBoulderInPit : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(DistortionWorldB6f.DistortionWorldB6F_Text_UxieCry)
}

internal object DistortionWorldB6F_CoordEvent_AzelfBoulderInPit : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(DistortionWorldB6f.DistortionWorldB6F_Text_AzelfCry)
}

internal object DistortionWorldB6F_BoulderPit : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.sign(DistortionWorldB6f.DistortionWorldB6F_Text_BoulderMightFit)
}

/** Script ids on `MAP_HEADER_DISTORTION_WORLD_B6F`, keyed `region:bank:map:id`. */
internal val DistortionWorldB6fScripts: Map<String, Script> =
    mapOf(
        "3:2:68:1" to DistortionWorldB6F_OnTransition,
        "3:2:68:2" to DistortionWorldB6F_Cynthia,
        "3:2:68:3" to DistortionWorldB6F_CynthiaPuzzleFinished,
        "3:2:68:4" to DistortionWorldB6F_WereGettingClose,
        "3:2:68:5" to DistortionWorldB6F_CoordEvent_MespritBoulderInPit,
        "3:2:68:6" to DistortionWorldB6F_CoordEvent_UxieBoulderInPit,
        "3:2:68:7" to DistortionWorldB6F_CoordEvent_AzelfBoulderInPit,
        "3:2:68:8" to DistortionWorldB6F_BoulderPit,
    )
