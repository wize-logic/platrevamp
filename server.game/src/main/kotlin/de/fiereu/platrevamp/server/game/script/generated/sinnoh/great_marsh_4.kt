package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.GreatMarsh4
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object GreatMarsh4_BugCatcher : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(GreatMarsh4.YouGetSuckedDown)
}

/**
 * Not ported yet. Decomp `GreatMarsh4_SignboardArea4`:
 * ```
 * ShowLandmarkSign GreatMarsh4_Text_SignArea4
 * End
 * ```
 */
internal object GreatMarsh4_SignboardArea4 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GreatMarsh4_SignboardArea4")
}

/** Script ids on `MAP_HEADER_GREAT_MARSH_4`, keyed `region:bank:map:id`. */
internal val GreatMarsh4Scripts: Map<String, Script> =
    mapOf(
        "3:1:251:1" to GreatMarsh4_BugCatcher,
        "3:1:251:2" to GreatMarsh4_SignboardArea4,
    )
