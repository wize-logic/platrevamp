package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.dialog.generated.sinnoh.ManiacTunnel
import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

internal object ManiacTunnel_RuinManiac : Script {
  override suspend fun run(ctx: ScriptContext) = ctx.say(ManiacTunnel.IDugToThisWeirdPlace)
}

/**
 * Not ported yet. Decomp `ManiacTunnel_OnTransition`:
 * ```
 * SetFlag FLAG_FIRST_ARRIVAL_RUIN_MANIAC_CAVE
 * End
 * ```
 */
internal object ManiacTunnel_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = TODO("port ManiacTunnel_OnTransition")
}

/** Script ids on `MAP_HEADER_MANIAC_TUNNEL`, keyed `region:bank:map:id`. */
internal val ManiacTunnelScripts: Map<String, Script> =
    mapOf(
        "3:2:1:1" to ManiacTunnel_RuinManiac,
        "3:2:1:2" to ManiacTunnel_OnTransition,
    )
