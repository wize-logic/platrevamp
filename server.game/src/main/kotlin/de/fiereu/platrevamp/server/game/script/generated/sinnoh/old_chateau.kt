package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.OldChateau
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext
import de.fiereu.platrevamp.story.generated.sinnoh.SinnohFlags

internal object OldChateau_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) =
      ctx.setFlag(SinnohFlags.FLAG_FIRST_ARRIVAL_OLD_CHATEAU)
}

internal object OldChateau_Statue : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(OldChateau.ItAppearsGlaring)
}

/** Script ids on `MAP_HEADER_OLD_CHATEAU`, keyed `region:bank:map:id`. */
internal val OldChateauScripts: Map<String, Script> =
    mapOf(
        "3:1:39:1" to OldChateau_OnTransition,
        "3:1:39:2" to OldChateau_Statue,
    )
