package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

/**
 * The cave between the two halves of Route 204, which has no scripts of its own: arriving is all it
 * records. The boulders in it are Rock Smash obstacles, which answer from the shared field-move id.
 */
internal object RavagedPath_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.setFlag(SinnohFlags.FLAG_FIRST_ARRIVAL_RAVAGED_PATH)
}

/** Script ids on `MAP_HEADER_RAVAGED_PATH`, keyed `region:bank:map:id`. */
internal val RavagedPathScripts: Map<String, Script> =
    mapOf(
        "3:0:254:1" to RavagedPath_OnTransition,
    )
