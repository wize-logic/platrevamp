package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.GreatMarsh2
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object GreatMarsh2_ParasolLady : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(GreatMarsh2.PokemonDifferDayToDay)
}

/**
 * Not ported yet. Decomp `GreatMarsh2_SignboardArea2`:
 * ```
 * ShowLandmarkSign GreatMarsh2_Text_SignArea2
 * End
 * ```
 */
internal object GreatMarsh2_SignboardArea2 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GreatMarsh2_SignboardArea2")
}

/** Script ids on `MAP_HEADER_GREAT_MARSH_2`, keyed `region:bank:map:id`. */
internal val GreatMarsh2Scripts: Map<String, Script> =
    mapOf(
        "3:1:249:1" to GreatMarsh2_ParasolLady,
        "3:1:249:2" to GreatMarsh2_SignboardArea2,
    )
