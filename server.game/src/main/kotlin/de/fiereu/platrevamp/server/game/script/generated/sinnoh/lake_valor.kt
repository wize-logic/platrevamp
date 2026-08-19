package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object LakeValor_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** Script ids on `MAP_HEADER_LAKE_VALOR`, keyed `region:bank:map:id`. */
internal val LakeValorScripts: Map<String, Script> =
    mapOf(
        "3:1:59:1" to LakeValor_Dummy1,
    )
