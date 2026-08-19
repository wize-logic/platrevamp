package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route211West
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object Route211West_Dummy1 : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(Route211West.Dummy0)
}

/**
 * Not ported yet. Decomp `Route211West_ArrowSignpostMtCoronet`:
 * ```
 * ShowArrowSign Route211West_Text_SignMtCoronet
 * End
 * ```
 */
internal object Route211West_ArrowSignpostMtCoronet : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route211West_ArrowSignpostMtCoronet")
}

/**
 * Not ported yet. Decomp `Route211West_ArrowSignpostEternaCity`:
 * ```
 * ShowArrowSign Route211West_Text_SignEternaCity
 * End
 * ```
 */
internal object Route211West_ArrowSignpostEternaCity : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port Route211West_ArrowSignpostEternaCity")
}

/** Script ids on `MAP_HEADER_ROUTE_211_WEST`, keyed `region:bank:map:id`. */
internal val Route211WestScripts: Map<String, Script> =
    mapOf(
        "3:1:109:1" to Route211West_Dummy1,
        "3:1:109:2" to Route211West_ArrowSignpostMtCoronet,
        "3:1:109:3" to Route211West_ArrowSignpostEternaCity,
    )
