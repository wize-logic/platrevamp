package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.GalacticHqB1f
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object GalacticHQB1F_GruntM : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.say(GalacticHqB1f.GalacticHQB1F_Text_GruntiestOfGrunts)
}

/** Script ids on `MAP_HEADER_GALACTIC_HQ_B1F`, keyed `region:bank:map:id`. */
internal val GalacticHqB1fScripts: Map<String, Script> =
    mapOf(
        "3:1:53:1" to GalacticHQB1F_GruntM,
    )
