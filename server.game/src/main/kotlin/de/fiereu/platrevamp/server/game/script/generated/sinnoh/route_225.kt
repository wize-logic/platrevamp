package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `Route225_ArrowSignpostFightArea`:
 * ```
 * ShowArrowSign Route225_Text_SignFightArea
 * End
 * ```
 */
internal object Route225_ArrowSignpostFightArea : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route225_ArrowSignpostFightArea")
}

/**
 * Not ported yet. Decomp `Route225_ArrowSignpostSurvivalArea`:
 * ```
 * ShowArrowSign Route225_Text_SignSurvivalArea
 * End
 * ```
 */
internal object Route225_ArrowSignpostSurvivalArea : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route225_ArrowSignpostSurvivalArea")
}

/** Script ids on `MAP_HEADER_ROUTE_225`, keyed `region:bank:map:id`. */
internal val Route225Scripts: Map<String, Script> =
    mapOf(
        "3:1:144:1" to Route225_ArrowSignpostFightArea,
        "3:1:144:2" to Route225_ArrowSignpostSurvivalArea,
    )
