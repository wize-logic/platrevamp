package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.GreatMarsh1
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `GreatMarsh1_SignboardArea1`:
 * ```
 * ShowLandmarkSign GreatMarsh1_Text_SignArea1
 * End
 * ```
 */
internal object GreatMarsh1_SignboardArea1 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GreatMarsh1_SignboardArea1")
}

internal object GreatMarsh1_RuinManiac : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(GreatMarsh1.ThisIsHowYouWin)
}

/** Script ids on `MAP_HEADER_GREAT_MARSH_1`, keyed `region:bank:map:id`. */
internal val GreatMarsh1Scripts: Map<String, Script> =
    mapOf(
        "3:1:248:1" to GreatMarsh1_SignboardArea1,
        "3:1:248:2" to GreatMarsh1_RuinManiac,
    )
