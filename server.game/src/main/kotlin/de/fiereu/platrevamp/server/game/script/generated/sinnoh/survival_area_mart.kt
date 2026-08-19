package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SurvivalAreaMart
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SurvivalAreaMart_CommonVendor`:
 * ```
 * PokeMartCommonWithGreeting
 * End
 * ```
 */
internal object SurvivalAreaMart_CommonVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SurvivalAreaMart_CommonVendor")
}

/**
 * Not ported yet. Decomp `SurvivalAreaMart_Dummy2`:
 * ```
 * End
 * ```
 */
internal object SurvivalAreaMart_Dummy2 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SurvivalAreaMart_Dummy2")
}

internal object SurvivalAreaMart_Hiker : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SurvivalAreaMart.WordOfAdvice)
}

internal object SurvivalAreaMart_AceTrainerF : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SurvivalAreaMart.WasOn54WinStreak)
}

/** Script ids on `MAP_HEADER_SURVIVAL_AREA_MART`, keyed `region:bank:map:id`. */
internal val SurvivalAreaMartScripts: Map<String, Script> =
    mapOf(
        "3:1:195:1" to SurvivalAreaMart_CommonVendor,
        "3:1:195:2" to SurvivalAreaMart_Dummy2,
        "3:1:195:3" to SurvivalAreaMart_Hiker,
        "3:1:195:4" to SurvivalAreaMart_AceTrainerF,
    )
