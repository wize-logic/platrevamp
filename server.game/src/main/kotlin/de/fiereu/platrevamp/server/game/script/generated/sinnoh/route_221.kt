package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route221
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object Route221_WorkerWest : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route221.PalParkIsntOpenYet)
}

internal object Route221_WorkerEast : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route221.GettingPalParkReady)
}

/**
 * Not ported yet. Decomp `Route221_SignboardPalPark`:
 * ```
 * ShowLandmarkSign Route221_Text_SignPalPark
 * End
 * ```
 */
internal object Route221_SignboardPalPark : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route221_SignboardPalPark")
}

/**
 * Not ported yet. Decomp `Route221_OnTransition`:
 * ```
 * GetNationalDexEnabled VAR_MAP_LOCAL_0x00
 * GoToIfEq VAR_MAP_LOCAL_0x00, FALSE, Route221_OnTransitionEnd
 * SetFlag FLAG_HIDE_ROUTE_221_WORKER_WEST
 * SetFlag FLAG_HIDE_ROUTE_221_WORKER_EAST
 * ```
 */
internal object Route221_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route221_OnTransition")
}

/** Script ids on `MAP_HEADER_ROUTE_221`, keyed `region:bank:map:id`. */
internal val Route221Scripts: Map<String, Script> =
    mapOf(
        "3:1:136:1" to Route221_WorkerWest,
        "3:1:136:2" to Route221_WorkerEast,
        "3:1:136:3" to Route221_SignboardPalPark,
        "3:1:136:4" to Route221_OnTransition,
    )
