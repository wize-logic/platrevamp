package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.GreatMarsh5
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object GreatMarsh5_Youngster : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(GreatMarsh5.IRecommendQuickTrams)
}

/**
 * Not ported yet. Decomp `GreatMarsh5_SignboardArea5`:
 * ```
 * ShowLandmarkSign GreatMarsh5_Text_SignArea5
 * End
 * ```
 */
internal object GreatMarsh5_SignboardArea5 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GreatMarsh5_SignboardArea5")
}

/** Script ids on `MAP_HEADER_GREAT_MARSH_5`, keyed `region:bank:map:id`. */
internal val GreatMarsh5Scripts: Map<String, Script> =
    mapOf(
        "3:1:252:1" to GreatMarsh5_Youngster,
        "3:1:252:2" to GreatMarsh5_SignboardArea5,
    )
