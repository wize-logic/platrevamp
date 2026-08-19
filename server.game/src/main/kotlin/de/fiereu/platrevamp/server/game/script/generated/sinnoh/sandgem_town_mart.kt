package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.SandgemTownMart
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Not ported yet. Decomp `SandgemTownMart_CommonVendor`:
 * ```
 * PokeMartCommonWithGreeting 0
 * End
 * ```
 */
internal object SandgemTownMart_CommonVendor : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SandgemTownMart_CommonVendor")
}

/**
 * Not ported yet. Decomp `SandgemTownMart_Dummy2`:
 * ```
 * End
 * ```
 */
internal object SandgemTownMart_Dummy2 : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port SandgemTownMart_Dummy2")
}

internal object SandgemTownMart_Breeder : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SandgemTownMart.BuyLotsOfPotions)
}

internal object SandgemTownMart_SchoolBoy : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(SandgemTownMart.TossAPokeBall)
}

/** Script ids on `MAP_HEADER_SANDGEM_TOWN_MART`, keyed `region:bank:map:id`. */
internal val SandgemTownMartScripts: Map<String, Script> =
    mapOf(
        "3:1:163:1" to SandgemTownMart_CommonVendor,
        "3:1:163:2" to SandgemTownMart_Dummy2,
        "3:1:163:3" to SandgemTownMart_Breeder,
        "3:1:163:4" to SandgemTownMart_SchoolBoy,
    )
