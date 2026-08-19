package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.Route214
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object Route214_ArrowSignpostVeilstoneCity : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route214.SignVeilstoneCity)
}

internal object Route214_ArrowSignpostLakeValor : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.sign(Route214.SignLakeValor)
}

/**
 * Which Maniac Tunnel warps are live is the Unown-seen count, and a map's own warps cannot be
 * edited here. The arm a player who has none of it would take leaves the three warps where the map
 * already put them.
 */
internal object Route214_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object Route214_OnLoad : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** Script ids on `MAP_HEADER_ROUTE_214`, keyed `region:bank:map:id`. */
internal val Route214Scripts: Map<String, Script> =
    mapOf(
        "3:1:124:1" to Route214_ArrowSignpostVeilstoneCity,
        "3:1:124:2" to Route214_ArrowSignpostLakeValor,
        "3:1:124:3" to Route214_OnTransition,
        "3:1:124:4" to Route214_OnLoad,
    )
