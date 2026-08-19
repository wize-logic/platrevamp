package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route226_ArrowSignpostSurvivalArea`:
 * ```
 * ShowArrowSign Route226_Text_SignSurvivalArea
 * End
 * ```
 */
internal object Route226_ArrowSignpostSurvivalArea : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route226_ArrowSignpostSurvivalArea")
}

/**
 * Not ported yet. Decomp `Route226_ArrowSignpostRt227Rt228`:
 * ```
 * ShowArrowSign Route226_Text_SignRt227Rt228
 * End
 * ```
 */
internal object Route226_ArrowSignpostRt227Rt228 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route226_ArrowSignpostRt227Rt228")
}

/** Script ids on `MAP_HEADER_ROUTE_226`, keyed `region:bank:map:id`. */
internal val Route226Scripts: Map<String, Script> =
    mapOf(
        "3:1:213:1" to Route226_ArrowSignpostSurvivalArea,
        "3:1:213:2" to Route226_ArrowSignpostRt227Rt228,
    )
