package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object _000A : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object _000E : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** Script ids on `MAP_HEADER_UNKNOWN_578`, keyed `region:bank:map:id`. */
internal val Unknown578Scripts: Map<String, Script> =
    mapOf(
        "3:2:66:1" to _000A,
        "3:2:66:2" to _000E,
    )
