package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route219_ArrowSignpostSandgemBeach`:
 * ```
 * ShowArrowSign Route219_Text_SignSandgemBeach
 * End
 * ```
 */
internal object Route219_ArrowSignpostSandgemBeach : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route219_ArrowSignpostSandgemBeach")
}

/** Script ids on `MAP_HEADER_ROUTE_219`, keyed `region:bank:map:id`. */
internal val Route219Scripts: Map<String, Script> =
    mapOf(
        "3:1:135:1" to Route219_ArrowSignpostSandgemBeach,
    )
