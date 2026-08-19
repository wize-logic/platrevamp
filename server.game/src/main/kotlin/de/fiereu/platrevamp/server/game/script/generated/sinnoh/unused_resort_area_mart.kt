package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `ResortAreaMart_CashierF`:
 * ```
 * PokeMartCommonWithGreeting
 * End
 * ```
 */
internal object ResortAreaMart_CashierF : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ResortAreaMart_CashierF")
}

/**
 * Not ported yet. Decomp `ResortAreaMart_Dummy2`:
 * ```
 * End
 * ```
 */
internal object ResortAreaMart_Dummy2 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ResortAreaMart_Dummy2")
}

/** Script ids on `MAP_HEADER_UNUSED_RESORT_AREA_MART`, keyed `region:bank:map:id`. */
internal val UnusedResortAreaMartScripts: Map<String, Script> =
    mapOf(
        "3:1:202:1" to ResortAreaMart_CashierF,
        "3:1:202:2" to ResortAreaMart_Dummy2,
    )
