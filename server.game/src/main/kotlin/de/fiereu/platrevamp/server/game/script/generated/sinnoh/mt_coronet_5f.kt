package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object MtCoronet5f_Empty_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** Script ids on `MAP_HEADER_MT_CORONET_5F`, keyed `region:bank:map:id`. */
internal val MtCoronet5fScripts: Map<String, Script> =
    mapOf(
        "3:0:214:1" to MtCoronet5f_Empty_Dummy1,
    )
