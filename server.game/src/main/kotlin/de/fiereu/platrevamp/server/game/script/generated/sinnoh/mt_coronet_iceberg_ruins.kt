package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object MtCoronetIcebergRuins_Empty_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** Script ids on `MAP_HEADER_MT_CORONET_ICEBERG_RUINS`, keyed `region:bank:map:id`. */
internal val MtCoronetIcebergRuinsScripts: Map<String, Script> =
    mapOf(
        "3:2:77:1" to MtCoronetIcebergRuins_Empty_Dummy1,
    )
