package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.GreatMarsh3
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object GreatMarsh3_Collector : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(GreatMarsh3.WhatToDo)
}

/**
 * Not ported yet. Decomp `GreatMarsh3_SignboardArea3`:
 * ```
 * ShowLandmarkSign GreatMarsh3_Text_SignArea3
 * End
 * ```
 */
internal object GreatMarsh3_SignboardArea3 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port GreatMarsh3_SignboardArea3")
}

/** Script ids on `MAP_HEADER_GREAT_MARSH_3`, keyed `region:bank:map:id`. */
internal val GreatMarsh3Scripts: Map<String, Script> =
    mapOf(
        "3:1:250:1" to GreatMarsh3_Collector,
        "3:1:250:2" to GreatMarsh3_SignboardArea3,
    )
