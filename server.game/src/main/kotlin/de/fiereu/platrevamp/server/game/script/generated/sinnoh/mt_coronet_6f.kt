package de.fiereu.platrevamp.server.game.script.generated.sinnoh

import de.fiereu.platrevamp.server.game.script.Script
import de.fiereu.platrevamp.server.game.script.ScriptContext

/**
 * Which Spear Pillar warp a tile answers to is SetWarpEventPos, and a MapDef's warps are read-only
 * here. The peak stays on whichever warps the map already has.
 */
internal object MtCoronet6F_OnTransition : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

internal object MtCoronet6F_OnLoad : Script {
  override suspend fun run(ctx: ScriptContext) = Unit
}

/** Script ids on `MAP_HEADER_MT_CORONET_6F`, keyed `region:bank:map:id`. */
internal val MtCoronet6fScripts: Map<String, Script> =
    mapOf(
        "3:0:215:1" to MtCoronet6F_OnTransition,
        "3:0:215:2" to MtCoronet6F_OnLoad,
    )
